#include "BadgeMenu.h"

#include "BadgeIcon.h"

#include <QGridLayout>
#include <QToolButton>
#include <QWidgetAction>

BadgeMenu::BadgeMenu(QWidget *parent, bool close_after_set) : QMenu(parent) {
    // One row per symbol, one column per colour
    auto *sheet = new QWidget(this);
    // A look of our own instead of the native one: macOS would draw a bevel around all
    // 70 buttons, and the pinned symbols would hardly stand out.
    sheet->setStyleSheet(QStringLiteral(
        "QToolButton { border: 2px solid transparent; border-radius: 6px; padding: 2px; }"
        "QToolButton:hover { background: palette(midlight); }"
        "QToolButton:checked { background: palette(base); border-color: palette(highlight); }"));
    auto *grid = new QGridLayout(sheet);
    grid->setContentsMargins(6, 4, 6, 4);
    grid->setSpacing(0);
    int row = 0;
    for (const BadgeSymbol symbol : Badge::symbols()) {
        int column = 0;
        for (const BadgeColour colour : Badge::colours()) {
            auto *button = new QToolButton(sheet);
            button->setObjectName(Badge::key(symbol) + QLatin1Char('-') + Badge::key(colour)); // e.g. "star-yellow"
            button->setIcon(BadgeIcon::pixmap(symbol, colour));
            button->setIconSize(QSize(BadgeIcon::Size, BadgeIcon::Size));
            button->setToolTip(Badge::text({{symbol, colour}}));
            button->setCheckable(true);
            connect(button, &QToolButton::clicked, this, [this, symbol, colour, close_after_set] { toggle(symbol, colour, close_after_set); });
            grid->addWidget(button, row, column++);
            m_buttons.insert({symbol, colour}, button);
        }
        ++row;
    }

    // A menu only takes actions; QWidgetAction wraps any widget into one.
    auto *action = new QWidgetAction(this);
    action->setDefaultWidget(sheet);
    addAction(action);
}

void BadgeMenu::setBadges(const Badges &badges) {
    m_badges = badges;
    for (auto it = m_buttons.cbegin(); it != m_buttons.cend(); ++it) {
        const auto &[symbol, colour] = it.key();
        it.value()->setChecked(badges.contains(symbol) && badges.value(symbol) == colour);
    }
}

void BadgeMenu::toggle(BadgeSymbol symbol, BadgeColour colour, bool close_after_set) {
    Badges badges = m_badges;
    if (badges.contains(symbol) && badges.value(symbol) == colour) {
        badges.remove(symbol);
    } else {
        badges.insert(symbol, colour); // replaces the same symbol in another colour
    }
    setBadges(badges);
    if (close_after_set) close();
    emit badgesChanged(badges);
}
