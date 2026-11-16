#include "TestFramework.h"
#include "TestSupport.h"

#include "ui/GuestFilterProxyModel.h"
#include "ui/GuestTableModel.h"
#include "ui/ImportPreviewModel.h"

namespace {

QString cell(const QAbstractItemModel &model, int row, int column) {
    return model.index(row, column).data().toString();
}

InhouseEntry entry(int room, const QString &lastName, int adults, const QString &category = QStringLiteral("DZM")) {
    InhouseEntry result;
    result.roomNumber = room;
    result.lastName = lastName;
    result.firstName = QStringLiteral("Test");
    result.adults = adults;
    result.category = category;
    return result;
}

} // namespace

// --- GuestTableModel -----------------------------------------------------------

TEST(guest_model_shows_guests) {
    const auto event = support::smallEvent();
    GuestTableModel model;
    CHECK_EQ(model.rowCount(), 0);   // empty without an event

    model.setEvent(event.get());
    CHECK_EQ(model.rowCount(), 2);
    CHECK_EQ(model.columnCount(), static_cast<int>(GuestTableModel::ColumnCount));
    CHECK_EQ(cell(model, 0, GuestTableModel::RoomColumn), QStringLiteral("101"));
    CHECK_EQ(cell(model, 0, GuestTableModel::NameColumn), QStringLiteral("Albrecht, Anna"));
    CHECK_EQ(cell(model, 1, GuestTableModel::PersonsColumn), QStringLiteral("3"));
    CHECK_EQ(cell(model, 0, GuestTableModel::SeatsColumn), QStringLiteral("–"));
    CHECK_EQ(cell(model, 0, GuestTableModel::StatusColumn), QStringLiteral("offen"));
    CHECK_EQ(model.headerData(GuestTableModel::NameColumn, Qt::Horizontal).toString(), QStringLiteral("Name"));
    CHECK_EQ(model.guestIdAt(1), 2);
    CHECK_EQ(model.rowOfGuest(2), 1);
    CHECK_EQ(model.rowOfGuest(99), -1);
    CHECK_EQ(model.guestIdAt(7), Guest::InvalidId);
}

TEST(guest_model_follows_event_changes) {
    const auto event = support::smallEvent();
    GuestTableModel model;
    model.setEvent(event.get());
    int resets = 0;
    int dataChanges = 0;
    QObject::connect(&model, &QAbstractItemModel::modelReset, [&resets] { ++resets; });
    QObject::connect(&model, &QAbstractItemModel::dataChanged, [&dataChanges] { ++dataChanges; });

    event->assignSeat({1, 1}, 2);
    CHECK_EQ(dataChanges, 1);
    CHECK_EQ(cell(model, 1, GuestTableModel::SeatsColumn), QStringLiteral("1/1"));
    CHECK_EQ(cell(model, 1, GuestTableModel::StatusColumn), QStringLiteral("1 von 3"));

    event->assignSeat({1, 2}, 2);
    event->assignSeat({1, 3}, 2);
    CHECK_EQ(cell(model, 1, GuestTableModel::SeatsColumn), QStringLiteral("1/1, 1/2, 1/3"));
    CHECK_EQ(cell(model, 1, GuestTableModel::StatusColumn), QStringLiteral("platziert"));

    event->addGuest(Guest(103, "Claussen", "Clara", 1));
    CHECK_EQ(resets, 1);
    CHECK_EQ(model.rowCount(), 3);

    // Renumbering a table updates the seat column
    event->renumberTable(1, 8);
    CHECK_EQ(cell(model, 1, GuestTableModel::SeatsColumn), QStringLiteral("8/1, 8/2, 8/3"));
}

TEST(guest_proxy_sorts_by_display_name_and_group) {
    const auto event = support::smallEvent();
    const auto addGuest = [&event](int room, const char *displayName, const char *group) {
        Guest guest(room, "Gast", "", 1);
        guest.setDisplayName(displayName);
        guest.setGroup(group);
        return event->addGuest(guest);
    };
    addGuest(201, "Familie Zander", "Kegelclub");
    addGuest(202, "Familie Abel", "");
    addGuest(203, "", "Chor");
    addGuest(204, "Familie Meier", "Kegelclub");

    GuestTableModel model;
    model.setEvent(event.get());
    GuestFilterProxyModel proxy;
    proxy.setSourceModel(&model);
    CHECK_EQ(model.headerData(GuestTableModel::DisplayNameColumn, Qt::Horizontal).toString(), QStringLiteral("Anzeigename"));
    CHECK_EQ(model.headerData(GuestTableModel::GroupColumn, Qt::Horizontal).toString(), QStringLiteral("Gruppe"));

    const auto rooms = [&proxy] {
        QStringList result;
        for (int row = 0; row < proxy.rowCount(); ++row) {
            result.append(cell(proxy, row, GuestTableModel::RoomColumn));
        }
        return result;
    };

    // Display name alphabetically, guests without one at the end
    proxy.sort(GuestTableModel::DisplayNameColumn, Qt::AscendingOrder);
    CHECK_EQ(rooms().mid(0, 3), (QStringList{"202", "204", "201"}));
    CHECK_EQ(cell(proxy, 0, GuestTableModel::DisplayNameColumn), QStringLiteral("Familie Abel"));

    // Group alphabetically, rooms in order within a group, guests without a group at the end
    proxy.sort(GuestTableModel::GroupColumn, Qt::AscendingOrder);
    CHECK_EQ(rooms().mid(0, 3), (QStringList{"203", "201", "204"}));
    CHECK_EQ(cell(proxy, 1, GuestTableModel::GroupColumn), QStringLiteral("Kegelclub"));
    CHECK_EQ(proxy.rowCount(), 6);
}

TEST(guest_proxy_sorts_by_state) {
    const auto event = support::smallEvent();
    // The staff sets the state by hand - so most guests have none at first
    for (const auto &[room, state] : QList<QPair<int, const char *>>{{301, "Sachsen"}, {302, "Bayern"}, {303, "Sachsen"}}) {
        Guest guest(room, "Gast", "", 1);
        guest.setState(state);
        event->addGuest(guest);
    }
    GuestTableModel model;
    model.setEvent(event.get());
    GuestFilterProxyModel proxy;
    proxy.setSourceModel(&model);
    CHECK_EQ(model.headerData(GuestTableModel::StateColumn, Qt::Horizontal).toString(), QStringLiteral("Bundesland"));

    proxy.sort(GuestTableModel::StateColumn, Qt::AscendingOrder);
    QStringList order;
    for (int row = 0; row < proxy.rowCount(); ++row) {
        order.append(cell(proxy, row, GuestTableModel::RoomColumn));
    }
    // Bayern, then Sachsen (rooms in order), then the guests without a state
    CHECK_EQ(order, (QStringList{"302", "301", "303", "101", "102"}));
    CHECK_EQ(cell(proxy, 0, GuestTableModel::StateColumn), QStringLiteral("Bayern"));
    CHECK(cell(proxy, 4, GuestTableModel::StateColumn).isEmpty());
}

// --- GuestFilterProxyModel -------------------------------------------------------

TEST(guest_proxy_filters_and_sorts) {
    const auto event = support::smallEvent();
    Guest third(22, QStringLiteral("Köhler"), "Rolf", 1);
    third.setState("Sachsen");
    const Guest::Id thirdId = event->addGuest(third);
    event->assignSeat({1, 1}, 2);          // room 102: partially placed
    event->assignSeat({2, 1}, thirdId);    // room 022: fully placed

    GuestTableModel model;
    model.setEvent(event.get());
    GuestFilterProxyModel proxy;
    proxy.setSourceModel(&model);
    CHECK_EQ(proxy.rowCount(), 3);

    // sorting by room is numeric
    proxy.sort(GuestTableModel::RoomColumn, Qt::AscendingOrder);
    CHECK_EQ(cell(proxy, 0, GuestTableModel::RoomColumn), QStringLiteral("022"));
    CHECK_EQ(cell(proxy, 2, GuestTableModel::RoomColumn), QStringLiteral("102"));

    proxy.setSearchText(QStringLiteral("köhl"));
    CHECK_EQ(proxy.rowCount(), 1);
    proxy.setSearchText("10");
    CHECK_EQ(proxy.rowCount(), 2);
    proxy.setSearchText({});

    proxy.setPlacementFilter(PlacementStatus::NotPlaced);
    CHECK_EQ(proxy.rowCount(), 1);
    CHECK_EQ(cell(proxy, 0, GuestTableModel::RoomColumn), QStringLiteral("101"));
    proxy.setPlacementFilter(PlacementStatus::PartiallyPlaced);
    CHECK_EQ(cell(proxy, 0, GuestTableModel::RoomColumn), QStringLiteral("102"));
    proxy.setPlacementFilter(PlacementStatus::FullyPlaced);
    CHECK_EQ(cell(proxy, 0, GuestTableModel::RoomColumn), QStringLiteral("022"));
    proxy.setPlacementFilter(std::nullopt);

    proxy.setStateFilter("Sachsen");
    CHECK_EQ(proxy.rowCount(), 1);
    proxy.setStateFilter("Bayern");
    CHECK_EQ(proxy.rowCount(), 0);
    proxy.setStateFilter({});

    proxy.setTableFilter(2);
    CHECK_EQ(proxy.rowCount(), 1);
    CHECK_EQ(cell(proxy, 0, GuestTableModel::RoomColumn), QStringLiteral("022"));
    proxy.setTableFilter(0);
    CHECK_EQ(proxy.rowCount(), 3);

    // filters are combined
    proxy.setTableFilter(1);
    proxy.setPlacementFilter(PlacementStatus::FullyPlaced);
    CHECK_EQ(proxy.rowCount(), 0);
}

TEST(guest_proxy_updates_when_placement_changes) {
    const auto event = support::smallEvent();
    GuestTableModel model;
    model.setEvent(event.get());
    GuestFilterProxyModel proxy;
    proxy.setSourceModel(&model);
    proxy.setPlacementFilter(PlacementStatus::NotPlaced);
    CHECK_EQ(proxy.rowCount(), 2);

    event->assignSeat({1, 1}, 1);   // the guest drops out of the filter by itself
    CHECK_EQ(proxy.rowCount(), 1);
}

// --- ImportPreviewModel ----------------------------------------------------------

TEST(import_preview_excludes_house_accounts_by_default) {
    ImportPreviewModel model;
    model.setEntries({entry(22, "Albrecht", 2), entry(23, "Baumann", 3), entry(8000, "Restaurant", 0, "KTO")});

    CHECK_EQ(model.rowCount(), 3);
    CHECK_EQ(model.includedCount(), 2);
    CHECK_EQ(model.includedPersonCount(), 5);
    CHECK_EQ(model.errorCount(), 0);
    CHECK_EQ(model.index(2, ImportPreviewModel::IncludeColumn).data(Qt::CheckStateRole).toInt(), static_cast<int>(Qt::Unchecked));
    CHECK_EQ(cell(model, 0, ImportPreviewModel::RoomColumn), QStringLiteral("022"));

    const QList<Guest> guests = model.includedGuests();
    CHECK_EQ(guests.size(), 2);
    CHECK_EQ(guests.at(1).roomNumber(), 23);
    CHECK_EQ(guests.at(1).fullName(), QStringLiteral("Baumann, Test"));
    CHECK_EQ(guests.at(1).personCount(), 3);
}

TEST(import_preview_marks_and_fixes_errors) {
    InhouseEntry broken = entry(24, "024 Claussen, Clara DZK", 0);
    broken.complete = false;
    ImportPreviewModel model;
    model.setEntries({entry(22, "Albrecht", 2), broken});
    int summaryChanges = 0;
    QObject::connect(&model, &ImportPreviewModel::summaryChanged, [&summaryChanges] { ++summaryChanges; });

    CHECK_EQ(model.errorCount(), 1);
    CHECK(model.index(1, 0).data(Qt::BackgroundRole).isValid());      // red background
    CHECK(!model.index(0, 0).data(Qt::BackgroundRole).isValid());
    CHECK(!model.index(1, 0).data(Qt::ToolTipRole).toString().isEmpty());

    // correcting in the table fixes the error
    CHECK(model.setData(model.index(1, ImportPreviewModel::LastNameColumn), "Claussen"));
    CHECK_EQ(model.errorCount(), 1);                                    // person count is still 0
    CHECK(model.setData(model.index(1, ImportPreviewModel::PersonsColumn), 2));
    CHECK_EQ(model.errorCount(), 0);
    CHECK_EQ(summaryChanges, 2);
    CHECK_EQ(model.includedPersonCount(), 4);

    // non-editable columns stay unchanged
    CHECK(!model.setData(model.index(1, ImportPreviewModel::CategoryColumn), "XXX"));
    CHECK(!(model.flags(model.index(0, ImportPreviewModel::StatusColumn)) & Qt::ItemIsEditable));
    CHECK(model.flags(model.index(0, ImportPreviewModel::LastNameColumn)) & Qt::ItemIsEditable);
}

TEST(import_preview_errors_only_count_for_included_rows) {
    ImportPreviewModel model;
    model.setEntries({entry(22, "", 2), entry(23, "Baumann", 2)});
    CHECK_EQ(model.errorCount(), 1);   // last name missing

    CHECK(model.setData(model.index(0, ImportPreviewModel::IncludeColumn), Qt::Unchecked, Qt::CheckStateRole));
    CHECK_EQ(model.errorCount(), 0);   // unticked rows do not block the import
    CHECK_EQ(model.includedCount(), 1);
}

TEST(import_preview_detects_duplicate_rooms) {
    ImportPreviewModel model;
    model.setEntries({entry(22, "Albrecht", 2), entry(22, "Baumann", 2)});
    CHECK_EQ(model.errorCount(), 2);
    CHECK(model.setData(model.index(1, ImportPreviewModel::RoomColumn), 23));
    CHECK_EQ(model.errorCount(), 0);
}

TEST(import_preview_add_and_remove_rows) {
    ImportPreviewModel model;
    model.setEntries({entry(22, "Albrecht", 2)});

    const int row = model.addEmptyRow();
    CHECK_EQ(row, 1);
    CHECK_EQ(model.rowCount(), 2);
    CHECK_EQ(model.errorCount(), 1);   // the new row is still empty
    model.setData(model.index(row, ImportPreviewModel::RoomColumn), 30);
    model.setData(model.index(row, ImportPreviewModel::LastNameColumn), "Nachzügler");
    CHECK_EQ(model.errorCount(), 0);
    CHECK_EQ(model.includedGuests().last().roomNumber(), 30);

    model.removeRowAt(0);
    CHECK_EQ(model.rowCount(), 1);
    CHECK_EQ(model.includedGuests().first().lastName(), QStringLiteral("Nachzügler"));
    model.removeRowAt(5);                // an invalid index is ignored
    CHECK_EQ(model.rowCount(), 1);
}
