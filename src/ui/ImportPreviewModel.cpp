#include "ImportPreviewModel.h"

#include <QColor>

#include <algorithm>

ImportPreviewModel::ImportPreviewModel(QObject *parent) : QAbstractTableModel(parent) {
}

void ImportPreviewModel::setEntries(const QList<InhouseEntry> &entries) {
    beginResetModel();
    m_rows.clear();
    for (const InhouseEntry &entry : entries) {
        m_rows.append(Row{entry, entry.personCount(), !entry.isHouseAccount()});
    }
    endResetModel();
    emit summaryChanged();
}

int ImportPreviewModel::addEmptyRow() {
    const int row = static_cast<int>(m_rows.size());
    beginInsertRows({}, row, row);
    m_rows.append(Row{InhouseEntry{}, 2, true});
    endInsertRows();
    emit summaryChanged();
    return row;
}

void ImportPreviewModel::removeRowAt(int row) {
    if (row < 0 || row >= m_rows.size()) {
        return;
    }
    beginRemoveRows({}, row, row);
    m_rows.removeAt(row);
    endRemoveRows();
    emit summaryChanged();
}

QList<Guest> ImportPreviewModel::includedGuests() const {
    QList<Guest> guests;
    for (const Row &row : m_rows) {
        if (row.include) {
            guests.append(Guest(row.entry.roomNumber, row.entry.lastName, row.entry.firstName, row.persons));
        }
    }
    return guests;
}

int ImportPreviewModel::includedCount() const {
    return static_cast<int>(std::count_if(m_rows.begin(), m_rows.end(), [](const Row &row) { return row.include; }));
}

int ImportPreviewModel::includedPersonCount() const {
    int persons = 0;
    for (const Row &row : m_rows) {
        if (row.include) {
            persons += row.persons;
        }
    }
    return persons;
}

int ImportPreviewModel::errorCount() const {
    return static_cast<int>(std::count_if(m_rows.begin(), m_rows.end(), [this](const Row &row) {
        return row.include && !problemOf(row).isEmpty();
    }));
}

int ImportPreviewModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int ImportPreviewModel::columnCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant ImportPreviewModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_rows.size()) {
        return {};
    }
    const Row &row = m_rows.at(index.row());
    const InhouseEntry &entry = row.entry;

    if (role == Qt::CheckStateRole && index.column() == IncludeColumn) {
        return row.include ? Qt::Checked : Qt::Unchecked;
    }
    if (role == Qt::DisplayRole || role == Qt::EditRole) {
        switch (index.column()) {
        case RoomColumn:
            if (role == Qt::EditRole) {
                return entry.roomNumber;
            }
            return entry.roomNumber > 0
                       ? QStringLiteral("%1").arg(entry.roomNumber, 3, 10, QLatin1Char('0'))
                             + (entry.marker.isEmpty() ? QString() : QLatin1Char(' ') + entry.marker)
                       : QString();
        case LastNameColumn:
            return entry.lastName;
        case FirstNameColumn:
            return entry.firstName;
        case PersonsColumn:
            return row.persons;
        case CategoryColumn:
            return entry.category;
        case StayColumn:
            return entry.arrival.isValid()
                       ? QStringLiteral("%1 – %2").arg(entry.arrival.toString(QStringLiteral("dd.MM.")),
                                                      entry.departure.toString(QStringLiteral("dd.MM.yyyy")))
                       : QString();
        case StatusColumn:
            return entry.vip.isEmpty() ? entry.status : QStringLiteral("%1 (%2)").arg(entry.status, entry.vip);
        default:
            return {};
        }
    }
    if (role == Qt::ToolTipRole) {
        const QString problem = problemOf(row);
        if (!problem.isEmpty()) {
            return problem;
        }
        if (entry.isHouseAccount()) {
            return QStringLiteral("Hauskonto – wird standardmäßig nicht übernommen.");
        }
        if (index.column() == RoomColumn && !entry.marker.isEmpty()) {
            return QStringLiteral("Kennzeichen „%1“ aus der Protel-Liste").arg(entry.marker);
        }
    }
    if (role == Qt::BackgroundRole && row.include && !problemOf(row).isEmpty()) {
        return QColor(0xf8, 0xd7, 0xda);
    }
    if (role == Qt::ForegroundRole && !row.include) {
        return QColor(0x9a, 0x9a, 0x9a);
    }
    return {};
}

bool ImportPreviewModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || index.row() >= m_rows.size()) {
        return false;
    }
    Row &row = m_rows[index.row()];

    if (role == Qt::CheckStateRole && index.column() == IncludeColumn) {
        row.include = value.toInt() == Qt::Checked;
    } else if (role == Qt::EditRole) {
        switch (index.column()) {
        case RoomColumn:
            row.entry.roomNumber = qMax(0, value.toInt());
            break;
        case LastNameColumn:
            row.entry.lastName = value.toString().trimmed();
            break;
        case FirstNameColumn:
            row.entry.firstName = value.toString().trimmed();
            break;
        case PersonsColumn:
            row.persons = qMax(0, value.toInt());
            break;
        default:
            return false;
        }
        row.entry.complete = true; // whoever corrects a row by hand has checked it
    } else {
        return false;
    }

    // Repaint the whole row: error and text colour depend on all columns.
    emit dataChanged(this->index(index.row(), 0), this->index(index.row(), ColumnCount - 1));
    emit summaryChanged();
    return true;
}

QVariant ImportPreviewModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    switch (section) {
    case IncludeColumn:
        return QStringLiteral("Übern.");
    case RoomColumn:
        return QStringLiteral("Zimmer");
    case LastNameColumn:
        return QStringLiteral("Nachname");
    case FirstNameColumn:
        return QStringLiteral("Vorname");
    case PersonsColumn:
        return QStringLiteral("Personen");
    case CategoryColumn:
        return QStringLiteral("Kat.");
    case StayColumn:
        return QStringLiteral("Aufenthalt");
    case StatusColumn:
        return QStringLiteral("Status");
    default:
        return {};
    }
}

Qt::ItemFlags ImportPreviewModel::flags(const QModelIndex &index) const {
    Qt::ItemFlags result = QAbstractTableModel::flags(index);
    switch (index.column()) {
    case IncludeColumn:
        result |= Qt::ItemIsUserCheckable;
        break;
    case RoomColumn:
    case LastNameColumn:
    case FirstNameColumn:
    case PersonsColumn:
        result |= Qt::ItemIsEditable;
        break;
    default:
        break;
    }
    return result;
}

QString ImportPreviewModel::problemOf(const Row &row) const {
    if (!row.entry.complete) {
        return QStringLiteral("Die Zeile wurde nicht vollständig erkannt – bitte Name und Personenzahl prüfen.");
    }
    if (row.entry.lastName.isEmpty()) {
        return QStringLiteral("Der Nachname fehlt.");
    }
    if (row.persons < 1) {
        return QStringLiteral("Die Personenzahl muss mindestens 1 sein.");
    }
    // The same room number in two ticked rows would make the import ambiguous.
    if (row.entry.roomNumber > 0) {
        const auto sameRoom = std::count_if(m_rows.begin(), m_rows.end(), [&row](const Row &other) {
            return other.include && other.entry.roomNumber == row.entry.roomNumber;
        });
        if (sameRoom > 1) {
            return QStringLiteral("Zimmer %1 kommt mehrfach vor.").arg(row.entry.roomNumber);
        }
    }
    return {};
}
