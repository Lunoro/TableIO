#pragma once

#include "model/FloorPlan.h"
#include "model/SeatId.h"

#include <QGraphicsItem>

class FloorPlanScene;

/**
 * A background element: room, buffet, dance floor, label …
 *
 * In the editor it can be selected, dragged and resized with the handle in
 * its lower right corner.
 */
class AreaItem : public QGraphicsItem {
public:
    enum { Type = UserType + 3 };

    /// @p index is the area's position in FloorPlan::areas().
    AreaItem(const Area &area, int index);

    int type() const override { return Type; }
    [[nodiscard]] int index() const { return m_index; }
    /// Current size - differs from the model while the user is resizing.
    [[nodiscard]] QSizeF size() const { return m_size; }

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;

private:
    [[nodiscard]] FloorPlanScene *planScene() const;
    [[nodiscard]] QRectF resizeHandle() const;

    Area m_area;
    int m_index;
    QSizeF m_size;
    bool m_resizing = false;
};

/// Colour key for the seat states, drawn in the top right corner of the plan.
class LegendItem : public QGraphicsItem {
public:
    /// @p showPlaceholder is false in the TV view, where placeholders count as "not available".
    explicit LegendItem(bool showPlaceholder);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private:
    bool m_showPlaceholder;
};

/**
 * A table. Its position is the top-left corner of the table in plan coordinates;
 * the seats are child items, so they move along when the table is dragged.
 */
class TableItem : public QGraphicsItem {
public:
    enum { Type = UserType + 1 };

    explicit TableItem(const Table &table);

    int type() const override { return Type; }
    [[nodiscard]] int number() const { return m_number; }
    [[nodiscard]] bool isFull() const { return m_full; }
    void setFull(bool full);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;

private:
    [[nodiscard]] FloorPlanScene *planScene() const;

    int m_number;
    TableShape m_shape;
    QSizeF m_size;
    bool m_full = false;
};

/// A chair. Shows its seat number and is coloured by its state.
class SeatItem : public QGraphicsItem {
public:
    enum { Type = UserType + 2 };

    SeatItem(SeatId id, bool round, QGraphicsItem *parent);

    int type() const override { return Type; }
    [[nodiscard]] SeatId id() const { return m_id; }

    /// "free", "taken" or "placeholder"
    [[nodiscard]] const QString &state() const { return m_state; }
    void setState(const QString &state);
    /// "", "highlighted" (seats of the selected guest) or "selected"
    [[nodiscard]] const QString &marker() const { return m_marker; }
    void setMarker(const QString &marker);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;

private:
    [[nodiscard]] FloorPlanScene *planScene() const;

    SeatId m_id;
    bool m_round;
    QString m_state = QStringLiteral("free");
    QString m_marker;
};
