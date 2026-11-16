#pragma once

#include "model/Guest.h"
#include "model/SeatId.h"

#include <QDialog>
#include <QList>

#include <memory>

class Event;
class QStandardItemModel;

namespace Ui {
class SeatDialog;
}

/**
 * Dialog "Platz vergeben" for a single seat.
 *
 * Depending on the seat's occupancy one can search and assign a guest
 * (optionally with neighbouring seats for the room's other persons), block
 * the seat as a placeholder or release it.
 *
 * Like GuestDialog this dialog changes nothing itself. After exec() the
 * caller reads from action() what to do.
 */
class SeatDialog : public QDialog {
    Q_OBJECT

public:
    enum class Action {
        None,
        AssignGuest,    ///< put guestId() on seats()
        SetPlaceholder, ///< block the seat with note()
        Release         ///< release the seat
    };

    SeatDialog(const Event &event, SeatId seat, QWidget *parent = nullptr);
    ~SeatDialog() override;

    /// Preselects a guest in the list (e.g. the one selected in the main window).
    void preselectGuest(Guest::Id guestId);

    [[nodiscard]] Action action() const { return m_action; }
    [[nodiscard]] Guest::Id guestId() const;
    /// The seats the guest gets: the clicked one plus the suggested neighbours, if enabled.
    [[nodiscard]] QList<SeatId> seats() const;
    [[nodiscard]] QString note() const;

    void accept() override;

private:
    void rebuildGuestList();
    void updateSuggestion();
    void updateButtons();
    void releaseSeat();

    std::unique_ptr<Ui::SeatDialog> m_ui;
    const Event &m_event;
    SeatId m_seat;
    QStandardItemModel *m_guestListModel;
    Action m_action = Action::None;
};
