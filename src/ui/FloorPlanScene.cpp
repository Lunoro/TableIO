#include "FloorPlanScene.h"

#include "FloorPlanItems.h"

#include <QCursor>
#include <QGraphicsSceneContextMenuEvent>
#include <QTimer>

FloorPlanScene::FloorPlanScene(Mode mode, QObject *parent) : QGraphicsScene(parent), m_mode(mode) {
    setBackgroundBrush(Qt::white);
    rebuild();
}

void FloorPlanScene::setEvent(Event *event) {
    if (m_event) {
        m_event->disconnect(this);
    }
    m_event = event;
    if (m_event) {
        connect(m_event, &Event::seatChanged, this, &FloorPlanScene::refreshSeat);
        connect(m_event, &Event::floorPlanChanged, this, &FloorPlanScene::rebuild);
        // Names in the tooltips change when guests are edited.
        connect(m_event, &Event::guestsChanged, this, &FloorPlanScene::refreshAll);
    }
    m_selectedSeat = {};
    m_highlightedSeats.clear();
    rebuild();
}

void FloorPlanScene::setEditMode(bool enabled) {
    if (m_mode != Mode::Staff || m_editMode == enabled) {
        return;
    }
    m_editMode = enabled;
    clearSelection();
    applyInteractionFlags();
}

void FloorPlanScene::rebuild() {
    // Keep the editor selection across the rebuild (e.g. after dragging a table).
    const int selectedTableNumber = selectedTable();
    const SeatId selectedChair = selectedEditorSeat();
    const int selectedAreaIndex = selectedArea();

    clear(); // deletes all items
    m_seatItems.clear();
    m_tableItems.clear();
    m_areaItems.clear();

    const FloorPlan plan = m_event ? m_event->floorPlan() : FloorPlan();
    setSceneRect(QRectF(QPointF(0, 0), plan.size()));

    for (int index = 0; index < plan.areas().size(); ++index) {
        auto *areaItem = new AreaItem(plan.areas().at(index), index);
        areaItem->setZValue(index * 0.001); // keep the drawing order of the list
        addItem(areaItem);
        m_areaItems.append(areaItem);
    }
    auto *legend = new LegendItem(m_mode == Mode::Staff);
    legend->setPos(plan.size().width() - 420, 58);
    addItem(legend);

    for (const Table &table : plan.tables()) {
        auto *tableItem = new TableItem(table);
        addItem(tableItem);
        m_tableItems.insert(table.number(), tableItem);
        for (const Seat &seat : table.seats()) {
            const SeatId id{table.number(), seat.number};
            auto *seatItem = new SeatItem(id, table.shape() == TableShape::Round, tableItem);
            seatItem->setPos(seat.position - table.bounds().topLeft()); // relative to the table
            m_seatItems.insert(id, seatItem);
        }
    }

    applyInteractionFlags();
    refreshAll();
    if (selectedTableNumber > 0) {
        selectTableInEditor(selectedTableNumber);
    } else if (selectedChair.isValid()) {
        selectSeatInEditor(selectedChair);
    } else if (selectedAreaIndex >= 0) {
        selectAreaInEditor(selectedAreaIndex);
    }
}

void FloorPlanScene::applyInteractionFlags() {
    const bool staff = m_mode == Mode::Staff;
    const QGraphicsItem::GraphicsItemFlags editFlags = QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable;

    for (TableItem *table : std::as_const(m_tableItems)) {
        table->setFlags(m_editMode ? editFlags : QGraphicsItem::GraphicsItemFlags());
        table->setAcceptedMouseButtons(m_editMode ? Qt::LeftButton | Qt::RightButton : Qt::NoButton);
        table->setCursor(QCursor(m_editMode ? Qt::OpenHandCursor : Qt::ArrowCursor));
    }
    for (SeatItem *seat : std::as_const(m_seatItems)) {
        seat->setFlags(m_editMode ? editFlags : QGraphicsItem::GraphicsItemFlags());
        seat->setAcceptedMouseButtons(staff ? Qt::LeftButton | Qt::RightButton : Qt::NoButton);
        seat->setCursor(QCursor(m_editMode ? Qt::OpenHandCursor : (staff ? Qt::PointingHandCursor : Qt::ArrowCursor)));
    }
    // Background areas only react inside the editor; otherwise clicks fall through.
    for (AreaItem *area : std::as_const(m_areaItems)) {
        area->setFlags(m_editMode ? editFlags : QGraphicsItem::GraphicsItemFlags());
        area->setAcceptedMouseButtons(m_editMode ? Qt::LeftButton | Qt::RightButton : Qt::NoButton);
    }
}

void FloorPlanScene::setSelectedSeat(SeatId seat) {
    const SeatId previous = m_selectedSeat;
    m_selectedSeat = seat;
    refreshMarker(previous);
    refreshMarker(seat);
}

void FloorPlanScene::setHighlightedSeats(const QList<SeatId> &seats) {
    const QSet<SeatId> previous = m_highlightedSeats;
    m_highlightedSeats = QSet<SeatId>(seats.begin(), seats.end());
    for (const SeatId seat : previous) {
        refreshMarker(seat);
    }
    for (const SeatId seat : std::as_const(m_highlightedSeats)) {
        refreshMarker(seat);
    }
}

QString FloorPlanScene::displayedState(SeatId seat) const {
    const SeatItem *item = m_seatItems.value(seat);
    return item ? item->state() : QString();
}

int FloorPlanScene::selectedTable() const {
    for (QGraphicsItem *item : selectedItems()) {
        if (item->type() == TableItem::Type) {
            return static_cast<TableItem *>(item)->number();
        }
    }
    return 0;
}

SeatId FloorPlanScene::selectedEditorSeat() const {
    for (QGraphicsItem *item : selectedItems()) {
        if (item->type() == SeatItem::Type) {
            return static_cast<SeatItem *>(item)->id();
        }
    }
    return {};
}

void FloorPlanScene::selectTableInEditor(int number) {
    clearSelection();
    if (TableItem *item = m_tableItems.value(number); item != nullptr && m_editMode) {
        item->setSelected(true);
    }
}

void FloorPlanScene::selectSeatInEditor(SeatId seat) {
    clearSelection();
    if (SeatItem *item = m_seatItems.value(seat); item != nullptr && m_editMode) {
        item->setSelected(true);
    }
}

int FloorPlanScene::selectedArea() const {
    for (QGraphicsItem *item : selectedItems()) {
        if (item->type() == AreaItem::Type) {
            return static_cast<AreaItem *>(item)->index();
        }
    }
    return -1;
}

void FloorPlanScene::selectAreaInEditor(int index) {
    clearSelection();
    if (index >= 0 && index < m_areaItems.size() && m_editMode) {
        m_areaItems.at(index)->setSelected(true);
    }
}

void FloorPlanScene::notifyAreaDoubleClicked(int index) {
    if (m_editMode) {
        emit areaDoubleClicked(index);
    }
}

void FloorPlanScene::notifySeatClicked(SeatId seat) {
    if (!m_editMode && m_mode == Mode::Staff) {
        emit seatClicked(seat);
    }
}

void FloorPlanScene::notifySeatDoubleClicked(SeatId seat) {
    if (m_mode == Mode::Staff) {
        emit seatDoubleClicked(seat);
    }
}

void FloorPlanScene::notifyTableDoubleClicked(int number) {
    if (m_editMode) {
        emit tableDoubleClicked(number);
    }
}

void FloorPlanScene::commitMoves() {
    // The items are still inside their mouse handler, and writing to the event
    // rebuilds the scene - so apply the moves once the handler has returned.
    if (m_commitPending) {
        return;
    }
    m_commitPending = true;
    QTimer::singleShot(0, this, [this] {
        m_commitPending = false;
        if (!m_event) {
            return;
        }
        // Collect first: every write below rebuilds the scene and deletes the items.
        QList<QPair<int, QPointF>> tableMoves;
        QList<QPair<SeatId, QPointF>> seatMoves;
        const FloorPlan &plan = m_event->floorPlan();
        for (TableItem *item : std::as_const(m_tableItems)) {
            const Table *table = plan.table(item->number());
            if (table == nullptr) {
                continue;
            }
            const QPointF delta = item->pos() - table->bounds().topLeft();
            if (!delta.isNull()) {
                tableMoves.append({table->number(), delta});
            }
            for (const Seat &seat : table->seats()) {
                const SeatItem *seatItem = m_seatItems.value(SeatId{table->number(), seat.number});
                const QPointF relative = seat.position - table->bounds().topLeft();
                if (seatItem != nullptr && seatItem->pos() != relative) {
                    // The chair itself was dragged: its new absolute position is table + offset.
                    seatMoves.append({seatItem->id(), item->pos() + seatItem->pos()});
                }
            }
        }
        // Areas: dragged (position) or resized (size)
        QList<QPair<int, QRectF>> areaChanges;
        for (AreaItem *item : std::as_const(m_areaItems)) {
            const QRectF bounds(item->pos(), item->size());
            if (item->index() < plan.areas().size() && plan.areas().at(item->index()).bounds != bounds) {
                areaChanges.append({item->index(), bounds});
            }
        }
        for (const auto &[index, bounds] : areaChanges) {
            m_event->setAreaBounds(index, bounds);
        }
        // Tables first, so the absolute chair positions above are applied last.
        for (const auto &[number, delta] : tableMoves) {
            m_event->moveTable(number, delta);
        }
        for (const auto &[seat, position] : seatMoves) {
            m_event->moveSeat(seat, position);
        }
    });
}

void FloorPlanScene::contextMenuEvent(QGraphicsSceneContextMenuEvent *event) {
    if (!m_editMode) {
        QGraphicsScene::contextMenuEvent(event);
        return;
    }
    clearSelection();
    for (QGraphicsItem *item : items(event->scenePos())) {
        // items() is sorted from top to bottom: a chair wins over its table, a table over the room.
        if (item->type() == SeatItem::Type || item->type() == TableItem::Type || item->type() == AreaItem::Type) {
            item->setSelected(true);
            break;
        }
    }
    emit editorContextMenuRequested(event->screenPos());
    event->accept();
}

void FloorPlanScene::refreshAll() {
    for (auto it = m_seatItems.cbegin(); it != m_seatItems.cend(); ++it) {
        refreshSeat(it.key());
    }
}

void FloorPlanScene::refreshSeat(SeatId seat) {
    SeatItem *item = m_seatItems.value(seat);
    if (item == nullptr) {
        return;
    }
    const SeatOccupancy occupancy = m_event ? m_event->occupancy(seat) : SeatOccupancy{};

    QString state = QStringLiteral("free");
    QString detail = QStringLiteral("frei");
    if (occupancy.kind == SeatOccupancy::Kind::Guest) {
        state = QStringLiteral("taken");
        const Guest *guest = m_event->guest(occupancy.guestId);
        detail = guest ? guest->summary() : QStringLiteral("belegt");
    } else if (occupancy.kind == SeatOccupancy::Kind::Placeholder) {
        // Guests never see placeholders - a blocked seat is simply not available to them.
        state = m_mode == Mode::Public ? QStringLiteral("taken") : QStringLiteral("placeholder");
        detail = occupancy.note.isEmpty() ? QStringLiteral("Platzhalter")
                                          : QStringLiteral("Platzhalter: %1").arg(occupancy.note);
    }
    item->setState(state);

    // Neither names nor notes may appear in the TV view.
    item->setToolTip(m_mode == Mode::Staff
                         ? QStringLiteral("Tisch %1 / Platz %2 – %3").arg(seat.table).arg(seat.seat).arg(detail)
                         : QString());
    refreshMarker(seat);
    refreshTable(seat.table);
}

void FloorPlanScene::refreshTable(int number) {
    TableItem *item = m_tableItems.value(number);
    const Table *table = m_event ? m_event->floorPlan().table(number) : nullptr;
    if (item == nullptr || table == nullptr) {
        return;
    }
    // A table counts as full when no seat is free any more.
    bool full = table->seatCount() > 0;
    for (const Seat &seat : table->seats()) {
        if (m_event->occupancy(SeatId{number, seat.number}).isFree()) {
            full = false;
            break;
        }
    }
    item->setFull(full);
}

void FloorPlanScene::refreshMarker(SeatId seat) {
    SeatItem *item = m_seatItems.value(seat);
    if (item == nullptr) {
        return;
    }
    QString marker;
    if (m_mode == Mode::Staff) {
        if (seat == m_selectedSeat) {
            marker = QStringLiteral("selected");
        } else if (m_highlightedSeats.contains(seat)) {
            marker = QStringLiteral("highlighted");
        }
    }
    item->setMarker(marker);
}
