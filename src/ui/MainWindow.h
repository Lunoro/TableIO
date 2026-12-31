#pragma once

#include "model/FloorPlan.h"
#include "model/Guest.h"
#include "model/SeatId.h"

#include <QDate>
#include <QMainWindow>
#include <QTimer>
#include <QUrl>

#include <memory>

class Event;
class FloorPlanScene;
class GuestFilterProxyModel;
class GuestTableModel;
class QLabel;
class QPushButton;
class QVersionNumber;
class SeatDialog;
class UpdateChecker;
class ViewerWindow;

namespace Ui {
class MainWindow;
}

/**
 * The staff view - the application's main window.
 *
 * The window owns the current event and connects the three areas: guest
 * list on the left, floor plan in the middle, details on the right. Business
 * rules do not live here but in Event; the window calls its methods and
 * redraws after its signals.
 *
 * Assigning seats works both ways:
 *  - click a seat -> details -> "Gast zuweisen …" (or double-click the seat)
 *  - select a guest -> "Plätze zuweisen …" -> click one free chair per person
 *
 * "Tischplan bearbeiten" switches the floor plan into the editor and shows the
 * palette dock: tables and background areas are dragged in from the palette;
 * everything in the plan can be moved, removed and renumbered or relabelled.
 * The result is part of the event and is saved with it.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    [[nodiscard]] Event *event() const { return m_event.get(); }
    [[nodiscard]] const QString &filePath() const { return m_filePath; }
    [[nodiscard]] FloorPlanScene *floorPlanScene() const { return m_floorPlan; }
    [[nodiscard]] ViewerWindow *viewerWindow() const { return m_viewer.get(); }
    [[nodiscard]] UpdateChecker *updateChecker() const { return m_updateChecker; }

    /// Replaces the current event with a new, empty one.
    void newEvent(const QString &name, QDate date, const FloorPlan &floorPlan);
    /// Loads an event; shows a message on failure and returns false.
    bool openFile(const QString &filePath);
    bool saveToFile(const QString &filePath);
    /// Puts a template onto the current event; seats missing in it are released.
    void applyFloorPlan(const FloorPlan &floorPlan);
    /// Adds a palette element (index into ElementTemplate::all()) at @p scenePos and selects it.
    /// New tables get the next free number.
    void addElement(int templateIndex, QPointF scenePos);

    /// Selects a guest or seat as if the user had clicked it.
    void selectGuest(Guest::Id guestId);
    void selectSeat(SeatId seat);
    [[nodiscard]] Guest::Id selectedGuest() const { return m_selectedGuestId; }
    [[nodiscard]] SeatId selectedSeat() const { return m_selectedSeat; }

    /// Guest for whom chairs are currently picked in the plan ("Plätze zuweisen …").
    [[nodiscard]] Guest::Id assigningGuest() const { return m_pendingGuestId; }

    /// Looks for a newer TableIO in the background, now and again every few hours.
    /// The result appears at the bottom right, never as a dialog.
    void checkForUpdates();

signals:
    /// The event now lives at this path (empty = never saved).
    void filePathChanged(const QString &filePath);

protected:
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    // Setup
    void setupGuestList();
    void setupConnections();
    void setEvent(std::unique_ptr<Event> event, const QString &filePath);
    void setFilePath(const QString &filePath);

    // File
    bool maybeSave();
    void onNewEvent();
    void onOpenEvent();
    void onSaveEvent();
    void onSaveEventAs();
    void autosave();
    void onExportServiceList();

    // Guests
    void onAddGuest();
    void onEditGuest();
    void onRemoveGuest();
    void pinBadges(const Badges &badges);
    void showGuestContextMenu(const QPoint &position);
    void onImportGuests();
    void onCurrentGuestChanged(const QModelIndex &current);
    void applyFilters();
    void refreshTableFilter();

    // Seats
    void onSeatClicked(SeatId seat);
    void onSeatDoubleClicked(SeatId seat);
    void openSeatDialog(SeatId seat, Guest::Id preselectedGuest = Guest::InvalidId);
    void applySeatDialog(const SeatDialog &dialog, SeatId seat);
    void onMarkPlaceholder();
    void startPendingAssignment();
    void cancelPendingAssignment();
    void assignPendingSeat(SeatId seat);

    // Floor plan editor
    void setEditMode(bool enabled);
    void updateEditorActions();
    void showEditorContextMenu(const QPoint &screenPos);
    void onAddTable();
    void onRenumberTable(int number);
    void onRotateTable();
    void onRemoveTable();
    void onAddSeat();
    void onRenumberSeat(SeatId seat);
    void onRemoveSeat();
    void onEditAreaText(int index);
    void onRemoveArea();
    void onClearFloorPlan();
    void removeEditorSelection();
    void onLoadFloorPlanTemplate();
    void onSaveFloorPlanTemplate();

    // Updates
    void setupUpdates();
    void onUpdateAvailable(const QVersionNumber &version, const QUrl &download);
    void onNoUpdate(const QString &text, const QString &toolTip = {});
    void onDownloadUpdate();

    // Display
    void refreshDetail();
    void refreshProgress();
    void refreshTitle();

    std::unique_ptr<Ui::MainWindow> m_ui;
    std::unique_ptr<Event> m_event;
    std::unique_ptr<ViewerWindow> m_viewer;
    QString m_filePath;

    FloorPlanScene *m_floorPlan = nullptr;
    GuestTableModel *m_guestModel = nullptr;
    GuestFilterProxyModel *m_guestProxy = nullptr;
    QTimer m_autosaveTimer;
    UpdateChecker *m_updateChecker = nullptr;
    QTimer m_updateTimer;
    QLabel *m_versionLabel = nullptr;       ///< bottom right: "TableIO 1.1.0 – aktuell"
    QPushButton *m_updateButton = nullptr;  ///< takes its place when there is a new version
    QUrl m_updateDownload;

    Guest::Id m_selectedGuestId = Guest::InvalidId;
    SeatId m_selectedSeat;
    Guest::Id m_pendingGuestId = Guest::InvalidId;
    /// Remembers the selection while the guest table is rebuilt.
    Guest::Id m_guestToRestore = Guest::InvalidId;
};
