#include "GuestFilterProxyModel.h"

#include "GuestTableModel.h"
#include "model/Event.h"

#include <algorithm>

GuestFilterProxyModel::GuestFilterProxyModel(QObject *parent) : QSortFilterProxyModel(parent) {
    setSortRole(GuestTableModel::SortRole);
}

// Every filter change is wrapped in beginFilterChange()/endFilterChange(),
// so the proxy knows it has to check the rows again.

void GuestFilterProxyModel::setSearchText(const QString &text) {
    beginFilterChange();
    m_searchText = text;
    endFilterChange();
}

void GuestFilterProxyModel::setPlacementFilter(std::optional<PlacementStatus> status) {
    beginFilterChange();
    m_placement = status;
    endFilterChange();
}

void GuestFilterProxyModel::setStateFilter(const QString &state) {
    beginFilterChange();
    m_state = state;
    endFilterChange();
}

void GuestFilterProxyModel::setTableFilter(int tableNumber) {
    beginFilterChange();
    m_tableNumber = tableNumber;
    endFilterChange();
}

bool GuestFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &) const {
    const auto *guestModel = qobject_cast<const GuestTableModel *>(sourceModel());
    const Event *event = guestModel ? guestModel->event() : nullptr;
    const Guest *guest = event ? event->guest(guestModel->guestIdAt(sourceRow)) : nullptr;
    if (guest == nullptr) {
        return false;
    }

    if (!guest->matches(m_searchText)) {
        return false;
    }
    if (m_placement && event->placementStatus(guest->id()) != *m_placement) {
        return false;
    }
    if (!m_state.isEmpty() && guest->state() != m_state) {
        return false;
    }
    if (m_tableNumber > 0) {
        const QList<SeatId> seats = event->seatsOfGuest(guest->id());
        const bool sitsAtTable = std::any_of(seats.begin(), seats.end(), [this](SeatId seat) {
            return seat.table == m_tableNumber;
        });
        if (!sitsAtTable) {
            return false;
        }
    }
    return true;
}
