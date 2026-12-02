#include "FloorPlanView.h"

#include "FloorPlanScene.h"
#include "model/ElementTemplate.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>

FloorPlanView::FloorPlanView(QWidget *parent) : QGraphicsView(parent) {
    setFrameShape(QFrame::NoFrame);
    setBackgroundBrush(Qt::white);
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    // The plan is always fitted; scroll bars would only flicker.
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAcceptDrops(true);
}

void FloorPlanView::setFloorPlanScene(FloorPlanScene *scene) {
    setScene(scene);
    connect(scene, &QGraphicsScene::sceneRectChanged, this, &FloorPlanView::fitFloorPlan);
    fitFloorPlan();
}

QPointF FloorPlanView::visibleCentre() const {
    return mapToScene(viewport()->rect().center());
}

void FloorPlanView::resizeEvent(QResizeEvent *event) {
    QGraphicsView::resizeEvent(event);
    fitFloorPlan();
}

void FloorPlanView::showEvent(QShowEvent *event) {
    QGraphicsView::showEvent(event);
    fitFloorPlan();
}

void FloorPlanView::fitFloorPlan() {
    if (scene() != nullptr && !scene()->sceneRect().isEmpty()) {
        fitInView(scene()->sceneRect(), Qt::KeepAspectRatio);
    }
}

bool FloorPlanView::acceptsDrop(const QMimeData *payload) const {
    const auto *planScene = qobject_cast<const FloorPlanScene *>(scene());
    return payload != nullptr && planScene != nullptr && planScene->isEditMode()
           && payload->hasFormat(QString::fromLatin1(ElementTemplate::MimeType));
}

// The default QGraphicsView drag handling would pass the drag on to the scene
// items. Palette drops are handled here instead, everything else as usual.

void FloorPlanView::dragEnterEvent(QDragEnterEvent *event) {
    if (acceptsDrop(event->mimeData())) {
        event->acceptProposedAction();
    } else {
        QGraphicsView::dragEnterEvent(event);
    }
}

void FloorPlanView::dragMoveEvent(QDragMoveEvent *event) {
    if (acceptsDrop(event->mimeData())) {
        event->acceptProposedAction();
    } else {
        QGraphicsView::dragMoveEvent(event);
    }
}

void FloorPlanView::dropEvent(QDropEvent *event) {
    if (!acceptsDrop(event->mimeData())) {
        QGraphicsView::dropEvent(event);
        return;
    }
    bool ok = false;
    const int index = event->mimeData()->data(QString::fromLatin1(ElementTemplate::MimeType)).toInt(&ok);
    if (ok && index >= 0 && index < ElementTemplate::all().size()) {
        event->acceptProposedAction();
        emit elementDropped(index, mapToScene(event->position().toPoint()));
    }
}
