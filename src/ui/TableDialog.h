#pragma once

#include "model/FloorPlan.h"

#include <QDialog>

#include <memory>

namespace Ui {
class TableDialog;
}

/// Dialog "Tisch hinzufügen": asks for table number, shape and number of chairs.
class TableDialog : public QDialog {
    Q_OBJECT

public:
    /// @p plan provides the next free table number and is used to reject duplicates.
    explicit TableDialog(const FloorPlan &plan, QWidget *parent = nullptr);
    ~TableDialog() override;

    [[nodiscard]] int tableNumber() const;
    [[nodiscard]] TableShape shape() const;
    [[nodiscard]] int seatCount() const;

    /// The new table with chairs arranged around it, centred on @p centre.
    [[nodiscard]] Table createTable(QPointF centre) const;

    /// Only closes the dialog if the table number is still free.
    void accept() override;

private:
    std::unique_ptr<Ui::TableDialog> m_ui;
    const FloorPlan &m_plan;
};
