#include "GuestTableModel.h"

#include "BadgeIcon.h"

#include <QColor>
#include <QIcon>

#include <limits>

namespace {

/// Sort key for optional texts: empty values go to the end when sorting ascending.
QString optionalTextKey(const QString &text) {
    return text.isEmpty() ? QStringLiteral("￿") : text.toLower();
}

/// Groups guests by their symbols, e.g. all yellow stars together.
QString badgesKey(const Badges &badges) {
    QString key;
    for (auto it = badges.cbegin(); it != badges.cend(); ++it) {
        key += QStringLiteral("%1%2").arg(static_cast<int>(it.key()), 2, 10, QLatin1Char('0'))
                                     .arg(static_cast<int>(it.value()));
    }
    return optionalTextKey(key);
}

} // namespace

GuestTableModel::GuestTableModel(QObject *parent) : QAbstractTableModel(parent) {
}

void GuestTableModel::setEvent(Event *event) {
    beginResetModel();
    if (m_event) {
        m_event->disconnect(this);
    }
    m_event = event;
    if (m_event) {
        connect(m_event, &Event::guestsChanged, this, &GuestTableModel::resetAll);
        connect(m_event, &Event::seatChanged, this, &GuestTableModel::refreshPlacementColumns);
        // Renumbered tables or seats change the "Plätze" column.
        connect(m_event, &Event::floorPlanChanged, this, &GuestTableModel::refreshPlacementColumns);
    }
    endResetModel();
}

Guest::Id GuestTableModel::guestIdAt(int row) const {
    if (!m_event || row < 0 || row >= m_event->guests().size()) {
        return Guest::InvalidId;
    }
    return m_event->guests().at(row).id();
}

int GuestTableModel::rowOfGuest(Guest::Id id) const {
    if (!m_event) {
        return -1;
    }
    for (int row = 0; row < m_event->guests().size(); ++row) {
        if (m_event->guests().at(row).id() == id) {
            return row;
        }
    }
    return -1;
}

int GuestTableModel::rowCount(const QModelIndex &parent) const {
    return (parent.isValid() || !m_event) ? 0 : static_cast<int>(m_event->guests().size());
}

int GuestTableModel::columnCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant GuestTableModel::data(const QModelIndex &index, int role) const {
    if (!m_event || !index.isValid() || index.row() >= m_event->guests().size()) {
        return {};
    }
    const Guest &guest = m_event->guests().at(index.row());
    const QList<SeatId> seats = m_event->seatsOfGuest(guest.id());
    const int placed = static_cast<int>(seats.size());

    if (role == GuestIdRole) {
        return guest.id();
    }

    // The symbols are a picture, so they need other roles than the text columns.
    if (index.column() == BadgesColumn) {
        if (role == Qt::DecorationRole && !guest.badges().isEmpty()) {
            const QPixmap symbols = BadgeIcon::row(guest.badges());
            QIcon icon(symbols);
            icon.addPixmap(symbols, QIcon::Selected); // else macOS tints them in the selected row
            return icon;
        }
        if (role == Qt::ToolTipRole || role == Qt::AccessibleTextRole) {
            return Badge::text(guest.badges());
        }
    }

    if (role == Qt::DisplayRole || role == Qt::ToolTipRole) {
        switch (index.column()) {
        case RoomColumn:
            return guest.roomLabel();
        case NameColumn:
            return guest.fullName();
        case DisplayNameColumn:
            return guest.displayName();
        case GroupColumn:
            return guest.group();
        case StateColumn:
            return guest.state(); // set by hand in the guest dialog, often still empty
        case PersonsColumn:
            return guest.personCount();
        case SeatsColumn: {
            QStringList texts;
            for (const SeatId seat : seats) {
                texts.append(seat.toString());
            }
            return texts.isEmpty() ? QStringLiteral("–") : texts.join(QStringLiteral(", "));
        }
        case StatusColumn:
            if (placed == 0) {
                return QStringLiteral("offen");
            }
            return placed >= guest.personCount() ? QStringLiteral("platziert")
                                                 : QStringLiteral("%1 von %2").arg(placed).arg(guest.personCount());
        default:
            return {};
        }
    }

    if (role == SortRole) {
        switch (index.column()) {
        case RoomColumn:
            // Guests without a room go to the end
            return guest.roomNumber() > 0 ? guest.roomNumber() : std::numeric_limits<int>::max();
        case NameColumn:
            return guest.fullName().toLower();
        case BadgesColumn:
            // Guests without a symbol go to the end; with the same symbols the rooms stay in order
            return badgesKey(guest.badges()) + QStringLiteral("|%1").arg(guest.roomNumber(), 5, 10, QLatin1Char('0'));
        case DisplayNameColumn:
            return optionalTextKey(guest.displayName());
        case GroupColumn:
            // Within a group the rooms stay in order
            return optionalTextKey(guest.group()) + QStringLiteral("|%1").arg(guest.roomNumber(), 5, 10, QLatin1Char('0'));
        case StateColumn:
            // Guests without a state go to the end; within a state the rooms stay in order
            return optionalTextKey(guest.state()) + QStringLiteral("|%1").arg(guest.roomNumber(), 5, 10, QLatin1Char('0'));
        case PersonsColumn:
            return guest.personCount();
        case SeatsColumn:
            return seats.isEmpty() ? std::numeric_limits<int>::max() : seats.first().table * 100 + seats.first().seat;
        case StatusColumn:
            return static_cast<int>(m_event->placementStatus(guest.id()));
        default:
            return {};
        }
    }

    if (role == Qt::ForegroundRole && index.column() == StatusColumn) {
        switch (m_event->placementStatus(guest.id())) {
        case PlacementStatus::NotPlaced:
            return QColor(0x80, 0x80, 0x80);
        case PlacementStatus::PartiallyPlaced:
            return QColor(0xc5, 0x5a, 0x11);
        case PlacementStatus::FullyPlaced:
            return QColor(0x38, 0x7d, 0x22);
        }
    }

    if (role == Qt::TextAlignmentRole && index.column() == PersonsColumn) {
        return static_cast<int>(Qt::AlignCenter);
    }
    return {};
}

QVariant GuestTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }
    switch (section) {
    case RoomColumn:
        return QStringLiteral("Zimmer");
    case NameColumn:
        return QStringLiteral("Name");
    case BadgesColumn:
        return QStringLiteral("Symbole");
    case DisplayNameColumn:
        return QStringLiteral("Anzeigename");
    case GroupColumn:
        return QStringLiteral("Gruppe");
    case StateColumn:
        return QStringLiteral("Bundesland");
    case PersonsColumn:
        return QStringLiteral("Pers.");
    case SeatsColumn:
        return QStringLiteral("Plätze");
    case StatusColumn:
        return QStringLiteral("Status");
    default:
        return {};
    }
}

void GuestTableModel::resetAll() {
    beginResetModel();
    endResetModel();
}

void GuestTableModel::refreshPlacementColumns() {
    if (rowCount() > 0) {
        emit dataChanged(index(0, SeatsColumn), index(rowCount() - 1, StatusColumn));
    }
}
