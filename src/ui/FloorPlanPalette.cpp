#include "FloorPlanPalette.h"

#include "FloorPlanItems.h"
#include "model/ElementTemplate.h"

#include <QGraphicsScene>
#include <QMimeData>
#include <QPainter>

FloorPlanPalette::FloorPlanPalette(QWidget *parent) : QListWidget(parent) {
    setIconSize(QSize(56, 40));
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::DragOnly);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setSpacing(2);

    const QList<ElementTemplate> &templates = ElementTemplate::all();
    for (int index = 0; index < templates.size(); ++index) {
        auto *item = new QListWidgetItem(QIcon(renderIcon(templates.at(index), iconSize())), templates.at(index).name);
        item->setData(Qt::UserRole, index);
        item->setToolTip(QStringLiteral("In den Tischplan ziehen oder doppelklicken"));
        addItem(item);
    }

    connect(this, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        emit templateActivated(item->data(Qt::UserRole).toInt());
    });
}

QPixmap FloorPlanPalette::renderIcon(const ElementTemplate &element, QSize size) {
    // Build the element in a throw-away scene and render it - so the icon looks
    // exactly like the element will look in the plan.
    QGraphicsScene scene;
    if (element.kind == ElementTemplate::Kind::Table) {
        const Table table = element.createTable(element.seatCount, QPointF(0, 0));
        auto *tableItem = new TableItem(table);
        scene.addItem(tableItem);
        for (const Seat &seat : table.seats()) {
            auto *seatItem = new SeatItem(SeatId{table.number(), seat.number}, table.shape() == TableShape::Round, tableItem);
            seatItem->setPos(seat.position - table.bounds().topLeft());
        }
    } else {
        Area area = element.createArea(QPointF(0, 0));
        area.text.clear(); // text would be unreadable at icon size
        scene.addItem(new AreaItem(area, 0));
    }

    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    scene.render(&painter, QRectF(QPointF(0, 0), size), scene.itemsBoundingRect().adjusted(-2, -2, 2, 2));
    return pixmap;
}

QStringList FloorPlanPalette::mimeTypes() const {
    return {QString::fromLatin1(ElementTemplate::MimeType)};
}

QMimeData *FloorPlanPalette::mimeData(const QList<QListWidgetItem *> &items) const {
    if (items.isEmpty()) {
        return nullptr;
    }
    auto *payload = new QMimeData;
    payload->setData(QString::fromLatin1(ElementTemplate::MimeType),
                     QByteArray::number(items.first()->data(Qt::UserRole).toInt()));
    return payload;
}
