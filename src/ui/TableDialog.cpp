#include "TableDialog.h"

#include "ui_tabledialog.h"

TableDialog::TableDialog(const FloorPlan &plan, QWidget *parent)
    : QDialog(parent), m_ui(std::make_unique<Ui::TableDialog>()), m_plan(plan) {
    m_ui->setupUi(this);
    m_ui->tableNumberSpinBox->setValue(plan.nextTableNumber());
    m_ui->tableNumberSpinBox->selectAll();
    m_ui->validationLabel->clear();
}

TableDialog::~TableDialog() = default;

int TableDialog::tableNumber() const {
    return m_ui->tableNumberSpinBox->value();
}

TableShape TableDialog::shape() const {
    return m_ui->shapeComboBox->currentIndex() == 1 ? TableShape::Round : TableShape::Rectangle;
}

int TableDialog::seatCount() const {
    return m_ui->seatCountSpinBox->value();
}

Table TableDialog::createTable(QPointF centre) const {
    const QSizeF size = Table::suggestedSize(shape(), seatCount());
    const QRectF bounds(centre.x() - size.width() / 2, centre.y() - size.height() / 2, size.width(), size.height());
    return Table::withSeats(tableNumber(), shape(), bounds, seatCount());
}

void TableDialog::accept() {
    if (m_plan.table(tableNumber()) != nullptr) {
        m_ui->validationLabel->setText(QStringLiteral("Tisch %1 gibt es bereits.").arg(tableNumber()));
        return;
    }
    QDialog::accept();
}
