#include "TestFramework.h"
#include "TestSupport.h"

#include "io/FloorPlanStorage.h"
#include "ui/FloorPlanItems.h"
#include "ui/FloorPlanScene.h"

#include <QApplication>
#include <QGraphicsSceneMouseEvent>

namespace {

/// Sends a left click (press + release) to an item, as the scene would.
void clickItem(QGraphicsItem *item) {
    QGraphicsScene *scene = item->scene();
    const QPointF scenePos = item->sceneBoundingRect().center();
    for (const QEvent::Type type : {QEvent::GraphicsSceneMousePress, QEvent::GraphicsSceneMouseRelease}) {
        QGraphicsSceneMouseEvent event(type);
        event.setButton(Qt::LeftButton);
        event.setButtons(type == QEvent::GraphicsSceneMousePress ? Qt::LeftButton : Qt::NoButton);
        event.setScenePos(scenePos);
        event.setPos(item->mapFromScene(scenePos));
        QApplication::sendEvent(scene, &event);
    }
}

} // namespace

TEST(scene_builds_items_from_plan) {
    Event event(FloorPlanStorage::defaultFloorPlan());
    FloorPlanScene scene(FloorPlanScene::Mode::Staff);
    scene.setEvent(&event);

    CHECK(scene.tableItem(201) != nullptr);
    CHECK(scene.tableItem(703) != nullptr);
    CHECK(scene.tableItem(999) == nullptr);
    CHECK(scene.seatItem({201, 10}) != nullptr);
    CHECK(scene.seatItem({201, 11}) == nullptr);
    CHECK_EQ(scene.sceneRect(), QRectF(0, 0, 1420, 820));

    // Chairs are children of their table and sit exactly where the plan says
    SeatItem *seat = scene.seatItem({203, 4});
    CHECK(seat->parentItem() == scene.tableItem(203));
    CHECK_EQ(seat->scenePos(), event.floorPlan().positionOf({203, 4}));
}

TEST(scene_reports_seat_clicks_in_staff_mode_only) {
    Event event(FloorPlanStorage::defaultFloorPlan());
    FloorPlanScene staff(FloorPlanScene::Mode::Staff);
    FloorPlanScene tv(FloorPlanScene::Mode::Public);
    staff.setEvent(&event);
    tv.setEvent(&event);

    QList<SeatId> clicked;
    int tvClicks = 0;
    QObject::connect(&staff, &FloorPlanScene::seatClicked, [&clicked](SeatId seat) { clicked.append(seat); });
    QObject::connect(&tv, &FloorPlanScene::seatClicked, [&tvClicks] { ++tvClicks; });

    clickItem(staff.seatItem({203, 2}));
    clickItem(tv.seatItem({203, 2}));
    CHECK_EQ(clicked, (QList<SeatId>{{203, 2}}));
    CHECK_EQ(tvClicks, 0);

    // In edit mode a click selects the chair instead of reporting it
    staff.setEditMode(true);
    clickItem(staff.seatItem({203, 3}));
    CHECK_EQ(clicked.size(), 1);
    CHECK_EQ(staff.selectedEditorSeat(), (SeatId{203, 3}));
    tv.setEditMode(true);                     // the TV view has no editor
    CHECK(!tv.isEditMode());
}

TEST(scene_shows_occupancy) {
    Event event(FloorPlanStorage::defaultFloorPlan());
    FloorPlanScene staff(FloorPlanScene::Mode::Staff);
    FloorPlanScene tv(FloorPlanScene::Mode::Public);
    staff.setEvent(&event);
    tv.setEvent(&event);

    const Guest::Id guest = event.addGuest(Guest(125, "Mertens", "Greta", 2));
    event.assignSeat({203, 1}, guest);
    event.setPlaceholder({203, 2}, "für Sachsen freihalten");

    CHECK_EQ(staff.displayedState({203, 1}), QStringLiteral("taken"));
    CHECK_EQ(staff.displayedState({203, 2}), QStringLiteral("placeholder"));
    CHECK_EQ(staff.displayedState({203, 3}), QStringLiteral("free"));

    // The TV view knows no placeholders and shows neither names nor notes
    CHECK_EQ(tv.displayedState({203, 1}), QStringLiteral("taken"));
    CHECK_EQ(tv.displayedState({203, 2}), QStringLiteral("taken"));
    CHECK(staff.seatItem({203, 1})->toolTip().contains("Mertens"));
    CHECK(staff.seatItem({203, 2})->toolTip().contains("Sachsen"));
    CHECK(tv.seatItem({203, 1})->toolTip().isEmpty());
    CHECK(tv.seatItem({203, 2})->toolTip().isEmpty());

    // Releasing shows up in both views at once
    event.releaseSeat({203, 1});
    CHECK_EQ(staff.displayedState({203, 1}), QStringLiteral("free"));
    CHECK_EQ(tv.displayedState({203, 1}), QStringLiteral("free"));
}

TEST(scene_marks_full_table_and_selection) {
    Event event(FloorPlanStorage::defaultFloorPlan());
    FloorPlanScene scene(FloorPlanScene::Mode::Staff);
    scene.setEvent(&event);

    event.setPlaceholder({209, 1}, "");
    CHECK(!scene.tableItem(209)->isFull());
    event.setPlaceholder({209, 2}, "");
    CHECK(scene.tableItem(209)->isFull());   // both chairs gone

    scene.setHighlightedSeats({{209, 1}, {209, 2}});
    CHECK_EQ(scene.seatItem({209, 1})->marker(), QStringLiteral("highlighted"));
    scene.setSelectedSeat({209, 1});
    CHECK_EQ(scene.seatItem({209, 1})->marker(), QStringLiteral("selected")); // selection wins
    scene.setSelectedSeat({});
    scene.setHighlightedSeats({});
    CHECK_EQ(scene.seatItem({209, 1})->marker(), QString());
}

TEST(scene_rebuilds_after_layout_changes) {
    Event event(FloorPlanStorage::defaultFloorPlan());
    FloorPlanScene scene(FloorPlanScene::Mode::Staff);
    scene.setEvent(&event);
    const Guest::Id guest = event.addGuest(Guest(125, "Mertens", "Greta", 2));
    event.assignSeat({203, 1}, guest);

    CHECK(event.renumberTable(203, 250));
    CHECK(scene.tableItem(203) == nullptr);
    CHECK(scene.tableItem(250) != nullptr);
    CHECK_EQ(scene.displayedState({250, 1}), QStringLiteral("taken")); // the guest moved along

    CHECK(event.moveTable(250, {10, 0}));
    CHECK_EQ(scene.tableItem(250)->pos(), event.floorPlan().table(250)->bounds().topLeft());
}

TEST(scene_commits_dragged_tables_and_chairs) {
    Event event(FloorPlanStorage::defaultFloorPlan());
    FloorPlanScene scene(FloorPlanScene::Mode::Staff);
    scene.setEvent(&event);
    scene.setEditMode(true);

    const QRectF before = event.floorPlan().table(301)->bounds();
    const QPointF seatBefore = event.floorPlan().positionOf({301, 1});
    const QPointF otherSeatBefore = event.floorPlan().positionOf({302, 1});

    // What a drag does: move the items, then the release commits
    scene.tableItem(301)->moveBy(20, 5);
    scene.seatItem({302, 1})->moveBy(0, -6);
    scene.commitMoves();
    QApplication::processEvents();            // commits happen after the mouse handler

    CHECK_EQ(event.floorPlan().table(301)->bounds(), before.translated(20, 5));
    CHECK_EQ(event.floorPlan().positionOf({301, 1}), seatBefore + QPointF(20, 5)); // chairs follow their table
    CHECK_EQ(event.floorPlan().positionOf({302, 1}), otherSeatBefore + QPointF(0, -6));
    CHECK(event.isModified());
}

TEST(scene_keeps_editor_selection_across_rebuild) {
    Event event(FloorPlanStorage::defaultFloorPlan());
    FloorPlanScene scene(FloorPlanScene::Mode::Staff);
    scene.setEvent(&event);
    scene.setEditMode(true);

    scene.selectTableInEditor(305);
    CHECK_EQ(scene.selectedTable(), 305);
    event.rotateTable(305);                    // rebuilds the scene
    CHECK_EQ(scene.selectedTable(), 305);

    scene.selectSeatInEditor({305, 2});
    CHECK_EQ(scene.selectedTable(), 0);
    CHECK_EQ(scene.selectedEditorSeat(), (SeatId{305, 2}));
    scene.setEditMode(false);
    CHECK(!scene.selectedEditorSeat().isValid());
}
