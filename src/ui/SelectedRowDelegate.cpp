#include "SelectedRowDelegate.h"

#include <QPainter>
#include <QTableView>

namespace {

/// Does the cell belong to the bar? Not in a disabled list, where the selection has no effect,
/// and not with a check box in it: its blue tick would be hard to see on blue.
bool isInBar(const QStyleOptionViewItem &option, const QModelIndex &index) {
    return option.state.testFlags(QStyle::State_Selected | QStyle::State_Enabled)
           && !index.data(Qt::CheckStateRole).isValid();
}

/// The same colour, but dark enough for light text.
QColor darkShade(const QColor &colour) {
    return QColor::fromHsv(colour.hsvHue(), 190, 165);
}

} // namespace

SelectedRowDelegate::SelectedRowDelegate(QAbstractItemView *view) : QStyledItemDelegate(view) {
    if (auto *table = qobject_cast<QTableView *>(view)) {
        table->setShowGrid(false);
    }
}

void SelectedRowDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const {
    QStyleOptionViewItem cell = option;
    initStyleOption(&cell, index);
    const QStyle *style = cell.widget->style();

    // The style paints with smooth edges. With a display scaling of e.g. 125 % the cells end in the
    // middle of a pixel, and fine lines would shine through between them. So the background comes first.
    painter->fillRect(cell.rect, cell.backgroundBrush);
    style->drawControl(QStyle::CE_ItemViewItem, &cell, painter, cell.widget);

    // The table would draw its grid on top of all cells and cut the bar into pieces. So the lines
    // are drawn here, along the right and the lower edge of all cells that are not in the bar.
    if (qobject_cast<const QTableView *>(cell.widget) && !isInBar(option, index)) {
        const int colour = style->styleHint(QStyle::SH_Table_GridLineColor, &option, cell.widget);
        const QRectF edges = QRectF(cell.rect).adjusted(0.5, 0.5, -0.5, -0.5); // through the middle of the pixels
        painter->save();
        painter->setPen(QColor::fromRgba(static_cast<QRgb>(colour)));
        painter->drawLine(edges.topRight(), edges.bottomRight());
        painter->drawLine(edges.bottomLeft(), edges.bottomRight());
        painter->restore();
    }
}

void SelectedRowDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const {
    QStyledItemDelegate::initStyleOption(option, index); // text, icon and colours from the model

    const bool hasOwnColour = option->backgroundBrush.style() != Qt::NoBrush;
    if (isInBar(*option, index)) {
        // A row with a colour of its own, e.g. an error in the import, can still be told apart.
        option->backgroundBrush = hasOwnColour ? darkShade(option->backgroundBrush.color())
                                               : option->palette.color(QPalette::Active, QPalette::Highlight);
        option->palette.setColor(QPalette::Text, option->palette.color(QPalette::Active, QPalette::HighlightedText));
    } else if (option->state & QStyle::State_Selected && option->features & QStyleOptionViewItem::HasCheckIndicator
               && !hasOwnColour) {
        option->backgroundBrush = option->palette.base(); // some styles have marked the whole row by now
    }
    // Everything is marked already, so the style must not add boxes of its own.
    option->state &= ~(QStyle::State_Selected | QStyle::State_MouseOver);
}
