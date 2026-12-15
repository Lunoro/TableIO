#pragma once

#include "model/Event.h"
#include "model/Guest.h"
#include "model/SeatId.h"

#include <QAbstractTableModel>
#include <QPointer>

/**
 * Provides the guest list of an event as a table (model/view).
 *
 * The model stores no data itself: it reads from Event on every request and
 * reacts to its signals. Search, filters and sorting are done by
 * GuestFilterProxyModel; every column is sortable via SortRole.
 */
class GuestTableModel : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column {
        RoomColumn, NameColumn, BadgesColumn, DisplayNameColumn, GroupColumn, StateColumn, PersonsColumn,
        SeatsColumn, StatusColumn,
        ColumnCount
    };
    enum Role {
        GuestIdRole = Qt::UserRole, ///< Guest::Id of the row
        SortRole                    ///< value the column is sorted by (numbers as numbers)
    };

    explicit GuestTableModel(QObject *parent = nullptr);

    void setEvent(Event *event);
    [[nodiscard]] Event *event() const { return m_event; }

    [[nodiscard]] Guest::Id guestIdAt(int row) const;
    [[nodiscard]] int rowOfGuest(Guest::Id id) const;

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    void resetAll();
    void refreshPlacementColumns();

    QPointer<Event> m_event;
};
