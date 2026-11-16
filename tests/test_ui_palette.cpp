#include "TestFramework.h"
#include "TestSupport.h"

#include "io/EventStorage.h"
#include "io/FloorPlanStorage.h"
#include "model/ElementTemplate.h"
#include "ui/FloorPlanItems.h"
#include "ui/FloorPlanPalette.h"
#include "ui/FloorPlanScene.h"
#include "ui/FloorPlanView.h"
#include "ui/MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QDropEvent>
#include <QGraphicsSceneMouseEvent>
#include <QInputDialog>
#include <QMimeData>
#include <QTemporaryDir>

using support::child;

namespace {

int templateIndex(const QString &name) {
    const QList<ElementTemplate> &templates = ElementTemplate::all();
    for (int i = 0; i < templates.size(); ++i) {
        if (templates.at(i).name == name) {
            return i;
        }
    }
    qFatal("Template '%s' not found", qPrintable(name));
    return -1;
}

/// Main window with the floor plan editor switched on.
struct EditorFixture {
    MainWindow window;

    EditorFixture() { child<QAction>(window, "actionEditFloorPlan")->setChecked(true); }
    ~EditorFixture() { window.event()->setModified(false); }
    Event &event() { return *window.event(); }
    FloorPlanScene &scene() { return *window.floorPlanScene(); }
};

/// Sends a mouse event of @p type to the scene at @p scenePos (for dragging items).
void sendMouse(QGraphicsScene &scene, QEvent::Type type, QPointF scenePos, QGraphicsItem *item) {
    QGraphicsSceneMouseEvent event(type);
    event.setButton(type == QEvent::GraphicsSceneMouseMove ? Qt::NoButton : Qt::LeftButton);
    event.setButtons(type == QEvent::GraphicsSceneMouseRelease ? Qt::NoButton : Qt::LeftButton);
    event.setScenePos(scenePos);
    event.setPos(item->mapFromScene(scenePos));
    event.setButtonDownScenePos(Qt::LeftButton, scenePos);
    QApplication::sendEvent(&scene, &event);
}

} // namespace

// --- Model -------------------------------------------------------------------

TEST(element_templates_create_tables_and_areas) {
    CHECK(ElementTemplate::all().size() >= 10);
    for (const ElementTemplate &element : ElementTemplate::all()) {
        CHECK(!element.name.isEmpty());
        if (element.kind == ElementTemplate::Kind::Table) {
            const Table table = element.createTable(42, QPointF(300, 200));
            CHECK_EQ(table.number(), 42);
            CHECK_EQ(table.seatCount(), element.seatCount);
            CHECK_EQ(table.bounds().center(), QPointF(300, 200));
        } else {
            const Area area = element.createArea(QPointF(300, 200));
            CHECK(area.kind == element.areaKind);
            CHECK_EQ(area.bounds.center(), QPointF(300, 200));
        }
    }
    // A "Tafel quer" lies horizontally
    const Table banquet = ElementTemplate::all().at(templateIndex("Tafel quer, 16 Plätze")).createTable(1, {});
    CHECK(banquet.bounds().width() > banquet.bounds().height());
}

TEST(floorplan_area_edits) {
    FloorPlan plan;
    CHECK_EQ(plan.addArea(Area{Area::Kind::Room, QRectF(0, 0, 10, 10), "A"}), 0);
    CHECK_EQ(plan.addArea(Area{Area::Kind::Text, QRectF(5, 5, 10, 10), "B"}), 1);
    CHECK(plan.setAreaBounds(1, QRectF(1, 2, 3, 4)));
    CHECK(!plan.setAreaBounds(1, QRectF(1, 2, 0, 4)));   // empty size
    CHECK(!plan.setAreaBounds(7, QRectF(1, 2, 3, 4)));
    CHECK(plan.setAreaText(0, "Saal"));
    CHECK(plan.removeArea(0));
    CHECK(!plan.removeArea(5));
    CHECK_EQ(plan.areas().size(), 1);
    CHECK_EQ(plan.areas().first().text, QStringLiteral("B"));   // the later area moved up

    plan.addTable(Table(1, TableShape::Round, {}));
    plan.clear();
    CHECK(plan.areas().isEmpty());
    CHECK(plan.tables().isEmpty());
}

TEST(event_area_edits_and_clearing) {
    const auto event = support::smallEvent();
    int layoutChanges = 0;
    QObject::connect(event.get(), &Event::floorPlanChanged, [&layoutChanges] { ++layoutChanges; });

    const int index = event->addArea(Area{Area::Kind::DanceFloor, QRectF(0, 0, 50, 50), "Tanzfläche"});
    CHECK(event->setAreaBounds(index, QRectF(10, 10, 80, 60)));
    CHECK(!event->setAreaBounds(index, QRectF(10, 10, 80, 60)));   // unchanged -> no edit
    CHECK(event->setAreaText(index, "Bühne"));
    CHECK_EQ(event->floorPlan().areas().at(index).text, QStringLiteral("Bühne"));
    CHECK_EQ(layoutChanges, 3);

    event->assignSeat({1, 1}, 1);
    event->setPlaceholder({2, 1}, "");
    CHECK_EQ(event->clearFloorPlan(), 2);                    // both occupancies released
    CHECK(event->floorPlan().tables().isEmpty());
    CHECK(event->floorPlan().areas().isEmpty());
    CHECK_EQ(event->placedPersons(), 0);
    CHECK_EQ(event->guests().size(), 2);                     // the guests stay
}

// --- Palette and drag & drop -------------------------------------------------

TEST(palette_lists_all_templates_and_drags_their_index) {
    FloorPlanPalette palette;
    CHECK_EQ(palette.count(), static_cast<int>(ElementTemplate::all().size()));
    CHECK_EQ(palette.item(1)->text(), ElementTemplate::all().at(1).name);
    CHECK(!palette.item(1)->icon().isNull());

    // What a drag carries: the template index under our own MIME type
    struct Probe : FloorPlanPalette {
        using FloorPlanPalette::mimeData;
    };
    Probe probe;
    std::unique_ptr<QMimeData> data(probe.mimeData({probe.item(4)}));
    CHECK(data != nullptr);
    if (data) {
        CHECK_EQ(data->data(QString::fromLatin1(ElementTemplate::MimeType)), QByteArray("4"));
    }

    // Double-click / Enter also adds the element
    int activated = -1;
    QObject::connect(&palette, &FloorPlanPalette::templateActivated, [&activated](int index) { activated = index; });
    emit palette.itemActivated(palette.item(3));
    CHECK_EQ(activated, 3);
}

TEST(palette_dock_follows_edit_mode) {
    MainWindow window;
    window.show();
    auto *dock = child<QDockWidget>(window, "paletteDock");
    CHECK(!dock->isVisible());
    child<QAction>(window, "actionEditFloorPlan")->setChecked(true);
    CHECK(dock->isVisible());
    child<QAction>(window, "actionEditFloorPlan")->setChecked(false);
    CHECK(!dock->isVisible());
    window.hide();
}

TEST(view_accepts_palette_drop_only_in_editor) {
    MainWindow window;
    window.resize(1300, 720);
    window.show();
    QApplication::processEvents();
    auto *view = child<FloorPlanView>(window, "floorPlanView");

    QList<QPair<int, QPointF>> drops;
    QObject::connect(view, &FloorPlanView::elementDropped,
                     [&drops](int index, QPointF pos) { drops.append({index, pos}); });

    const auto drop = [view] {
        QMimeData data;
        data.setData(QString::fromLatin1(ElementTemplate::MimeType), "1");
        const QPointF target = view->mapFromScene(QPointF(700, 600));
        QDragEnterEvent enter(target.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(view->viewport(), &enter);
        QDropEvent dropEvent(target, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(view->viewport(), &dropEvent);
    };

    drop();                                          // outside the editor: ignored
    CHECK(drops.isEmpty());

    child<QAction>(window, "actionEditFloorPlan")->setChecked(true);
    drop();
    CHECK_EQ(drops.size(), 1);
    if (!drops.isEmpty()) {
        CHECK_EQ(drops.first().first, 1);
        CHECK(QLineF(drops.first().second, QPointF(700, 600)).length() < 3);
    }
    // MainWindow turned the drop into a table: "Rund, 8 Plätze" with the next number
    const Table *table = window.event()->floorPlan().table(707);
    CHECK(table != nullptr);
    if (table != nullptr) {
        CHECK_EQ(table->seatCount(), 8);
        CHECK(QLineF(table->bounds().center(), QPointF(700, 600)).length() < 3);
    }
    window.event()->setModified(false);
    window.hide();
}

// --- Editing areas in the plan ------------------------------------------------

TEST(editor_adds_and_edits_areas) {
    EditorFixture f;
    const int areasBefore = static_cast<int>(f.event().floorPlan().areas().size());

    f.window.addElement(templateIndex("Tanzfläche"), QPointF(400, 300));
    CHECK_EQ(f.event().floorPlan().areas().size(), areasBefore + 1);
    const int index = areasBefore;
    CHECK_EQ(f.scene().selectedArea(), index);
    CHECK(child<QAction>(f.window, "actionRemoveArea")->isEnabled());

    // Relabel via double-click
    support::whenModalOpens(
        [](QWidget *modal) {
            auto *dialog = static_cast<QInputDialog *>(modal);
            dialog->setTextValue(QStringLiteral("Bühne\nBand"));
            dialog->accept();
        },
        [](QWidget *modal) { return qobject_cast<QInputDialog *>(modal) != nullptr; });
    emit f.scene().areaDoubleClicked(index);
    QApplication::processEvents();
    CHECK_EQ(f.event().floorPlan().areas().at(index).text, QStringLiteral("Bühne\nBand"));

    // Drag it and resize it with the handle
    AreaItem *item = f.scene().areaItems().at(index);
    item->moveBy(30, -10);
    f.scene().commitMoves();
    QApplication::processEvents();
    const QRectF moved = f.event().floorPlan().areas().at(index).bounds;
    CHECK_EQ(moved.center(), QPointF(430, 290));

    item = f.scene().areaItems().at(index);
    const QPointF corner = item->mapToScene(QPointF(item->size().width() - 3, item->size().height() - 3));
    sendMouse(f.scene(), QEvent::GraphicsSceneMousePress, corner, item);
    sendMouse(f.scene(), QEvent::GraphicsSceneMouseMove, corner + QPointF(40, 20), item);
    sendMouse(f.scene(), QEvent::GraphicsSceneMouseRelease, corner + QPointF(40, 20), item);
    QApplication::processEvents();
    const QRectF resized = f.event().floorPlan().areas().at(index).bounds;
    CHECK_EQ(resized.topLeft(), moved.topLeft());
    CHECK(qAbs(resized.width() - (moved.width() + 40)) < 4);
    CHECK(qAbs(resized.height() - (moved.height() + 20)) < 4);

    // Delete removes it
    f.scene().selectAreaInEditor(index);
    child<QAction>(f.window, "actionRemoveArea")->trigger();
    CHECK_EQ(f.event().floorPlan().areas().size(), areasBefore);
}

TEST(editor_builds_a_completely_new_plan_and_saves_it_with_the_event) {
    QTemporaryDir directory;
    const QString path = directory.filePath(QStringLiteral("Sommerfest.tableio"));
    FloorPlan built;
    {
        EditorFixture f;
        const Guest::Id guest = f.event().addGuest(Guest(101, "Albrecht", "Anna", 2));
        f.event().assignSeat({203, 1}, guest);

        // Throw away the current state …
        support::clickMessageBoxButton(QStringLiteral("Leeren"));
        child<QAction>(f.window, "actionClearFloorPlan")->trigger();
        CHECK(f.event().floorPlan().tables().isEmpty());
        CHECK(f.event().floorPlan().areas().isEmpty());
        CHECK(f.event().seatsOfGuest(guest).isEmpty());

        // … and build a new one from the palette
        f.window.addElement(templateIndex("Raum"), QPointF(400, 300));
        f.window.addElement(templateIndex("Rund, 10 Plätze"), QPointF(350, 300));
        f.window.addElement(templateIndex("Eckig, 4 Plätze"), QPointF(480, 300));
        f.window.addElement(templateIndex("Beschriftung"), QPointF(400, 180));
        CHECK_EQ(f.event().floorPlan().tables().size(), 2);
        CHECK(f.event().floorPlan().table(1) != nullptr);   // numbering starts at 1 again
        CHECK(f.event().floorPlan().table(2) != nullptr);
        CHECK_EQ(f.event().floorPlan().seatCount(), 14);
        CHECK_EQ(f.event().floorPlan().areas().size(), 2);
        CHECK(f.scene().tableItem(1) != nullptr);
        CHECK(f.window.viewerWindow() != nullptr);

        f.event().assignSeat({1, 4}, guest);
        built = f.event().floorPlan();
        CHECK(f.window.saveToFile(path));
    }

    MainWindow reopened;
    CHECK(reopened.openFile(path));
    CHECK(reopened.event()->floorPlan() == built);           // the new plan is part of the event
    CHECK_EQ(reopened.event()->seatsOfGuest(reopened.event()->guestByRoom(101)->id()), (QList<SeatId>{{1, 4}}));
    CHECK(reopened.floorPlanScene()->tableItem(203) == nullptr);
    CHECK_EQ(reopened.floorPlanScene()->areaItems().size(), 2);
}
