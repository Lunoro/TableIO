#pragma once

#include "model/Badge.h"

#include <QPushButton>

class BadgeMenu;

/**
 * Button that shows the symbols of a guest; a click opens the BadgeMenu to
 * change them. Used in the guest details and in GuestDialog.
 */
class BadgeButton : public QPushButton {
    Q_OBJECT

public:
    explicit BadgeButton(QWidget *parent = nullptr);

    [[nodiscard]] const Badges &badges() const;
    void setBadges(const Badges &badges);

signals:
    /// Only emitted when the user changes the symbols, not by setBadges().
    void badgesChanged(const Badges &badges);

private:
    BadgeMenu *m_menu;
};
