#include "TestFramework.h"
#include "TestSupport.h"

#include "io/UpdateChecker.h"
#include "ui/BadgeMenu.h"
#include "ui/FloorPlanScene.h"
#include "ui/GuestDialog.h"
#include "ui/ImportDialog.h"
#include "ui/MainWindow.h"
#include "ui/SeatDialog.h"
#include "ui/TableDialog.h"
#include "ui/ViewerWindow.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QPushButton>
#include <QVersionNumber>

namespace {

/// Fills the event with the invented sample list and seats part of the guests.
void fillWithDemoData(Event &event) {
    ImportDialog import;
    import.loadFile(support::samplePdfPath());
    event.mergeGuests(import.guests(), true);

    const QStringList states = {QStringLiteral("Sachsen"), QStringLiteral("Berlin"), QStringLiteral("Bayern"),
                                QStringLiteral("Mecklenburg-Vorpommern")};
    const QStringList groups = {QStringLiteral("Kegelclub"), QString(), QStringLiteral("Chor"), QString(), QString()};
    const QHash<int, Badges> badges = {
        {22, {{BadgeSymbol::Star, BadgeColour::Yellow}}},
        {113, {{BadgeSymbol::Star, BadgeColour::Yellow}, {BadgeSymbol::Cake, BadgeColour::Purple}}},
        {115, {{BadgeSymbol::Leaf, BadgeColour::Green}}},
        {122, {{BadgeSymbol::Wheelchair, BadgeColour::Blue}}},
        {125, {{BadgeSymbol::Heart, BadgeColour::Red}}},
        {212, {{BadgeSymbol::Attention, BadgeColour::Orange}}},
        {225, {{BadgeSymbol::Cake, BadgeColour::Purple}}},
        {312, {{BadgeSymbol::Star, BadgeColour::Yellow}}},
        {321, {{BadgeSymbol::Leaf, BadgeColour::Green}}},
        {325, {{BadgeSymbol::Star, BadgeColour::Yellow}, {BadgeSymbol::Wheelchair, BadgeColour::Blue}}},
        {413, {{BadgeSymbol::Heart, BadgeColour::Red}}},
        {421, {{BadgeSymbol::Star, BadgeColour::Yellow}, {BadgeSymbol::Paw, BadgeColour::Grey}}},
    };
    int index = 0;
    for (const Guest &original : event.guests()) {
        Guest guest = original;
        guest.setBadges(badges.value(guest.roomNumber()));
        guest.setState(states.at(index % states.size()));
        guest.setGroup(groups.at(index % groups.size()));
        if (index % 3 == 0) {
            guest.setDisplayName(QStringLiteral("Familie %1").arg(guest.lastName()));
        }
        event.updateGuest(guest);
        ++index;
    }

    event.setPlaceholder({704, 7}, QStringLiteral("Band"));
    event.setPlaceholder({704, 8}, QStringLiteral("Band"));
    event.setPlaceholder({213, 4}, QStringLiteral("für Nachzügler freihalten"));

    // The first 30 rooms get adjacent seats, the rest stays open.
    int placedGuests = 0;
    for (const Guest &guest : event.guests()) {
        if (placedGuests == 30) {
            break;
        }
        for (const SeatId start : event.floorPlan().allSeats()) {
            const QList<SeatId> seats = event.suggestSeats(start, guest.personCount());
            if (seats.size() == guest.personCount()) {
                for (const SeatId seat : seats) {
                    event.assignSeat(seat, guest.id());
                }
                ++placedGuests;
                break;
            }
        }
    }
}

} // namespace

// Optional: writes pictures of all windows with invented data, e.g. for the README.
//   TABLEIO_SCREENSHOT_DIR=docs/screenshots  tableio_tests screenshots
TEST(screenshots_of_all_windows) {
    const QString directory = qEnvironmentVariable("TABLEIO_SCREENSHOT_DIR");
    if (directory.isEmpty()) {
        return;
    }
    QDir().mkpath(directory);
    const auto save = [&directory](QWidget &widget, const char *name) {
        CHECK(widget.grab().save(QDir(directory).filePath(QString::fromLatin1(name))));
    };

    QApplication::setApplicationVersion(QStringLiteral("1.1.0")); // shown at the bottom right
    MainWindow window;
    emit window.updateChecker()->upToDate();
    window.resize(1760, 950);
    window.event()->setName(QStringLiteral("Silvester 2026"));
    fillWithDemoData(*window.event());
    QApplication::processEvents();
    window.grab(); // lays out the window, only then can the list scroll to the selected guest

    window.selectGuest(window.event()->guestByRoom(421)->id());
    support::child<QPushButton>(window, "assignSeatsButton")->click();   // picking chairs for room 421
    save(window, "mainwindow-guest.png");

    window.selectSeat({213, 4});
    save(window, "mainwindow-seat.png");

    support::child<QAction>(window, "actionEditFloorPlan")->setChecked(true);
    window.floorPlanScene()->selectTableInEditor(205);
    save(window, "mainwindow-editor.png");
    support::child<QAction>(window, "actionEditFloorPlan")->setChecked(false);

    // Only the corner with the offer of a new version
    emit window.updateChecker()->updateAvailable(QVersionNumber(1, 2, 0), UpdateChecker::downloadPage());
    QApplication::processEvents();
    CHECK(window.grab(QRect(window.width() - 700, window.height() - 170, 700, 170))
              .save(QDir(directory).filePath(QStringLiteral("update-available.png"))));

    window.viewerWindow()->resize(1280, 760);
    save(*window.viewerWindow(), "tv-view.png");

    ImportDialog import;
    import.loadFile(support::samplePdfPath());
    save(import, "import-dialog.png");

    // The context menu of the guest list (see MainWindow::showGuestContextMenu)
    window.selectGuest(window.event()->guestByRoom(22)->id());
    BadgeMenu menu;
    menu.setBadges(window.event()->guestByRoom(22)->badges());
    menu.addSeparator();
    menu.addActions({support::child<QAction>(window, "actionEditGuest"),
                     support::child<QAction>(window, "actionRemoveGuest")});
    save(menu, "badge-menu.png");

    GuestDialog guest(*window.event());
    guest.setGuest(*window.event()->guestByRoom(421));
    save(guest, "guest-dialog.png");

    SeatDialog seat(*window.event(), {706, 1});
    seat.preselectGuest(window.event()->guestByRoom(425)->id());
    save(seat, "seat-dialog.png");

    TableDialog table(window.event()->floorPlan());
    save(table, "table-dialog.png");

    window.event()->setModified(false);
    QApplication::setApplicationVersion(QString());
}
