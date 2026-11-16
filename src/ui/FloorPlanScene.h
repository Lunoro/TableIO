#pragma once

#include "model/Event.h"
#include "model/SeatId.h"

#include <QGraphicsScene>
#include <QHash>
#include <QPointer>
#include <QSet>

class AreaItem;
class SeatItem;
class TableItem;

/**
 * The floor plan as a graphics scene, built from the event's FloorPlan.
 *
 * Two modes:
 *  - Staff:  clickable, tooltips with guest names, placeholders visible,
 *            optional edit mode for moving, resizing and selecting tables,
 *            chairs and background areas
 *  - Public: TV view for guests - only "free" and "not available",
 *            no names, no notes, no interaction
 *
 * Occupancy changes only recolour the affected seat. Layout changes
 * (Event::floorPlanChanged) rebuild the whole scene.
 */
class FloorPlanScene : public QGraphicsScene {
    Q_OBJECT

public:
    enum class Mode { Staff, Public };

    explicit FloorPlanScene(Mode mode, QObject *parent = nullptr);

    [[nodiscard]] Mode mode() const { return m_mode; }

    /// Connects the plan to an event (nullptr disconnects it).
    void setEvent(Event *event);
    [[nodiscard]] Event *event() const { return m_event; }

    /// In edit mode tables and chairs can be selected and dragged; seat clicks are not reported.
    void setEditMode(bool enabled);
    [[nodiscard]] bool isEditMode() const { return m_editMode; }

    /// Marks a seat as selected (black frame); an invalid id clears the selection.
    void setSelectedSeat(SeatId seat);
    [[nodiscard]] SeatId selectedSeat() const { return m_selectedSeat; }

    /// Highlights seats (blue frame), e.g. all seats of the selected guest.
    void setHighlightedSeats(const QList<SeatId> &seats);

    /// The state a seat is drawn with: "free", "taken" or "placeholder" (empty if unknown).
    [[nodiscard]] QString displayedState(SeatId seat) const;

    [[nodiscard]] SeatItem *seatItem(SeatId seat) const { return m_seatItems.value(seat); }
    [[nodiscard]] TableItem *tableItem(int number) const { return m_tableItems.value(number); }

    // Selection inside the editor
    /// Number of the selected table, 0 if none.
    [[nodiscard]] int selectedTable() const;
    /// The selected chair, invalid if none.
    [[nodiscard]] SeatId selectedEditorSeat() const;
    /// Index of the selected background area (see FloorPlan::areas()), -1 if none.
    [[nodiscard]] int selectedArea() const;
    void selectTableInEditor(int number);
    void selectSeatInEditor(SeatId seat);
    void selectAreaInEditor(int index);
    [[nodiscard]] const QList<AreaItem *> &areaItems() const { return m_areaItems; }

    // Called by the items
    void notifySeatClicked(SeatId seat);
    void notifySeatDoubleClicked(SeatId seat);
    void notifyTableDoubleClicked(int number);
    void notifyAreaDoubleClicked(int index);
    /// Writes dragged tables and chairs back to the event (after the mouse event is done).
    void commitMoves();

signals:
    void seatClicked(SeatId seat);
    void seatDoubleClicked(SeatId seat);
    void tableDoubleClicked(int number);
    void areaDoubleClicked(int index);
    /// Right click in edit mode; the item under the mouse is selected beforehand.
    void editorContextMenuRequested(const QPoint &screenPos);

protected:
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override;

private:
    void rebuild();
    void applyInteractionFlags();
    void refreshAll();
    void refreshSeat(SeatId seat);
    void refreshTable(int number);
    void refreshMarker(SeatId seat);

    Mode m_mode;
    QPointer<Event> m_event;
    bool m_editMode = false;
    QHash<SeatId, SeatItem *> m_seatItems;
    QHash<int, TableItem *> m_tableItems;
    QList<AreaItem *> m_areaItems; // same order as FloorPlan::areas()
    SeatId m_selectedSeat;
    QSet<SeatId> m_highlightedSeats;
    bool m_commitPending = false;
};
