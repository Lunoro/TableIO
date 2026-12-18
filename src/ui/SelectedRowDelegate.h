#pragma once

#include <QStyledItemDelegate>

class QAbstractItemView;

/**
 * Paints the selected row of a table or list as one continuous bar with light text.
 *
 * Qt's Windows 11 style would put a rounded box around every single cell of the
 * row, and around the cell below the mouse. If the rows have alternating
 * colours, these boxes are dark while the text on them stays black.
 */
class SelectedRowDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    /// Switches off the grid lines if @p view is a table; paint() draws them instead.
    explicit SelectedRowDelegate(QAbstractItemView *view);

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;
};
