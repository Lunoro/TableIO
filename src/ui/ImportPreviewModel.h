#pragma once

#include "io/InhouseListParser.h"
#include "model/Guest.h"

#include <QAbstractTableModel>

/**
 * Editable preview of the Protel list that was read in.
 *
 * Every row has an "import" check box. Room, name and person count can be
 * corrected right in the table; incomplete rows are shown in red and block
 * the import until they are fixed or unticked. House accounts (e.g.
 * "Restaurant") are unticked from the start.
 */
class ImportPreviewModel : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column {
        IncludeColumn, RoomColumn, LastNameColumn, FirstNameColumn, PersonsColumn,
        CategoryColumn, StayColumn, StatusColumn, ColumnCount
    };

    explicit ImportPreviewModel(QObject *parent = nullptr);

    void setEntries(const QList<InhouseEntry> &entries);
    /// Appends an empty row to fill in and returns its index.
    int addEmptyRow();
    void removeRowAt(int row);

    /// The ticked rows as guests.
    [[nodiscard]] QList<Guest> includedGuests() const;
    [[nodiscard]] int includedCount() const;
    [[nodiscard]] int includedPersonCount() const;
    /// Ticked rows that still contain errors.
    [[nodiscard]] int errorCount() const;

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

signals:
    /// The number of rows, ticks or errors changed.
    void summaryChanged();

private:
    struct Row {
        InhouseEntry entry;
        int persons = 0;
        bool include = true;
    };

    /// Empty text = the row is fine, otherwise a description of the problem.
    [[nodiscard]] QString problemOf(const Row &row) const;

    QList<Row> m_rows;
};
