#pragma once

#include <QMainWindow>

#include <memory>

class Event;
class FloorPlanScene;

namespace Ui {
class ViewerWindow;
}

/**
 * The TV view for the screen in the guest area.
 *
 * Shows the same floor plan as the staff window, but in
 * FloorPlanScene::Mode::Public: only free / not available, without names and
 * notes. The plan fills the window (see FloorPlanView); F11 toggles full screen.
 */
class ViewerWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit ViewerWindow(QWidget *parent = nullptr);
    ~ViewerWindow() override;

    void setEvent(Event *event);
    [[nodiscard]] FloorPlanScene *floorPlanScene() const { return m_floorPlan; }

private:
    void updateTitle(const Event *event);

    std::unique_ptr<Ui::ViewerWindow> m_ui;
    FloorPlanScene *m_floorPlan;
};
