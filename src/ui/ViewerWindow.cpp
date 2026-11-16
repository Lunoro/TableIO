#include "ViewerWindow.h"

#include "FloorPlanScene.h"
#include "model/Event.h"
#include "ui_viewer.h"

ViewerWindow::ViewerWindow(QWidget *parent)
    : QMainWindow(parent),
      m_ui(std::make_unique<Ui::ViewerWindow>()),
      m_floorPlan(new FloorPlanScene(FloorPlanScene::Mode::Public, this)) {
    m_ui->setupUi(this);
    m_ui->floorPlanView->setFloorPlanScene(m_floorPlan);

    addAction(m_ui->actionToggleFullScreen);
    connect(m_ui->actionToggleFullScreen, &QAction::triggered, this, [this] {
        isFullScreen() ? showNormal() : showFullScreen();
    });
}

ViewerWindow::~ViewerWindow() = default;

void ViewerWindow::setEvent(Event *event) {
    m_floorPlan->setEvent(event);
    updateTitle(event);
    if (event != nullptr) {
        // The event name is shown in large letters above the plan.
        connect(event, &Event::changed, this, [this, event] { updateTitle(event); });
    }
}

void ViewerWindow::updateTitle(const Event *event) {
    const QString name = event ? event->name() : QString();
    m_ui->titleLabel->setText(name.isEmpty() ? QStringLiteral("Tischplan") : name + QStringLiteral(" – Tischplan"));
}
