#include "BadgeButton.h"

#include "BadgeIcon.h"
#include "BadgeMenu.h"

BadgeButton::BadgeButton(QWidget *parent) : QPushButton(parent), m_menu(new BadgeMenu(this, false)) {
    setMenu(m_menu); // a click on the button opens it
    connect(m_menu, &BadgeMenu::badgesChanged, this, [this](const Badges &badges) {
        setBadges(badges);
        emit badgesChanged(badges);
    });
    setBadges({});
}

const Badges &BadgeButton::badges() const {
    return m_menu->badges();
}

void BadgeButton::setBadges(const Badges &badges) {
    m_menu->setBadges(badges);
    setText(badges.isEmpty() ? QStringLiteral("Symbol anheften") : QString());
    setToolTip(Badge::text(badges));
    const QPixmap symbols = BadgeIcon::row(badges);
    setIcon(symbols);
    if (!symbols.isNull()) {
        setIconSize(symbols.deviceIndependentSize().toSize()); // as wide as the row of symbols
    }
}
