#pragma once

#include "model/Guest.h"

#include <QSortFilterProxyModel>

#include <optional>

/**
 * Search, filters and sorting of the guest list.
 *
 * Sits between GuestTableModel and the table view. All filters are combined
 * (AND); a filter that is not set lets everything through.
 */
class GuestFilterProxyModel : public QSortFilterProxyModel {
    Q_OBJECT

public:
    explicit GuestFilterProxyModel(QObject *parent = nullptr);

    /// Full-text search over name, room, display name and group.
    void setSearchText(const QString &text);
    /// Only guests with this placement status; std::nullopt = all.
    void setPlacementFilter(std::optional<PlacementStatus> status);
    /// Only guests from this state; empty = all.
    void setStateFilter(const QString &state);
    /// Only guests with at least one seat at this table; 0 = all.
    void setTableFilter(int tableNumber);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QString m_searchText;
    std::optional<PlacementStatus> m_placement;
    QString m_state;
    int m_tableNumber = 0;
};
