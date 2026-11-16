#include "TestFramework.h"
#include "TestSupport.h"

#include "io/EventStorage.h"
#include "io/FloorPlanStorage.h"
#include "ui/FloorPlanItems.h"
#include "ui/FloorPlanScene.h"
#include "ui/GuestDialog.h"
#include "ui/GuestTableModel.h"
#include "ui/MainWindow.h"
#include "ui/SeatDialog.h"
#include "ui/ViewerWindow.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QEventLoop>
#include <QGraphicsView>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimer>

using support::child;

namespace {

QString currentPage(MainWindow &window) {
    return child<QStackedWidget>(window, "detailStack")->currentWidget()->objectName();
}

/// Runs the event loop for a while (e.g. for the autosave timer).
void waitMs(int milliseconds) {
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

using support::clickMessageBoxButton;

/// Window with two guests: room 101 (2 persons) and room 102 (3 persons).
struct Fixture {
    MainWindow window;
    Guest::Id albrecht;
    Guest::Id baumann;

    Fixture() {
        albrecht = window.event()->addGuest(Guest(101, "Albrecht", "Anna", 2));
        baumann = window.event()->addGuest(Guest(102, "Baumann", "Bernd", 3));
    }
    ~Fixture() {
        window.event()->setModified(false); // otherwise the window asks on closing
    }
    Event &event() { return *window.event(); }
    void click(SeatId seat) { emit window.floorPlanScene()->seatClicked(seat); }
};

} // namespace

TEST(mainwindow_starts_with_default_plan) {
    MainWindow window;
    CHECK(window.event() != nullptr);
    CHECK(window.event()->guests().isEmpty());
    CHECK(!window.event()->isModified());
    CHECK(window.filePath().isEmpty());
    CHECK(window.event()->floorPlan() == FloorPlanStorage::defaultFloorPlan());
    CHECK_EQ(currentPage(window), QStringLiteral("noSelectionPage"));
    CHECK_EQ(child<QProgressBar>(window, "placementProgressBar")->format(), QStringLiteral("Noch keine Gäste geladen"));
    CHECK(!child<QAction>(window, "actionEditGuest")->isEnabled());
    CHECK(window.windowTitle().contains("Silvester"));
    // One entry per table plus "Alle Tische"
    CHECK_EQ(child<QComboBox>(window, "tableFilterComboBox")->count(), 28);
}

TEST(mainwindow_guest_table_has_sortable_group_and_display_name) {
    Fixture f;
    auto *view = child<QTableView>(f.window, "guestTableView");
    CHECK(view->isSortingEnabled());
    CHECK_EQ(view->model()->headerData(GuestTableModel::DisplayNameColumn, Qt::Horizontal).toString(),
             QStringLiteral("Anzeigename"));

    Guest grouped = *f.event().guest(f.baumann);
    grouped.setGroup("Chor");
    f.event().updateGuest(grouped);

    // Sorting by group (what a click on the column header does): the guest with a group comes first
    view->sortByColumn(GuestTableModel::GroupColumn, Qt::AscendingOrder);
    CHECK_EQ(view->model()->index(0, GuestTableModel::RoomColumn).data().toString(), QStringLiteral("102"));
}

TEST(mainwindow_shows_guest_details_on_selection) {
    Fixture f;
    f.event().assignSeat({203, 1}, f.albrecht);
    f.window.selectGuest(f.albrecht);

    CHECK_EQ(f.window.selectedGuest(), f.albrecht);
    CHECK_EQ(currentPage(f.window), QStringLiteral("guestDetailPage"));
    CHECK_EQ(child<QLabel>(f.window, "guestRoomValueLabel")->text(), QStringLiteral("101"));
    CHECK_EQ(child<QLabel>(f.window, "guestSeatsValueLabel")->text(), QStringLiteral("203/1"));
    CHECK_EQ(child<QLabel>(f.window, "guestPlacementValueLabel")->text(), QStringLiteral("1 von 2 platziert"));
    CHECK(child<QAction>(f.window, "actionEditGuest")->isEnabled());
    // The plan highlights the guest's seats
    CHECK_EQ(f.window.floorPlanScene()->seatItem({203, 1})->marker(), QStringLiteral("highlighted"));

    child<QPushButton>(f.window, "releaseGuestSeatsButton")->click();
    CHECK(f.event().seatsOfGuest(f.albrecht).isEmpty());
    CHECK_EQ(child<QLabel>(f.window, "guestSeatsValueLabel")->text(), QStringLiteral("noch nicht platziert"));
}

TEST(mainwindow_shows_seat_details_on_click) {
    Fixture f;
    f.event().setPlaceholder({203, 2}, "Technik");
    f.window.selectGuest(f.albrecht);

    f.click({203, 2});
    CHECK_EQ(f.window.selectedSeat(), (SeatId{203, 2}));
    CHECK_EQ(f.window.selectedGuest(), Guest::InvalidId);   // guest and seat are never both selected
    CHECK_EQ(currentPage(f.window), QStringLiteral("seatDetailPage"));
    CHECK_EQ(child<QLabel>(f.window, "seatDetailTitleLabel")->text(), QStringLiteral("Tisch 203 / Platz 2"));
    CHECK_EQ(child<QLabel>(f.window, "seatStatusValueLabel")->text(), QStringLiteral("Platzhalter"));
    CHECK_EQ(child<QLabel>(f.window, "seatNoteValueLabel")->text(), QStringLiteral("Technik"));

    child<QPushButton>(f.window, "releaseSeatButton")->click();
    CHECK(f.event().occupancy({203, 2}).isFree());
    CHECK_EQ(child<QLabel>(f.window, "seatStatusValueLabel")->text(), QStringLiteral("frei"));
}

TEST(mainwindow_real_click_in_scaled_plan_selects_seat) {
    // The plan is scaled to the window. A real mouse click must still reach the right chair.
    Fixture f;
    f.window.resize(1300, 720);
    f.window.show();
    QApplication::processEvents();

    auto *view = child<QGraphicsView>(f.window, "floorPlanView");
    CHECK(view->transform().m11() < 1.0);             // the 1420 units wide plan is scaled down
    const QPoint position = view->mapFromScene(f.event().floorPlan().positionOf({705, 4}));
    for (const QEvent::Type type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        QMouseEvent click(type, QPointF(position), view->viewport()->mapToGlobal(QPointF(position)),
                          Qt::LeftButton, type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton,
                          Qt::NoModifier);
        QApplication::sendEvent(view->viewport(), &click);
    }
    CHECK_EQ(f.window.selectedSeat(), (SeatId{705, 4}));
    CHECK_EQ(currentPage(f.window), QStringLiteral("seatDetailPage"));
    f.window.hide();
}

// --- Picking chairs for a selected guest -------------------------------------

TEST(mainwindow_assign_seats_by_clicking_chairs) {
    Fixture f;
    f.window.selectGuest(f.baumann);                  // 3 persons
    auto *assignButton = child<QPushButton>(f.window, "assignSeatsButton");
    assignButton->click();
    CHECK_EQ(f.window.assigningGuest(), f.baumann);
    CHECK(assignButton->text().contains("beenden"));

    // Each click on a free chair places one person - no dialog, any table
    f.click({301, 1});
    f.click({704, 5});
    CHECK_EQ(f.event().seatsOfGuest(f.baumann), (QList<SeatId>{{301, 1}, {704, 5}}));
    CHECK_EQ(f.window.assigningGuest(), f.baumann);   // one person still open
    CHECK(f.window.statusBar()->currentMessage().contains("noch 1 offen"));
    CHECK_EQ(child<QLabel>(f.window, "guestPlacementValueLabel")->text(), QStringLiteral("2 von 3 platziert"));
    CHECK_EQ(f.window.selectedGuest(), f.baumann);    // the guest stays selected

    // The last chair ends the mode by itself
    f.click({301, 2});
    CHECK_EQ(f.event().seatsOfGuest(f.baumann).size(), 3);
    CHECK_EQ(f.window.assigningGuest(), Guest::InvalidId);
    CHECK_EQ(assignButton->text(), QStringLiteral("Plätze zuweisen …"));
    CHECK(!assignButton->isEnabled());                // nobody left to place
    CHECK(f.window.statusBar()->currentMessage().contains("alle Plätze vergeben"));
}

TEST(mainwindow_assign_mode_skips_taken_chairs_and_takes_back_own_ones) {
    Fixture f;
    f.event().setPlaceholder({301, 1}, "");
    f.event().assignSeat({301, 2}, f.baumann);
    f.window.selectGuest(f.albrecht);
    child<QPushButton>(f.window, "assignSeatsButton")->click();

    f.click({301, 1});                                // placeholder
    f.click({301, 2});                                // another guest
    CHECK(f.event().seatsOfGuest(f.albrecht).isEmpty());
    CHECK(f.window.statusBar()->currentMessage().contains("nicht frei"));

    f.click({301, 3});
    CHECK_EQ(f.event().seatsOfGuest(f.albrecht), (QList<SeatId>{{301, 3}}));
    f.click({301, 3});                                // own chair again: released
    CHECK(f.event().seatsOfGuest(f.albrecht).isEmpty());
    CHECK_EQ(f.window.assigningGuest(), f.albrecht);
}

TEST(mainwindow_assign_mode_can_be_ended) {
    Fixture f;
    f.window.selectGuest(f.albrecht);
    auto *assignButton = child<QPushButton>(f.window, "assignSeatsButton");
    assignButton->click();
    f.click({301, 3});
    assignButton->click();                            // second click ends the mode
    CHECK_EQ(f.window.assigningGuest(), Guest::InvalidId);
    CHECK_EQ(assignButton->text(), QStringLiteral("Plätze zuweisen …"));
    CHECK(assignButton->isEnabled());                 // one person is still open

    f.click({301, 4});                                // a normal click only selects
    CHECK_EQ(f.window.selectedSeat(), (SeatId{301, 4}));
    CHECK_EQ(f.event().seatsOfGuest(f.albrecht), (QList<SeatId>{{301, 3}}));

    // Selecting another guest also ends the mode
    f.window.selectGuest(f.albrecht);
    assignButton->click();
    f.window.selectGuest(f.baumann);
    CHECK_EQ(f.window.assigningGuest(), Guest::InvalidId);
}

TEST(mainwindow_assigns_guest_via_seat_dialog) {
    Fixture f;
    f.window.selectSeat({203, 1});

    const Guest::Id guest = f.baumann;
    support::whenModalOpens([guest](QWidget *modal) {
        auto *dialog = qobject_cast<SeatDialog *>(modal);
        CHECK(dialog != nullptr);
        if (dialog != nullptr) {
            dialog->preselectGuest(guest);
            dialog->accept();
        } else {
            modal->close();
        }
    });
    child<QPushButton>(f.window, "assignGuestToSeatButton")->click();

    // Three persons -> three neighbouring seats at the same table
    const QList<SeatId> seats = f.event().seatsOfGuest(f.baumann);
    CHECK_EQ(seats.size(), 3);
    CHECK(seats.contains({203, 1}));
    for (const SeatId seat : seats) {
        CHECK_EQ(seat.table, 203);
    }
    CHECK_EQ(f.window.selectedGuest(), f.baumann);
}

// --- Guests, progress, filters -------------------------------------------------

TEST(mainwindow_adds_edits_and_removes_guest_via_dialogs) {
    Fixture f;

    support::whenModalOpens([](QWidget *modal) {
        CHECK(qobject_cast<GuestDialog *>(modal) != nullptr);
        child<QLineEdit>(*modal, "lastNameEdit")->setText("Claussen");
        child<QPushButton>(*modal, "saveButton")->click();
    });
    child<QAction>(f.window, "actionAddGuest")->trigger();
    CHECK_EQ(f.event().guests().size(), 3);
    const Guest::Id added = f.event().guests().last().id();
    CHECK_EQ(f.window.selectedGuest(), added);        // the new guest is selected right away

    support::whenModalOpens([](QWidget *modal) {
        child<QLineEdit>(*modal, "firstNameEdit")->setText("Clara");
        child<QPushButton>(*modal, "saveButton")->click();
    });
    child<QAction>(f.window, "actionEditGuest")->trigger();
    CHECK_EQ(f.event().guest(added)->fullName(), QStringLiteral("Claussen, Clara"));
    CHECK_EQ(f.window.selectedGuest(), added);        // selection survives the table rebuild

    clickMessageBoxButton(QStringLiteral("Abbrechen"));
    child<QAction>(f.window, "actionRemoveGuest")->trigger();
    CHECK_EQ(f.event().guests().size(), 3);

    clickMessageBoxButton(QStringLiteral("Entfernen"));
    child<QAction>(f.window, "actionRemoveGuest")->trigger();
    CHECK_EQ(f.event().guests().size(), 2);
    CHECK(f.event().guest(added) == nullptr);
    CHECK_EQ(currentPage(f.window), QStringLiteral("noSelectionPage"));
}

TEST(mainwindow_progress_reflects_placement) {
    Fixture f;
    auto *bar = child<QProgressBar>(f.window, "placementProgressBar");
    CHECK_EQ(bar->maximum(), 5);
    CHECK_EQ(bar->value(), 0);
    CHECK_EQ(child<QLabel>(f.window, "openPersonsLabel")->text(), QStringLiteral("5 Personen offen · 150 Plätze frei"));

    f.event().assignSeat({203, 1}, f.albrecht);
    f.event().setPlaceholder({203, 2}, "");
    CHECK_EQ(bar->value(), 1);
    CHECK_EQ(child<QLabel>(f.window, "openPersonsLabel")->text(), QStringLiteral("4 Personen offen · 148 Plätze frei"));
    CHECK_EQ(child<QLabel>(f.window, "placeholderCountLabel")->text(), QStringLiteral("1 Platzhalter aktiv"));
}

TEST(mainwindow_filters_guest_list) {
    Fixture f;
    f.event().assignSeat({203, 1}, f.albrecht);
    auto *view = child<QTableView>(f.window, "guestTableView");
    CHECK_EQ(view->model()->rowCount(), 2);

    child<QLineEdit>(f.window, "guestSearchEdit")->setText("baum");
    CHECK_EQ(view->model()->rowCount(), 1);
    child<QLineEdit>(f.window, "guestSearchEdit")->clear();

    child<QComboBox>(f.window, "placementFilterComboBox")->setCurrentIndex(2);   // partially placed
    CHECK_EQ(view->model()->rowCount(), 1);
    child<QComboBox>(f.window, "placementFilterComboBox")->setCurrentIndex(0);

    auto *tableFilter = child<QComboBox>(f.window, "tableFilterComboBox");
    tableFilter->setCurrentIndex(tableFilter->findData(203));
    CHECK_EQ(view->model()->rowCount(), 1);
    tableFilter->setCurrentIndex(tableFilter->findData(204));
    CHECK_EQ(view->model()->rowCount(), 0);

    // Renumbering the selected table keeps the filter on that table
    tableFilter->setCurrentIndex(tableFilter->findData(203));
    f.event().renumberTable(203, 250);
    CHECK(tableFilter->findData(203) < 0);
    CHECK(tableFilter->findData(250) >= 0);
    tableFilter->setCurrentIndex(tableFilter->findData(250));
    CHECK_EQ(view->model()->rowCount(), 1);
}

TEST(mainwindow_tv_view_shows_same_occupancy_without_details) {
    Fixture f;
    f.event().assignSeat({203, 1}, f.albrecht);
    f.event().setPlaceholder({203, 2}, "geheim");

    FloorPlanScene *tv = f.window.viewerWindow()->floorPlanScene();
    CHECK_EQ(tv->displayedState({203, 1}), QStringLiteral("taken"));
    CHECK_EQ(tv->displayedState({203, 2}), QStringLiteral("taken"));   // placeholder = not available
    CHECK_EQ(tv->displayedState({203, 3}), QStringLiteral("free"));
    CHECK_EQ(f.window.floorPlanScene()->displayedState({203, 2}), QStringLiteral("placeholder"));

    for (QGraphicsItem *item : tv->items()) {
        CHECK(!item->toolTip().contains("Albrecht"));
        CHECK(!item->toolTip().contains("geheim"));
    }
    CHECK(child<QLabel>(*f.window.viewerWindow(), "titleLabel")->text().contains("Silvester"));

    // Layout changes reach the TV view as well
    f.event().renumberTable(203, 250);
    CHECK_EQ(tv->displayedState({250, 1}), QStringLiteral("taken"));
}

// --- Saving --------------------------------------------------------------------

TEST(mainwindow_saves_and_reopens_event_with_its_layout) {
    QTemporaryDir directory;
    const QString path = directory.filePath(QStringLiteral("Silvester Test.tableio"));
    {
        Fixture f;
        QStringList reportedPaths;
        QObject::connect(&f.window, &MainWindow::filePathChanged, [&reportedPaths](const QString &p) { reportedPaths.append(p); });
        f.event().assignSeat({203, 1}, f.albrecht);
        f.event().setPlaceholder({704, 3}, "Band");
        f.event().renumberTable(209, 299);
        CHECK(f.window.isWindowModified());

        CHECK(f.window.saveToFile(path));
        CHECK(!f.event().isModified());
        CHECK(!f.window.isWindowModified());
        CHECK_EQ(f.window.filePath(), path);
        CHECK_EQ(reportedPaths, QStringList{path});
    }

    MainWindow reopened;
    CHECK(reopened.openFile(path));
    CHECK_EQ(reopened.event()->guests().size(), 2);
    CHECK_EQ(reopened.event()->seatsOfGuest(reopened.event()->guestByRoom(101)->id()), (QList<SeatId>{{203, 1}}));
    CHECK_EQ(reopened.event()->occupancy({704, 3}).note, QStringLiteral("Band"));
    CHECK(reopened.event()->floorPlan().table(299) != nullptr);   // the edited layout came back
    CHECK(reopened.event()->floorPlan().table(209) == nullptr);
    CHECK(!reopened.event()->isModified());
    CHECK_EQ(reopened.floorPlanScene()->displayedState({203, 1}), QStringLiteral("taken"));
    CHECK_EQ(reopened.viewerWindow()->floorPlanScene()->displayedState({704, 3}), QStringLiteral("taken"));
}

TEST(mainwindow_autosaves_after_changes) {
    QTemporaryDir directory;
    const QString path = directory.filePath(QStringLiteral("autosave.tableio"));
    Fixture f;
    CHECK(f.window.saveToFile(path));

    f.event().assignSeat({203, 1}, f.albrecht);
    CHECK(f.event().isModified());
    waitMs(1600);                                     // autosave runs 1 s after the last change
    CHECK(!f.event().isModified());

    const auto fromDisk = EventStorage::load(path, FloorPlan());
    CHECK(fromDisk != nullptr);
    if (fromDisk) {
        CHECK_EQ(fromDisk->placedPersons(), 1);
    }
}

TEST(mainwindow_does_not_autosave_without_file) {
    Fixture f;
    f.event().assignSeat({203, 1}, f.albrecht);
    waitMs(1300);
    CHECK(f.event().isModified());                    // without a file name the change stays pending
    CHECK(f.window.filePath().isEmpty());
}

TEST(mainwindow_new_event_replaces_everything) {
    Fixture f;
    f.event().assignSeat({203, 1}, f.albrecht);
    f.window.selectGuest(f.albrecht);

    FloorPlan custom = support::smallFloorPlan();
    f.window.newEvent(QStringLiteral("Sommerfest"), QDate(2027, 7, 3), custom);
    CHECK(f.window.event()->guests().isEmpty());
    CHECK_EQ(f.window.event()->name(), QStringLiteral("Sommerfest"));
    CHECK(f.window.event()->floorPlan() == custom);
    CHECK(!f.window.event()->isModified());
    CHECK(f.window.windowTitle().contains("Sommerfest"));
    CHECK_EQ(currentPage(f.window), QStringLiteral("noSelectionPage"));
    CHECK(f.window.floorPlanScene()->tableItem(203) == nullptr);
    CHECK(f.window.floorPlanScene()->tableItem(1) != nullptr);
    CHECK_EQ(child<QComboBox>(f.window, "tableFilterComboBox")->count(), 3);
    CHECK_EQ(child<QTableView>(f.window, "guestTableView")->model()->rowCount(), 0);
}
