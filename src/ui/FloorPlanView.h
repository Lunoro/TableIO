#pragma once

#include <QGraphicsView>

class FloorPlanScene;
class QMimeData;

/**
 * Shows a FloorPlanScene completely and fits it to the available space -
 * on a small laptop as well as on a large TV.
 *
 * In the editor it also accepts elements dragged from the FloorPlanPalette.
 * Used in mainwindow.ui and viewer.ui as a promoted widget.
 */
class FloorPlanView : public QGraphicsView {
    Q_OBJECT

public:
    explicit FloorPlanView(QWidget *parent = nullptr);

    /// Sets the scene to show. The view does not take ownership.
    void setFloorPlanScene(FloorPlanScene *scene);

    /// Centre of the visible part of the plan, in plan coordinates.
    [[nodiscard]] QPointF visibleCentre() const;

signals:
    /// A palette entry (index into ElementTemplate::all()) was dropped at @p scenePos.
    void elementDropped(int templateIndex, QPointF scenePos);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void fitFloorPlan();
    /// Only palette entries, and only while the editor is on.
    [[nodiscard]] bool acceptsDrop(const QMimeData *payload) const;
};
