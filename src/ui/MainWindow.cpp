#include "MainWindow.h"

#include "BadgeButton.h"
#include "BadgeIcon.h"
#include "BadgeMenu.h"
#include "EventDialog.h"
#include "FloorPlanPalette.h"
#include "FloorPlanScene.h"
#include "FloorPlanView.h"
#include "GuestDialog.h"
#include "GuestFilterProxyModel.h"
#include "GuestTableModel.h"
#include "ImportDialog.h"
#include "SeatDialog.h"
#include "SelectedRowDelegate.h"
#include "TableDialog.h"
#include "ViewerWindow.h"
#include "io/EventStorage.h"
#include "io/FloorPlanStorage.h"
#include "io/ServiceListPdf.h"
#include "io/UpdateChecker.h"
#include "model/ElementTemplate.h"
#include "model/Event.h"
#include "ui_mainwindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineF>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QStandardPaths>
#include <QTime>
#include <QVersionNumber>

#include <chrono>

namespace {

QString seatListText(const QList<SeatId> &seats) {
    QStringList texts;
    for (const SeatId seat : seats) {
        texts.append(seat.toString());
    }
    return texts.join(QStringLiteral(", "));
}

/// Folder where file dialogs start when there is no better one.
QString documentsDirectory() {
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

/// Asks a yes/no question with German buttons; returns true for @p confirmText.
bool confirm(QWidget *parent, const QString &title, const QString &text, const QString &confirmText) {
    QMessageBox box(QMessageBox::Question, title, text, QMessageBox::NoButton, parent);
    QPushButton *confirmButton = box.addButton(confirmText, QMessageBox::DestructiveRole);
    box.addButton(QStringLiteral("Abbrechen"), QMessageBox::RejectRole);
    box.exec();
    return box.clickedButton() == confirmButton;
}

/// A free spot for a new chair along the bottom edge of the table.
QPointF freeSeatPosition(const Table &table) {
    const QRectF bounds = table.bounds();
    for (qreal x = bounds.left() + 6; x <= bounds.right() + 30; x += 14) {
        const QPointF candidate(x, bounds.bottom() + 9);
        const bool taken = std::any_of(table.seats().begin(), table.seats().end(), [&candidate](const Seat &seat) {
            return QLineF(seat.position, candidate).length() < 12;
        });
        if (!taken) {
            return candidate;
        }
    }
    return {bounds.center().x(), bounds.bottom() + 24};
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_ui(std::make_unique<Ui::MainWindow>()),
      m_viewer(std::make_unique<ViewerWindow>()) {
    m_ui->setupUi(this);

    // Guest list and details stay narrow, the floor plan gets the remaining space.
    m_ui->mainSplitter->setStretchFactor(0, 0);
    m_ui->mainSplitter->setStretchFactor(1, 1);
    m_ui->mainSplitter->setStretchFactor(2, 0);
    m_ui->mainSplitter->setSizes({640, 900, 300});

    m_floorPlan = new FloorPlanScene(FloorPlanScene::Mode::Staff, this);
    m_ui->floorPlanView->setFloorPlanScene(m_floorPlan);
    m_ui->paletteDock->hide(); // only shown in the floor plan editor

    setupGuestList();

    // Changes are collected and saved shortly afterwards in one go.
    m_autosaveTimer.setSingleShot(true);
    m_autosaveTimer.setInterval(1000);

    setupUpdates();
    setupConnections();
    newEvent(EventDialog::defaultName(EventDialog::defaultDate()), EventDialog::defaultDate(),
             FloorPlanStorage::defaultFloorPlan());
}

MainWindow::~MainWindow() {
    // The scene is a child object and is destroyed after this window; its last
    // selectionChanged signal must not reach the half-destroyed window.
    m_floorPlan->disconnect(this);
}

// --- Setup -------------------------------------------------------------------

void MainWindow::setupGuestList() {
    m_guestModel = new GuestTableModel(this);
    m_guestProxy = new GuestFilterProxyModel(this);
    m_guestProxy->setSourceModel(m_guestModel);

    QTableView *view = m_ui->guestTableView;
    view->setModel(m_guestProxy);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setAlternatingRowColors(true);
    view->setItemDelegate(new SelectedRowDelegate(view));
    view->setSortingEnabled(true); // click a column header to sort, e.g. by group or display name
    view->sortByColumn(GuestTableModel::RoomColumn, Qt::AscendingOrder);
    view->verticalHeader()->hide();
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    view->horizontalHeader()->setStretchLastSection(true);
    view->setContextMenuPolicy(Qt::CustomContextMenu); // right click: see showGuestContextMenu()
    // Icons are scaled down to this size, so leave room for all symbols side by side.
    view->setIconSize({static_cast<int>(Badge::symbols().size()) * BadgeIcon::Size, BadgeIcon::Size});
}

void MainWindow::setupConnections() {
    // File
    connect(m_ui->actionNewEvent, &QAction::triggered, this, &MainWindow::onNewEvent);
    connect(m_ui->actionOpenEvent, &QAction::triggered, this, &MainWindow::onOpenEvent);
    connect(m_ui->actionSaveEvent, &QAction::triggered, this, &MainWindow::onSaveEvent);
    connect(m_ui->actionSaveEventAs, &QAction::triggered, this, &MainWindow::onSaveEventAs);
    connect(m_ui->actionImportGuests, &QAction::triggered, this, &MainWindow::onImportGuests);
    connect(m_ui->actionExportServiceList, &QAction::triggered, this, &MainWindow::onExportServiceList);
    connect(&m_autosaveTimer, &QTimer::timeout, this, &MainWindow::autosave);

    // Guests
    connect(m_ui->actionAddGuest, &QAction::triggered, this, &MainWindow::onAddGuest);
    connect(m_ui->actionEditGuest, &QAction::triggered, this, &MainWindow::onEditGuest);
    connect(m_ui->actionRemoveGuest, &QAction::triggered, this, &MainWindow::onRemoveGuest);
    connect(m_ui->guestTableView, &QTableView::doubleClicked, m_ui->actionEditGuest, &QAction::trigger);
    connect(m_ui->guestTableView, &QTableView::customContextMenuRequested, this, &MainWindow::showGuestContextMenu);
    connect(m_ui->guestBadgeButton, &BadgeButton::badgesChanged, this, &MainWindow::pinBadges);
    connect(m_ui->guestTableView->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            &MainWindow::onCurrentGuestChanged);

    // Rebuilding the table (guest edited, filter) loses the selection - remember and restore it.
    connect(m_guestProxy, &QAbstractItemModel::modelAboutToBeReset, this, [this] {
        m_guestToRestore = m_selectedGuestId;
    });
    connect(m_guestProxy, &QAbstractItemModel::modelReset, this, [this] {
        if (m_guestToRestore != Guest::InvalidId) {
            selectGuest(m_guestToRestore);
        }
    });

    // Search and filters
    connect(m_ui->guestSearchEdit, &QLineEdit::textChanged, this, &MainWindow::applyFilters);
    connect(m_ui->placementFilterComboBox, &QComboBox::currentIndexChanged, this, &MainWindow::applyFilters);
    connect(m_ui->stateFilterComboBox, &QComboBox::currentIndexChanged, this, &MainWindow::applyFilters);
    connect(m_ui->tableFilterComboBox, &QComboBox::currentIndexChanged, this, &MainWindow::applyFilters);

    // Floor plan. Dialogs open after the mouse event, not in the middle of it.
    connect(m_floorPlan, &FloorPlanScene::seatClicked, this, &MainWindow::onSeatClicked);
    connect(m_floorPlan, &FloorPlanScene::seatDoubleClicked, this, [this](SeatId seat) {
        QTimer::singleShot(0, this, [this, seat] { onSeatDoubleClicked(seat); });
    });
    connect(m_floorPlan, &FloorPlanScene::tableDoubleClicked, this, [this](int number) {
        QTimer::singleShot(0, this, [this, number] { onRenumberTable(number); });
    });
    connect(m_floorPlan, &QGraphicsScene::selectionChanged, this, &MainWindow::updateEditorActions);
    connect(m_floorPlan, &FloorPlanScene::editorContextMenuRequested, this, &MainWindow::showEditorContextMenu);

    // Details
    connect(m_ui->assignSeatsButton, &QPushButton::clicked, this, [this] {
        m_pendingGuestId == Guest::InvalidId ? startPendingAssignment() : cancelPendingAssignment();
    });
    connect(m_ui->releaseGuestSeatsButton, &QPushButton::clicked, this, [this] {
        m_event->releaseSeatsOfGuest(m_selectedGuestId);
    });
    connect(m_ui->assignGuestToSeatButton, &QPushButton::clicked, this, [this] { openSeatDialog(m_selectedSeat); });
    connect(m_ui->markPlaceholderButton, &QPushButton::clicked, this, &MainWindow::onMarkPlaceholder);
    connect(m_ui->releaseSeatButton, &QPushButton::clicked, this, [this] { m_event->releaseSeat(m_selectedSeat); });

    // Floor plan editor
    connect(m_ui->actionEditFloorPlan, &QAction::toggled, this, &MainWindow::setEditMode);
    connect(m_ui->actionAddTable, &QAction::triggered, this, &MainWindow::onAddTable);
    connect(m_ui->actionRenumberTable, &QAction::triggered, this, [this] { onRenumberTable(m_floorPlan->selectedTable()); });
    connect(m_ui->actionRotateTable, &QAction::triggered, this, &MainWindow::onRotateTable);
    connect(m_ui->actionRemoveTable, &QAction::triggered, this, &MainWindow::onRemoveTable);
    connect(m_ui->actionAddSeat, &QAction::triggered, this, &MainWindow::onAddSeat);
    connect(m_ui->actionRenumberSeat, &QAction::triggered, this, [this] { onRenumberSeat(m_floorPlan->selectedEditorSeat()); });
    connect(m_ui->actionRemoveSeat, &QAction::triggered, this, &MainWindow::onRemoveSeat);
    connect(m_ui->actionEditAreaText, &QAction::triggered, this, [this] { onEditAreaText(m_floorPlan->selectedArea()); });
    connect(m_ui->actionRemoveArea, &QAction::triggered, this, &MainWindow::onRemoveArea);
    connect(m_ui->actionClearFloorPlan, &QAction::triggered, this, &MainWindow::onClearFloorPlan);
    connect(m_floorPlan, &FloorPlanScene::areaDoubleClicked, this, [this](int index) {
        QTimer::singleShot(0, this, [this, index] { onEditAreaText(index); });
    });
    // Palette: drag into the plan or double-click (then it lands in the middle of the plan)
    connect(m_ui->floorPlanView, &FloorPlanView::elementDropped, this, &MainWindow::addElement);
    connect(m_ui->paletteList, &FloorPlanPalette::templateActivated, this, [this](int index) {
        addElement(index, m_ui->floorPlanView->visibleCentre());
    });
    connect(m_ui->actionLoadFloorPlanTemplate, &QAction::triggered, this, &MainWindow::onLoadFloorPlanTemplate);
    connect(m_ui->actionSaveFloorPlanTemplate, &QAction::triggered, this, &MainWindow::onSaveFloorPlanTemplate);

    // TV view
    connect(m_ui->actionOpenTvView, &QAction::triggered, this, [this] {
        m_viewer->show();
        m_viewer->raise();
        m_viewer->activateWindow();
    });
}

void MainWindow::setEvent(std::unique_ptr<Event> event, const QString &filePath) {
    cancelPendingAssignment();
    m_autosaveTimer.stop();
    m_selectedGuestId = Guest::InvalidId;
    m_selectedSeat = {};

    // The old event lives until the end of this function, so no widget points
    // to a deleted object in between.
    const std::unique_ptr<Event> previous = std::move(m_event);
    m_event = std::move(event);

    m_guestModel->setEvent(m_event.get());
    m_floorPlan->setEvent(m_event.get());
    m_viewer->setEvent(m_event.get());

    connect(m_event.get(), &Event::changed, this, [this] {
        refreshProgress();
        refreshDetail();
        if (!m_filePath.isEmpty()) {
            m_autosaveTimer.start();
        }
    });
    connect(m_event.get(), &Event::floorPlanChanged, this, [this] {
        refreshTableFilter();
        // A seat that was selected may have been renumbered or removed.
        if (!m_event->floorPlan().contains(m_selectedSeat)) {
            m_selectedSeat = {};
        }
        m_floorPlan->setSelectedSeat(m_selectedSeat);
        updateEditorActions();
    });
    connect(m_event.get(), &Event::modifiedChanged, this, &MainWindow::refreshTitle);

    setFilePath(filePath);
    refreshTableFilter();
    refreshProgress();
    refreshDetail();
    refreshTitle();
    updateEditorActions();
}

void MainWindow::setFilePath(const QString &filePath) {
    if (m_filePath != filePath) {
        m_filePath = filePath;
        emit filePathChanged(m_filePath);
    }
    refreshTitle();
}

// --- File --------------------------------------------------------------------

void MainWindow::newEvent(const QString &name, QDate date, const FloorPlan &floorPlan) {
    auto event = std::make_unique<Event>(floorPlan);
    event->setName(name);
    event->setDate(date);
    event->setModified(false);
    setEvent(std::move(event), QString());
}

bool MainWindow::openFile(const QString &filePath) {
    QString error;
    QStringList warnings;
    std::unique_ptr<Event> event = EventStorage::load(filePath, FloorPlanStorage::defaultFloorPlan(), &error, &warnings);
    if (!event) {
        QMessageBox::critical(this, QStringLiteral("Öffnen fehlgeschlagen"), error);
        return false;
    }
    setEvent(std::move(event), filePath);
    if (!warnings.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Hinweis"), warnings.join(QLatin1Char('\n')));
    }
    statusBar()->showMessage(QStringLiteral("Geöffnet: %1").arg(QDir::toNativeSeparators(filePath)), 5000);
    return true;
}

bool MainWindow::saveToFile(const QString &filePath) {
    QString error;
    if (!EventStorage::save(*m_event, filePath, &error)) {
        QMessageBox::critical(this, QStringLiteral("Speichern fehlgeschlagen"), error);
        return false;
    }
    m_autosaveTimer.stop();
    m_event->setModified(false);
    setFilePath(filePath);
    statusBar()->showMessage(QStringLiteral("Gespeichert: %1").arg(QDir::toNativeSeparators(filePath)), 5000);
    return true;
}

bool MainWindow::maybeSave() {
    if (!m_event->isModified()) {
        return true;
    }
    QMessageBox box(QMessageBox::Question, QStringLiteral("Änderungen speichern?"),
                    QStringLiteral("„%1“ enthält ungespeicherte Änderungen.").arg(m_event->name()),
                    QMessageBox::NoButton, this);
    QPushButton *saveButton = box.addButton(QStringLiteral("Speichern"), QMessageBox::AcceptRole);
    QPushButton *discardButton = box.addButton(QStringLiteral("Verwerfen"), QMessageBox::DestructiveRole);
    box.addButton(QStringLiteral("Abbrechen"), QMessageBox::RejectRole);
    box.exec();

    if (box.clickedButton() == saveButton) {
        onSaveEvent();
        return !m_event->isModified();
    }
    return box.clickedButton() == discardButton;
}

void MainWindow::onNewEvent() {
    if (!maybeSave()) {
        return;
    }
    EventDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    FloorPlan floorPlan = FloorPlanStorage::defaultFloorPlan();
    if (dialog.floorPlanSource() == EventDialog::FloorPlanSource::Current) {
        floorPlan = m_event->floorPlan();
    } else if (dialog.floorPlanSource() == EventDialog::FloorPlanSource::File) {
        QString error;
        const std::optional<FloorPlan> loaded = FloorPlanStorage::load(dialog.templatePath(), &error);
        if (!loaded) {
            QMessageBox::critical(this, QStringLiteral("Vorlage konnte nicht geladen werden"), error);
            return;
        }
        floorPlan = *loaded;
    }
    newEvent(dialog.eventName(), dialog.eventDate(), floorPlan);
}

void MainWindow::onOpenEvent() {
    if (!maybeSave()) {
        return;
    }
    const QString directory = m_filePath.isEmpty() ? documentsDirectory() : QFileInfo(m_filePath).absolutePath();
    const QString filePath = QFileDialog::getOpenFileName(this, QStringLiteral("Veranstaltung öffnen"), directory,
                                                          EventStorage::fileFilter());
    if (!filePath.isEmpty()) {
        openFile(filePath);
    }
}

void MainWindow::onSaveEvent() {
    if (m_filePath.isEmpty()) {
        onSaveEventAs();
    } else {
        saveToFile(m_filePath);
    }
}

void MainWindow::onSaveEventAs() {
    const QString suggestion = m_filePath.isEmpty()
                                   ? QDir(documentsDirectory()).filePath(m_event->name() + QLatin1Char('.')
                                                                         + EventStorage::fileExtension())
                                   : m_filePath;
    QString filePath = QFileDialog::getSaveFileName(this, QStringLiteral("Veranstaltung speichern"), suggestion,
                                                    EventStorage::fileFilter());
    if (filePath.isEmpty()) {
        return;
    }
    if (QFileInfo(filePath).suffix().isEmpty()) {
        filePath += QLatin1Char('.') + EventStorage::fileExtension();
    }
    saveToFile(filePath);
}

void MainWindow::autosave() {
    if (m_filePath.isEmpty() || !m_event->isModified()) {
        return;
    }
    // Quietly in the background: a failure shows up in the status bar and the
    // window title keeps its asterisk, but there is no disruptive dialog.
    QString error;
    if (EventStorage::save(*m_event, m_filePath, &error)) {
        m_event->setModified(false);
        statusBar()->showMessage(QStringLiteral("Automatisch gespeichert um %1")
                                     .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss"))), 5000);
    } else {
        statusBar()->showMessage(QStringLiteral("Automatisches Speichern fehlgeschlagen: %1").arg(error));
    }
}

void MainWindow::onExportServiceList() {
    const QString directory = m_filePath.isEmpty() ? documentsDirectory() : QFileInfo(m_filePath).absolutePath();
    const QString suggestion = QDir(directory).filePath(QStringLiteral("%1 – Serviceliste.pdf").arg(m_event->name()));
    QString filePath = QFileDialog::getSaveFileName(this, QStringLiteral("Serviceliste speichern"), suggestion,
                                                    ServiceListPdf::fileFilter());
    if (filePath.isEmpty()) {
        return;
    }
    if (QFileInfo(filePath).suffix().isEmpty()) {
        filePath += QStringLiteral(".pdf");
    }
    QString error;
    if (!ServiceListPdf::write(*m_event, filePath, &error)) {
        QMessageBox::critical(this, QStringLiteral("Export fehlgeschlagen"), error);
        return;
    }
    statusBar()->showMessage(QStringLiteral("Serviceliste gespeichert: %1").arg(QDir::toNativeSeparators(filePath)), 8000);
    // Open it right away, so the list can be printed for the service.
    QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
}

// --- Guests ------------------------------------------------------------------

void MainWindow::onAddGuest() {
    GuestDialog dialog(*m_event, this);
    if (dialog.exec() == QDialog::Accepted) {
        selectGuest(m_event->addGuest(dialog.guest()));
    }
}

void MainWindow::onEditGuest() {
    const Guest *guest = m_event->guest(m_selectedGuestId);
    if (guest == nullptr) {
        return;
    }
    GuestDialog dialog(*m_event, this);
    dialog.setGuest(*guest);
    if (dialog.exec() == QDialog::Accepted) {
        const int seatsBefore = static_cast<int>(m_event->seatsOfGuest(m_selectedGuestId).size());
        m_event->updateGuest(dialog.guest());
        const int released = seatsBefore - static_cast<int>(m_event->seatsOfGuest(m_selectedGuestId).size());
        if (released > 0) {
            statusBar()->showMessage(
                QStringLiteral("Die Personenzahl wurde verringert – %1 Platz/Plätze wurden freigegeben.").arg(released), 8000);
        }
    }
}

void MainWindow::onRemoveGuest() {
    const Guest *guest = m_event->guest(m_selectedGuestId);
    if (guest == nullptr) {
        return;
    }
    const int seats = static_cast<int>(m_event->seatsOfGuest(guest->id()).size());
    QString question = QStringLiteral("„%1“ wirklich entfernen?").arg(guest->summary());
    if (seats > 0) {
        question += QStringLiteral("\n%1 Platz/Plätze werden dadurch frei.").arg(seats);
    }
    if (confirm(this, QStringLiteral("Gast entfernen"), question, QStringLiteral("Entfernen"))) {
        const Guest::Id id = m_selectedGuestId;
        m_selectedGuestId = Guest::InvalidId; // otherwise the removed guest would be reselected
        m_event->removeGuest(id);
        refreshDetail();
    }
}

void MainWindow::pinBadges(const Badges &badges) {
    const Guest *guest = m_event->guest(m_selectedGuestId);
    if (guest == nullptr) {
        return;
    }
    Guest updated = *guest;
    updated.setBadges(badges);
    m_event->updateGuest(updated);
}

void MainWindow::showGuestContextMenu(const QPoint &position) {
    const QModelIndex index = m_ui->guestTableView->indexAt(position);
    if (!index.isValid()) {
        return; // empty space below the last guest
    }
    m_ui->guestTableView->setCurrentIndex(index); // the menu always applies to the selected guest
    BadgeMenu menu(this);
    menu.setBadges(m_event->guest(m_selectedGuestId)->badges());
    connect(&menu, &BadgeMenu::badgesChanged, this, &MainWindow::pinBadges);
    menu.addSeparator();
    menu.addActions({m_ui->actionEditGuest, m_ui->actionRemoveGuest});
    menu.exec(m_ui->guestTableView->viewport()->mapToGlobal(position));
}

void MainWindow::onImportGuests() {
    ImportDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const MergeSummary summary = m_event->mergeGuests(dialog.guests(), dialog.updateExisting());
    statusBar()->showMessage(QStringLiteral("Import abgeschlossen: %1 neu, %2 aktualisiert, %3 unverändert")
                                 .arg(summary.added).arg(summary.updated).arg(summary.skipped), 10000);
}

void MainWindow::selectGuest(Guest::Id guestId) {
    const int sourceRow = m_guestModel->rowOfGuest(guestId);
    const QModelIndex proxyIndex = m_guestProxy->mapFromSource(m_guestModel->index(sourceRow, 0));
    if (proxyIndex.isValid()) {
        // Show the row, but leave the columns where they are: this also runs after every
        // change to a guest, and the list must not jump back to the first column then.
        QScrollBar *columns = m_ui->guestTableView->horizontalScrollBar();
        const int firstColumn = columns->value();
        m_ui->guestTableView->setCurrentIndex(proxyIndex); // triggers onCurrentGuestChanged
        m_ui->guestTableView->scrollTo(proxyIndex);
        columns->setValue(firstColumn);
    } else {
        // The guest does not exist (any more) or is filtered out.
        m_ui->guestTableView->setCurrentIndex({});
    }
}

void MainWindow::onCurrentGuestChanged(const QModelIndex &current) {
    const Guest::Id id = current.isValid() ? current.data(GuestTableModel::GuestIdRole).toInt() : Guest::InvalidId;
    if (id != m_pendingGuestId) {
        cancelPendingAssignment();
    }
    m_selectedGuestId = id;
    if (id != Guest::InvalidId) {
        // Guest and seat are never selected at the same time.
        m_selectedSeat = {};
        m_floorPlan->setSelectedSeat({});
    }
    refreshDetail();
}

void MainWindow::applyFilters() {
    m_guestProxy->setSearchText(m_ui->guestSearchEdit->text());

    // Order of the entries: all, not placed, partially placed, fully placed
    std::optional<PlacementStatus> placement;
    switch (m_ui->placementFilterComboBox->currentIndex()) {
    case 1:
        placement = PlacementStatus::NotPlaced;
        break;
    case 2:
        placement = PlacementStatus::PartiallyPlaced;
        break;
    case 3:
        placement = PlacementStatus::FullyPlaced;
        break;
    default:
        break;
    }
    m_guestProxy->setPlacementFilter(placement);

    m_guestProxy->setStateFilter(m_ui->stateFilterComboBox->currentIndex() > 0
                                     ? m_ui->stateFilterComboBox->currentText() : QString());
    m_guestProxy->setTableFilter(m_ui->tableFilterComboBox->currentData().toInt());
}

void MainWindow::refreshTableFilter() {
    // The tables come from the plan, which can change in the editor.
    QComboBox *combo = m_ui->tableFilterComboBox;
    const int current = combo->currentData().toInt();
    const QSignalBlocker blocker(combo);
    combo->clear();
    combo->addItem(QStringLiteral("Alle Tische"), 0);
    for (const Table &table : m_event->floorPlan().tables()) {
        combo->addItem(QStringLiteral("Tisch %1").arg(table.number()), table.number());
    }
    combo->setCurrentIndex(qMax(0, combo->findData(current)));
    applyFilters();
}

// --- Seats -------------------------------------------------------------------

void MainWindow::selectSeat(SeatId seat) {
    m_selectedSeat = seat;
    m_ui->guestTableView->setCurrentIndex({}); // clears the guest selection
    m_floorPlan->setSelectedSeat(seat);
    refreshDetail();
}

void MainWindow::onSeatClicked(SeatId seat) {
    if (m_pendingGuestId != Guest::InvalidId) {
        assignPendingSeat(seat);
    } else {
        selectSeat(seat);
    }
}

void MainWindow::onSeatDoubleClicked(SeatId seat) {
    if (m_floorPlan->isEditMode()) {
        onRenumberSeat(seat);
    } else if (m_pendingGuestId == Guest::InvalidId) {
        openSeatDialog(seat);
    }
}

void MainWindow::openSeatDialog(SeatId seat, Guest::Id preselectedGuest) {
    if (!m_event->floorPlan().contains(seat)) {
        return;
    }
    SeatDialog dialog(*m_event, seat, this);
    if (preselectedGuest != Guest::InvalidId) {
        dialog.preselectGuest(preselectedGuest);
    }
    if (dialog.exec() == QDialog::Accepted) {
        applySeatDialog(dialog, seat);
    }
}

void MainWindow::applySeatDialog(const SeatDialog &dialog, SeatId seat) {
    switch (dialog.action()) {
    case SeatDialog::Action::AssignGuest: {
        const Guest::Id guestId = dialog.guestId();
        const QList<SeatId> seats = dialog.seats();
        // A placeholder is replaced by the assignment.
        if (m_event->occupancy(seat).kind == SeatOccupancy::Kind::Placeholder) {
            m_event->releaseSeat(seat);
        }
        QList<SeatId> assigned;
        for (const SeatId target : seats) {
            if (m_event->assignSeat(target, guestId) == AssignResult::Ok) {
                assigned.append(target);
            }
        }
        selectGuest(guestId);
        if (const Guest *guest = m_event->guest(guestId)) {
            statusBar()->showMessage(QStringLiteral("%1: Platz/Plätze %2 vergeben.")
                                         .arg(guest->summary(), seatListText(assigned)), 8000);
        }
        break;
    }
    case SeatDialog::Action::SetPlaceholder:
        m_event->setPlaceholder(seat, dialog.note());
        selectSeat(seat);
        break;
    case SeatDialog::Action::Release:
        m_event->releaseSeat(seat);
        selectSeat(seat);
        break;
    case SeatDialog::Action::None:
        break;
    }
}

void MainWindow::onMarkPlaceholder() {
    const SeatOccupancy occupancy = m_event->occupancy(m_selectedSeat);
    bool ok = false;
    const QString note = QInputDialog::getText(this, QStringLiteral("Platzhalter"),
                                               QStringLiteral("Interne Notiz (für Gäste nicht sichtbar):"),
                                               QLineEdit::Normal, occupancy.note, &ok);
    if (ok) {
        m_event->setPlaceholder(m_selectedSeat, note);
    }
}

void MainWindow::startPendingAssignment() {
    const Guest *guest = m_event->guest(m_selectedGuestId);
    if (guest == nullptr || m_event->openPersonCount(guest->id()) <= 0) {
        return;
    }
    m_ui->actionEditFloorPlan->setChecked(false); // picking chairs does not work in the editor
    m_pendingGuestId = guest->id();
    m_ui->assignSeatsButton->setText(QStringLiteral("Platzwahl beenden (Esc)"));
    refreshDetail();
    statusBar()->showMessage(QStringLiteral("%1: %2 freie Stühle im Tischplan anklicken. Ein Klick auf einen "
                                            "eigenen Platz gibt ihn wieder frei.")
                                 .arg(guest->summary()).arg(m_event->openPersonCount(guest->id())));
}

void MainWindow::cancelPendingAssignment() {
    if (m_pendingGuestId == Guest::InvalidId) {
        return;
    }
    m_pendingGuestId = Guest::InvalidId;
    m_ui->assignSeatsButton->setText(QStringLiteral("Plätze zuweisen …"));
    statusBar()->clearMessage();
    refreshDetail();
}

void MainWindow::assignPendingSeat(SeatId seat) {
    const Guest *guest = m_event->guest(m_pendingGuestId);
    if (guest == nullptr) {
        cancelPendingAssignment();
        return;
    }
    const QString summary = guest->summary();
    const SeatOccupancy occupancy = m_event->occupancy(seat);

    // A click on one of the guest's own chairs takes it back.
    if (occupancy.kind == SeatOccupancy::Kind::Guest && occupancy.guestId == guest->id()) {
        m_event->releaseSeat(seat);
        statusBar()->showMessage(QStringLiteral("%1: Platz %2 wieder freigegeben – noch %3 offen.")
                                     .arg(summary, seat.toString()).arg(m_event->openPersonCount(m_pendingGuestId)));
        return;
    }
    if (!occupancy.isFree()) {
        statusBar()->showMessage(QStringLiteral("Platz %1 ist nicht frei – bitte einen freien Stuhl wählen (Esc beendet).")
                                     .arg(seat.toString()));
        return;
    }

    m_event->assignSeat(seat, guest->id());
    const int open = m_event->openPersonCount(m_pendingGuestId);
    if (open == 0) {
        const QList<SeatId> seats = m_event->seatsOfGuest(m_pendingGuestId);
        cancelPendingAssignment();
        statusBar()->showMessage(QStringLiteral("%1: alle Plätze vergeben (%2).").arg(summary, seatListText(seats)), 8000);
    } else {
        statusBar()->showMessage(QStringLiteral("%1: Platz %2 vergeben – noch %3 offen. Nächsten Stuhl anklicken oder Esc.")
                                     .arg(summary, seat.toString()).arg(open));
    }
}

// --- Floor plan editor -------------------------------------------------------

void MainWindow::setEditMode(bool enabled) {
    if (m_ui->actionEditFloorPlan->isChecked() != enabled) {
        m_ui->actionEditFloorPlan->setChecked(enabled); // calls back into this function
        return;
    }
    cancelPendingAssignment();
    m_floorPlan->setEditMode(enabled);
    m_ui->paletteDock->setVisible(enabled);
    m_ui->detailStack->setVisible(!enabled); // the plan gets the space while editing
    if (enabled) {
        selectSeat({});
        statusBar()->showMessage(QStringLiteral("Bearbeitungsmodus: Elemente aus der Palette ziehen, im Plan verschieben, "
                                                "Doppelklick zum Umnummerieren, Rechtsklick für weitere Aktionen."));
    } else {
        statusBar()->clearMessage();
    }
    updateEditorActions();
}

void MainWindow::updateEditorActions() {
    const bool editing = m_floorPlan->isEditMode();
    const bool tableSelected = editing && m_floorPlan->selectedTable() > 0;
    const bool seatSelected = editing && m_floorPlan->selectedEditorSeat().isValid();
    const bool areaSelected = editing && m_floorPlan->selectedArea() >= 0;
    m_ui->actionEditAreaText->setEnabled(areaSelected);
    m_ui->actionRemoveArea->setEnabled(areaSelected);
    m_ui->actionClearFloorPlan->setEnabled(editing);
    m_ui->actionAddTable->setEnabled(editing);
    m_ui->actionRenumberTable->setEnabled(tableSelected);
    m_ui->actionRotateTable->setEnabled(tableSelected);
    m_ui->actionRemoveTable->setEnabled(tableSelected);
    m_ui->actionAddSeat->setEnabled(tableSelected);
    m_ui->actionRenumberSeat->setEnabled(seatSelected);
    m_ui->actionRemoveSeat->setEnabled(seatSelected);
}

void MainWindow::showEditorContextMenu(const QPoint &screenPos) {
    QMenu menu(this);
    if (m_floorPlan->selectedEditorSeat().isValid()) {
        menu.addActions({m_ui->actionRenumberSeat, m_ui->actionRemoveSeat});
    } else if (m_floorPlan->selectedTable() > 0) {
        menu.addActions({m_ui->actionRenumberTable, m_ui->actionRotateTable, m_ui->actionAddSeat});
        menu.addSeparator();
        menu.addAction(m_ui->actionRemoveTable);
    } else if (m_floorPlan->selectedArea() >= 0) {
        menu.addActions({m_ui->actionEditAreaText, m_ui->actionRemoveArea});
    } else {
        menu.addActions({m_ui->actionAddTable, m_ui->actionClearFloorPlan});
    }
    menu.exec(screenPos);
}

void MainWindow::onAddTable() {
    TableDialog dialog(m_event->floorPlan(), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    // New tables appear in the middle of the visible plan; from there they are dragged into place.
    const QPointF centre = m_ui->floorPlanView->mapToScene(m_ui->floorPlanView->viewport()->rect().center());
    const Table table = dialog.createTable(centre);
    if (m_event->addTable(table)) {
        m_floorPlan->selectTableInEditor(table.number());
    }
}

void MainWindow::onRenumberTable(int number) {
    if (m_event->floorPlan().table(number) == nullptr) {
        return;
    }
    bool ok = false;
    const int newNumber = QInputDialog::getInt(this, QStringLiteral("Tisch umnummerieren"),
                                               QStringLiteral("Neue Nummer für Tisch %1:").arg(number),
                                               number, 1, 9999, 1, &ok);
    if (!ok || newNumber == number) {
        return;
    }
    if (!m_event->renumberTable(number, newNumber)) {
        QMessageBox::warning(this, QStringLiteral("Tisch umnummerieren"),
                             QStringLiteral("Tisch %1 gibt es bereits.").arg(newNumber));
        return;
    }
    m_floorPlan->selectTableInEditor(newNumber);
}

void MainWindow::onRotateTable() {
    m_event->rotateTable(m_floorPlan->selectedTable());
}

void MainWindow::onRemoveTable() {
    const int number = m_floorPlan->selectedTable();
    const Table *table = m_event->floorPlan().table(number);
    if (table == nullptr) {
        return;
    }
    int occupied = 0;
    for (const Seat &seat : table->seats()) {
        occupied += m_event->occupancy(SeatId{number, seat.number}).isFree() ? 0 : 1;
    }
    QString question = QStringLiteral("Tisch %1 mit %2 Plätzen entfernen?").arg(number).arg(table->seatCount());
    if (occupied > 0) {
        question += QStringLiteral("\n%1 belegte Plätze bzw. Platzhalter werden dadurch frei.").arg(occupied);
    }
    if (confirm(this, QStringLiteral("Tisch entfernen"), question, QStringLiteral("Entfernen"))) {
        m_event->removeTable(number);
    }
}

void MainWindow::onAddSeat() {
    const Table *table = m_event->floorPlan().table(m_floorPlan->selectedTable());
    if (table == nullptr) {
        return;
    }
    const SeatId seat = m_event->addSeat(table->number(), freeSeatPosition(*table));
    m_floorPlan->selectSeatInEditor(seat);
}

void MainWindow::onRenumberSeat(SeatId seat) {
    if (!m_event->floorPlan().contains(seat)) {
        return;
    }
    bool ok = false;
    const int newNumber = QInputDialog::getInt(this, QStringLiteral("Platz umnummerieren"),
                                               QStringLiteral("Neue Nummer für Platz %1:").arg(seat.toString()),
                                               seat.seat, 1, 99, 1, &ok);
    if (!ok || newNumber == seat.seat) {
        return;
    }
    if (!m_event->renumberSeat(seat, newNumber)) {
        QMessageBox::warning(this, QStringLiteral("Platz umnummerieren"),
                             QStringLiteral("Tisch %1 hat bereits einen Platz %2.").arg(seat.table).arg(newNumber));
        return;
    }
    m_floorPlan->selectSeatInEditor(SeatId{seat.table, newNumber});
}

void MainWindow::onRemoveSeat() {
    const SeatId seat = m_floorPlan->selectedEditorSeat();
    if (!seat.isValid()) {
        return;
    }
    if (!m_event->occupancy(seat).isFree()
        && !confirm(this, QStringLiteral("Platz entfernen"),
                    QStringLiteral("Platz %1 ist belegt. Trotzdem entfernen?").arg(seat.toString()),
                    QStringLiteral("Entfernen"))) {
        return;
    }
    m_event->removeSeat(seat);
}

void MainWindow::addElement(int templateIndex, QPointF scenePos) {
    if (templateIndex < 0 || templateIndex >= ElementTemplate::all().size()) {
        return;
    }
    const ElementTemplate &element = ElementTemplate::all().at(templateIndex);
    if (element.kind == ElementTemplate::Kind::Table) {
        const Table table = element.createTable(m_event->floorPlan().nextTableNumber(), scenePos);
        if (m_event->addTable(table)) {
            m_floorPlan->selectTableInEditor(table.number());
            statusBar()->showMessage(QStringLiteral("Tisch %1 hinzugefügt – Doppelklick auf den Tisch zum Umnummerieren.")
                                         .arg(table.number()), 8000);
        }
    } else {
        const int index = m_event->addArea(element.createArea(scenePos));
        m_floorPlan->selectAreaInEditor(index);
        statusBar()->showMessage(QStringLiteral("%1 hinzugefügt – an der Ecke rechts unten lässt sich die Größe ändern.")
                                     .arg(element.name), 8000);
    }
}

void MainWindow::onEditAreaText(int index) {
    if (index < 0 || index >= m_event->floorPlan().areas().size()) {
        return;
    }
    bool ok = false;
    const QString text = QInputDialog::getMultiLineText(this, QStringLiteral("Beschriftung ändern"),
                                                        QStringLiteral("Text (Zeilenumbrüche erlaubt):"),
                                                        m_event->floorPlan().areas().at(index).text, &ok);
    if (ok) {
        m_event->setAreaText(index, text);
        m_floorPlan->selectAreaInEditor(index);
    }
}

void MainWindow::onRemoveArea() {
    m_event->removeArea(m_floorPlan->selectedArea());
}

void MainWindow::onClearFloorPlan() {
    const int occupied = m_event->placedPersons() + m_event->placeholderCount();
    QString question = QStringLiteral("Alle Tische, Plätze und Raumelemente entfernen? Danach lässt sich ein ganz "
                                      "neuer Plan aus der Palette zusammenstellen.");
    if (occupied > 0) {
        question += QStringLiteral("\n%1 vergebene Plätze bzw. Platzhalter werden dadurch frei.").arg(occupied);
    }
    if (confirm(this, QStringLiteral("Tischplan leeren"), question, QStringLiteral("Leeren"))) {
        m_event->clearFloorPlan();
    }
}

void MainWindow::removeEditorSelection() {
    if (m_floorPlan->selectedEditorSeat().isValid()) {
        onRemoveSeat();
    } else if (m_floorPlan->selectedTable() > 0) {
        onRemoveTable();
    } else if (m_floorPlan->selectedArea() >= 0) {
        onRemoveArea();
    }
}

void MainWindow::applyFloorPlan(const FloorPlan &floorPlan) {
    const int dropped = m_event->setFloorPlan(floorPlan);
    statusBar()->showMessage(dropped == 0
                                 ? QStringLiteral("Tischplan übernommen.")
                                 : QStringLiteral("Tischplan übernommen – %1 Plätze gibt es darin nicht mehr und wurden freigegeben.")
                                       .arg(dropped), 10000);
}

void MainWindow::onLoadFloorPlanTemplate() {
    const QString filePath = QFileDialog::getOpenFileName(this, QStringLiteral("Tischplan-Vorlage laden"),
                                                          documentsDirectory(), FloorPlanStorage::fileFilter());
    if (filePath.isEmpty()) {
        return;
    }
    QString error;
    const std::optional<FloorPlan> plan = FloorPlanStorage::load(filePath, &error);
    if (!plan) {
        QMessageBox::critical(this, QStringLiteral("Vorlage konnte nicht geladen werden"), error);
        return;
    }
    if (m_event->placedPersons() + m_event->placeholderCount() > 0
        && !confirm(this, QStringLiteral("Vorlage laden"),
                    QStringLiteral("Der aktuelle Tischplan wird ersetzt. Vergebene Plätze, die es in der Vorlage "
                                   "nicht gibt, werden freigegeben."),
                    QStringLiteral("Ersetzen"))) {
        return;
    }
    applyFloorPlan(*plan);
}

void MainWindow::onSaveFloorPlanTemplate() {
    const QString suggestion = QDir(documentsDirectory()).filePath(QStringLiteral("Tischplan.") + FloorPlanStorage::fileExtension());
    QString filePath = QFileDialog::getSaveFileName(this, QStringLiteral("Tischplan als Vorlage speichern"), suggestion,
                                                    FloorPlanStorage::fileFilter());
    if (filePath.isEmpty()) {
        return;
    }
    if (QFileInfo(filePath).suffix().isEmpty()) {
        filePath += QLatin1Char('.') + FloorPlanStorage::fileExtension();
    }
    QString error;
    if (FloorPlanStorage::save(m_event->floorPlan(), filePath, &error)) {
        statusBar()->showMessage(QStringLiteral("Vorlage gespeichert: %1").arg(QDir::toNativeSeparators(filePath)), 5000);
    } else {
        QMessageBox::critical(this, QStringLiteral("Speichern fehlgeschlagen"), error);
    }
}

// --- Updates -----------------------------------------------------------------

void MainWindow::setupUpdates() {
    m_updateChecker = new UpdateChecker(QVersionNumber::fromString(QApplication::applicationVersion()), this);
    m_updateTimer.setSingleShot(true);
    m_updateTimer.setInterval(std::chrono::hours(6)); // the program may stay open for days

    // Permanent widgets sit at the right end of the status bar; passing messages do not cover them.
    m_versionLabel = new QLabel(QStringLiteral("TableIO %1").arg(QApplication::applicationVersion()), this);
    m_versionLabel->setObjectName(QStringLiteral("versionLabel"));
    m_updateButton = new QPushButton(this);
    m_updateButton->setObjectName(QStringLiteral("updateButton"));
    m_updateButton->setFocusPolicy(Qt::NoFocus);
    QFont bold = m_updateButton->font();
    bold.setBold(true);
    m_updateButton->setFont(bold);
    m_updateButton->hide();
    statusBar()->setContentsMargins(0, 0, 10, 0);
    statusBar()->addPermanentWidget(m_versionLabel);
    statusBar()->addPermanentWidget(m_updateButton);

    connect(m_ui->actionCheckForUpdates, &QAction::triggered, this, &MainWindow::checkForUpdates);
    connect(&m_updateTimer, &QTimer::timeout, this, &MainWindow::checkForUpdates);
    connect(m_updateButton, &QPushButton::clicked, this, &MainWindow::onDownloadUpdate);
    connect(m_updateChecker, &UpdateChecker::updateAvailable, this, &MainWindow::onUpdateAvailable);
    connect(m_updateChecker, &UpdateChecker::upToDate, this, [this] { onNoUpdate(QStringLiteral("aktuell")); });
    connect(m_updateChecker, &UpdateChecker::failed, this, [this](const QString &error) {
        onNoUpdate(QStringLiteral("Suche nach Updates nicht möglich"), error);
    });
}

void MainWindow::checkForUpdates() {
    m_ui->actionCheckForUpdates->setEnabled(false); // until the answer is there
    m_updateTimer.start();
    m_updateChecker->check();
}

void MainWindow::onUpdateAvailable(const QVersionNumber &version, const QUrl &download) {
    m_ui->actionCheckForUpdates->setEnabled(true);
    m_updateDownload = download;
    m_updateButton->setText(QStringLiteral("Version %1 herunterladen").arg(version.toString()));
    m_updateButton->setToolTip(QStringLiteral("Installiert ist Version %1.").arg(m_updateChecker->currentVersion().toString()));
    m_updateButton->show();
    m_versionLabel->hide();
}

void MainWindow::onNoUpdate(const QString &text, const QString &toolTip) {
    m_ui->actionCheckForUpdates->setEnabled(true);
    if (!m_updateDownload.isEmpty()) {
        return; // found earlier; a lost connection does not take the offer away
    }
    m_versionLabel->setText(QStringLiteral("TableIO %1 – %2").arg(m_updateChecker->currentVersion().toString(), text));
    m_versionLabel->setToolTip(toolTip);
}

void MainWindow::onDownloadUpdate() {
    QDesktopServices::openUrl(m_updateDownload); // the browser downloads the file
    statusBar()->showMessage(QStringLiteral("Der Download läuft im Browser. Vor dem Installieren bitte speichern und "
                                            "TableIO beenden."), 30000);
}

// --- Display -----------------------------------------------------------------

void MainWindow::refreshDetail() {
    const Guest *guest = m_event->guest(m_selectedGuestId);
    m_ui->actionEditGuest->setEnabled(guest != nullptr);
    m_ui->actionRemoveGuest->setEnabled(guest != nullptr);
    m_ui->editGuestButton->setEnabled(guest != nullptr);
    m_ui->removeGuestButton->setEnabled(guest != nullptr);

    if (guest != nullptr) {
        const QList<SeatId> seats = m_event->seatsOfGuest(guest->id());
        m_ui->guestDetailTitleLabel->setText(guest->nameCardText());
        m_ui->guestRoomValueLabel->setText(guest->roomLabel());
        m_ui->guestNameValueLabel->setText(guest->group().isEmpty()
                                               ? guest->fullName()
                                               : QStringLiteral("%1\nGruppe: %2").arg(guest->fullName(), guest->group()));
        m_ui->guestPersonCountValueLabel->setText(QString::number(guest->personCount()));
        m_ui->guestStateValueLabel->setText(guest->state().isEmpty() ? QStringLiteral("–") : guest->state());
        m_ui->guestSeatsValueLabel->setText(seats.isEmpty() ? QStringLiteral("noch nicht platziert") : seatListText(seats));
        m_ui->guestPlacementValueLabel->setText(QStringLiteral("%1 von %2 platziert").arg(seats.size()).arg(guest->personCount()));
        m_ui->guestBadgeButton->setBadges(guest->badges());
        // While chairs are being picked the button ends that mode.
        m_ui->assignSeatsButton->setEnabled(m_pendingGuestId == guest->id() || m_event->openPersonCount(guest->id()) > 0);
        m_ui->releaseGuestSeatsButton->setEnabled(!seats.isEmpty());
        m_floorPlan->setHighlightedSeats(seats);
        m_ui->detailStack->setCurrentWidget(m_ui->guestDetailPage);
        return;
    }

    if (m_selectedSeat.isValid()) {
        const SeatOccupancy occupancy = m_event->occupancy(m_selectedSeat);
        const Guest *seatedGuest = m_event->guest(occupancy.guestId);
        m_ui->seatDetailTitleLabel->setText(QStringLiteral("Tisch %1 / Platz %2").arg(m_selectedSeat.table).arg(m_selectedSeat.seat));
        m_ui->seatGuestValueLabel->setText(seatedGuest ? seatedGuest->summary() : QStringLiteral("–"));
        m_ui->seatNoteValueLabel->setText(occupancy.note.isEmpty() ? QStringLiteral("–") : occupancy.note);
        switch (occupancy.kind) {
        case SeatOccupancy::Kind::Free:
            m_ui->seatStatusValueLabel->setText(QStringLiteral("frei"));
            break;
        case SeatOccupancy::Kind::Guest:
            m_ui->seatStatusValueLabel->setText(QStringLiteral("belegt"));
            break;
        case SeatOccupancy::Kind::Placeholder:
            m_ui->seatStatusValueLabel->setText(QStringLiteral("Platzhalter"));
            break;
        }
        m_ui->assignGuestToSeatButton->setEnabled(occupancy.kind != SeatOccupancy::Kind::Guest);
        m_ui->markPlaceholderButton->setEnabled(occupancy.kind != SeatOccupancy::Kind::Guest);
        m_ui->markPlaceholderButton->setText(occupancy.kind == SeatOccupancy::Kind::Placeholder
                                                 ? QStringLiteral("Notiz ändern …")
                                                 : QStringLiteral("Als Platzhalter markieren …"));
        m_ui->releaseSeatButton->setEnabled(!occupancy.isFree());
        // If a guest sits here, the plan also shows the other seats of that room.
        m_floorPlan->setHighlightedSeats(seatedGuest ? m_event->seatsOfGuest(seatedGuest->id()) : QList<SeatId>());
        m_ui->detailStack->setCurrentWidget(m_ui->seatDetailPage);
        return;
    }

    m_floorPlan->setHighlightedSeats({});
    m_ui->detailStack->setCurrentWidget(m_ui->noSelectionPage);
}

void MainWindow::refreshProgress() {
    const int total = m_event->totalPersons();
    const int placed = m_event->placedPersons();
    if (total == 0) {
        m_ui->placementProgressBar->setRange(0, 100);
        m_ui->placementProgressBar->setValue(0);
        m_ui->placementProgressBar->setFormat(QStringLiteral("Noch keine Gäste geladen"));
    } else {
        m_ui->placementProgressBar->setRange(0, total);
        m_ui->placementProgressBar->setValue(placed);
        m_ui->placementProgressBar->setFormat(QStringLiteral("%v von %m Personen platziert"));
    }
    m_ui->openPersonsLabel->setText(QStringLiteral("%1 Personen offen · %2 Plätze frei")
                                        .arg(total - placed).arg(m_event->freeSeatCount()));
    m_ui->placeholderCountLabel->setText(QStringLiteral("%1 Platzhalter aktiv").arg(m_event->placeholderCount()));
}

void MainWindow::refreshTitle() {
    // Qt replaces "[*]" with an asterisk while there are unsaved changes.
    setWindowTitle(QStringLiteral("%1[*] – TableIO – Mitarbeiteransicht").arg(m_event ? m_event->name() : QString()));
    setWindowModified(m_event && m_event->isModified());
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (!maybeSave()) {
        event->ignore();
        return;
    }
    m_viewer->close();
    event->accept();
}

void MainWindow::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape && m_pendingGuestId != Guest::InvalidId) {
        cancelPendingAssignment();
        return;
    }
    if (event->key() == Qt::Key_Delete && m_floorPlan->isEditMode()) {
        removeEditorSelection();
        return;
    }
    QMainWindow::keyPressEvent(event);
}
