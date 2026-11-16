#include "TestFramework.h"
#include "TestSupport.h"

#include "io/FloorPlanStorage.h"
#include "ui/FloorPlanItems.h"
#include "ui/FloorPlanScene.h"
#include "ui/MainWindow.h"
#include "ui/TableDialog.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>

using support::answerNumber;
using support::child;
using support::clickMessageBoxButton;

namespace {

/// Main window with the floor plan editor switched on.
struct EditorFixture {
    MainWindow window;
    Guest::Id guest;

    EditorFixture() {
        guest = window.event()->addGuest(Guest(101, "Albrecht", "Anna", 2));
        child<QAction>(window, "actionEditFloorPlan")->setChecked(true);
    }
    ~EditorFixture() { window.event()->setModified(false); }
    Event &event() { return *window.event(); }
    FloorPlanScene &scene() { return *window.floorPlanScene(); }
    QAction *action(const char *name) { return child<QAction>(window, name); }
};

} // namespace

TEST(table_dialog_suggests_next_number_and_rejects_duplicates) {
    const FloorPlan plan = FloorPlanStorage::defaultFloorPlan();
    TableDialog dialog(plan);
    CHECK_EQ(dialog.tableNumber(), 707);                 // highest table is 706

    child<QSpinBox>(dialog, "tableNumberSpinBox")->setValue(203);
    dialog.accept();
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Rejected));
    CHECK(child<QLabel>(dialog, "validationLabel")->text().contains("203"));

    child<QSpinBox>(dialog, "tableNumberSpinBox")->setValue(400);
    child<QComboBox>(dialog, "shapeComboBox")->setCurrentIndex(1);
    child<QSpinBox>(dialog, "seatCountSpinBox")->setValue(6);
    dialog.accept();
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Accepted));

    const Table table = dialog.createTable(QPointF(500, 300));
    CHECK_EQ(table.number(), 400);
    CHECK(table.shape() == TableShape::Round);
    CHECK_EQ(table.seatCount(), 6);
    CHECK_EQ(table.bounds().center(), QPointF(500, 300));
}

TEST(editor_actions_follow_mode_and_selection) {
    MainWindow window;
    QAction *editMode = child<QAction>(window, "actionEditFloorPlan");
    CHECK(!child<QAction>(window, "actionAddTable")->isEnabled());

    editMode->setChecked(true);
    CHECK(window.floorPlanScene()->isEditMode());
    CHECK(child<QAction>(window, "actionAddTable")->isEnabled());
    CHECK(!child<QAction>(window, "actionRemoveTable")->isEnabled());   // nothing selected yet

    window.floorPlanScene()->selectTableInEditor(203);
    CHECK(child<QAction>(window, "actionRenumberTable")->isEnabled());
    CHECK(child<QAction>(window, "actionAddSeat")->isEnabled());
    CHECK(!child<QAction>(window, "actionRemoveSeat")->isEnabled());

    window.floorPlanScene()->selectSeatInEditor({203, 1});
    CHECK(child<QAction>(window, "actionRemoveSeat")->isEnabled());
    CHECK(!child<QAction>(window, "actionRemoveTable")->isEnabled());

    editMode->setChecked(false);
    CHECK(!window.floorPlanScene()->isEditMode());
    CHECK(!child<QAction>(window, "actionRemoveSeat")->isEnabled());
}

TEST(editor_adds_a_table_via_dialog) {
    EditorFixture f;
    support::whenModalOpens([](QWidget *modal) {
        child<QSpinBox>(*modal, "tableNumberSpinBox")->setValue(420);
        child<QSpinBox>(*modal, "seatCountSpinBox")->setValue(4);
        child<QPushButton>(*modal, "createButton")->click();
    });
    f.action("actionAddTable")->trigger();

    const Table *table = f.event().floorPlan().table(420);
    CHECK(table != nullptr);
    if (table != nullptr) {
        CHECK_EQ(table->seatCount(), 4);
        CHECK(QRectF(0, 0, 1420, 820).contains(table->bounds()));
    }
    CHECK_EQ(f.scene().selectedTable(), 420);             // the new table is selected for dragging
    CHECK(f.scene().seatItem({420, 4}) != nullptr);
    CHECK_EQ(child<QComboBox>(f.window, "tableFilterComboBox")->findData(420) > 0, true);
}

TEST(editor_renumbers_a_table_and_keeps_its_guests) {
    EditorFixture f;
    f.event().assignSeat({203, 1}, f.guest);
    f.scene().selectTableInEditor(203);

    answerNumber(250);
    f.action("actionRenumberTable")->trigger();
    CHECK(f.event().floorPlan().table(203) == nullptr);
    CHECK_EQ(f.event().seatsOfGuest(f.guest), (QList<SeatId>{{250, 1}}));
    CHECK_EQ(f.scene().selectedTable(), 250);

    // A number that already exists is refused with a message
    clickMessageBoxButton(QStringLiteral("OK"));
    answerNumber(204);
    f.action("actionRenumberTable")->trigger();
    QApplication::processEvents();
    CHECK(f.event().floorPlan().table(250) != nullptr);

    // Double-clicking a table in the editor renumbers it as well
    answerNumber(260);
    emit f.scene().tableDoubleClicked(250);
    QApplication::processEvents();
    CHECK(f.event().floorPlan().table(260) != nullptr);
}

TEST(editor_renumbers_rotates_and_removes) {
    EditorFixture f;
    f.event().assignSeat({301, 2}, f.guest);

    // Seat number
    f.scene().selectSeatInEditor({301, 2});
    answerNumber(9);
    f.action("actionRenumberSeat")->trigger();
    CHECK(f.event().floorPlan().contains({301, 9}));
    CHECK_EQ(f.event().seatsOfGuest(f.guest), (QList<SeatId>{{301, 9}}));

    // Double-click on a chair in the editor renumbers it
    answerNumber(7);
    emit f.scene().seatDoubleClicked({301, 1});
    QApplication::processEvents();
    CHECK(f.event().floorPlan().contains({301, 7}));

    // Rotate
    f.scene().selectTableInEditor(301);
    const QSizeF before = f.event().floorPlan().table(301)->bounds().size();
    f.action("actionRotateTable")->trigger();
    CHECK_EQ(f.event().floorPlan().table(301)->bounds().size(), before.transposed());

    // Add a chair next to the selected table
    f.action("actionAddSeat")->trigger();
    CHECK_EQ(f.event().floorPlan().table(301)->seatCount(), 5);
    CHECK(f.scene().selectedEditorSeat().isValid());

    // Remove an occupied chair: asks first
    f.scene().selectSeatInEditor({301, 9});
    clickMessageBoxButton(QStringLiteral("Entfernen"));
    f.action("actionRemoveSeat")->trigger();
    CHECK(!f.event().floorPlan().contains({301, 9}));
    CHECK(f.event().seatsOfGuest(f.guest).isEmpty());

    // Remove the table
    f.scene().selectTableInEditor(301);
    clickMessageBoxButton(QStringLiteral("Abbrechen"));
    f.action("actionRemoveTable")->trigger();
    CHECK(f.event().floorPlan().table(301) != nullptr);
    clickMessageBoxButton(QStringLiteral("Entfernen"));
    f.action("actionRemoveTable")->trigger();
    CHECK(f.event().floorPlan().table(301) == nullptr);
    CHECK(f.scene().tableItem(301) == nullptr);
}

TEST(editor_mode_blocks_seat_assignment) {
    EditorFixture f;
    child<QAction>(f.window, "actionEditFloorPlan")->setChecked(false);
    f.window.selectGuest(f.guest);
    child<QPushButton>(f.window, "assignSeatsButton")->click();
    CHECK_EQ(f.window.assigningGuest(), f.guest);

    // Switching the editor on ends the chair picking
    child<QAction>(f.window, "actionEditFloorPlan")->setChecked(true);
    CHECK_EQ(f.window.assigningGuest(), Guest::InvalidId);
}

TEST(editor_applies_a_template) {
    EditorFixture f;
    f.event().assignSeat({203, 1}, f.guest);
    f.event().assignSeat({701, 1}, f.guest);

    // Template = the default plan without the hall
    FloorPlan withoutHall;
    withoutHall.setSize(f.event().floorPlan().size());
    for (const Table &table : f.event().floorPlan().tables()) {
        if (table.number() < 700) {
            withoutHall.addTable(table);
        }
    }
    QTemporaryDir directory;
    const QString path = directory.filePath(QStringLiteral("ohne Saal.tableplan"));
    CHECK(FloorPlanStorage::save(withoutHall, path));
    const std::optional<FloorPlan> loaded = FloorPlanStorage::load(path);
    CHECK(loaded.has_value());

    f.window.applyFloorPlan(*loaded);
    CHECK_EQ(f.event().floorPlan().tables().size(), 21);
    CHECK_EQ(f.event().seatsOfGuest(f.guest), (QList<SeatId>{{203, 1}}));
    CHECK(f.scene().tableItem(701) == nullptr);
}
