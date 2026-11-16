#pragma once

#include "model/Guest.h"

#include <QDialog>

#include <memory>

class Event;

namespace Ui {
class GuestDialog;
}

/**
 * Dialog for adding and editing a guest.
 *
 * The dialog does not change the event itself: it only validates the input
 * and returns a complete record via guest(), which the caller passes on to
 * Event::addGuest or Event::updateGuest.
 */
class GuestDialog : public QDialog {
    Q_OBJECT

public:
    /// @p event provides the existing groups and is used to reject duplicate rooms.
    explicit GuestDialog(const Event &event, QWidget *parent = nullptr);
    ~GuestDialog() override;

    /// Fills the fields with an existing guest (edit instead of add).
    void setGuest(const Guest &guest);

    /// The guest as entered in the fields. The id of an edited guest is kept.
    [[nodiscard]] Guest guest() const;

    /// Only closes the dialog if the input is valid; otherwise a hint is shown.
    void accept() override;

private:
    [[nodiscard]] QString validate() const;

    std::unique_ptr<Ui::GuestDialog> m_ui;
    const Event &m_event;
    Guest m_original; // holds the id when editing
};
