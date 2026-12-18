#pragma once

#include "model/Badge.h"

#include <QMap>
#include <QMenu>

#include <utility>

class QToolButton;

/**
 * Menu for pinning symbols to a guest, modelled on the tags in the context menu
 * of the macOS Finder.
 *
 * It offers every symbol in every colour. One click pins the symbol and closes
 * the menu, a click on a pinned symbol (framed) takes it off again. A guest has
 * each symbol only once, so another colour replaces the previous one.
 *
 * Like the dialogs this menu does not change the event: it only reports the new
 * selection. More actions can be added below the symbols.
 *
 * Meant for context menus and buttons, not for the menu bar: on macOS that one
 * is native and only shows widgets with limitations.
 */
class BadgeMenu : public QMenu {
    Q_OBJECT

public:
    explicit BadgeMenu(QWidget *parent = nullptr, bool close_after_set = true);

    [[nodiscard]] const Badges &badges() const { return m_badges; }
    void setBadges(const Badges &badges);

signals:
    /// The user pinned a symbol, changed its colour or took it off.
    void badgesChanged(const Badges &badges);

private:
    void toggle(BadgeSymbol symbol, BadgeColour colour, bool close_after_set);

    Badges m_badges;
    QMap<std::pair<BadgeSymbol, BadgeColour>, QToolButton *> m_buttons;
};
