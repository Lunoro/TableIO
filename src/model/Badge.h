#pragma once

#include <QList>
#include <QMap>
#include <QString>

#include <optional>

/// Symbols that can be pinned to a guest. What they stand for is up to the staff,
/// e.g. star = VIP. The order is the one in the guest list and in the menu.
enum class BadgeSymbol { Star, Heart, Flag, Dot, Attention, Leaf, Cake, Pram, Wheelchair, Paw };

/// The seven colours of the tags in the macOS Finder.
enum class BadgeColour { Red, Orange, Yellow, Green, Blue, Purple, Grey };

/**
 * All symbols pinned to one guest.
 *
 * A guest can have several symbols but each one only once: a star in another
 * colour replaces the old star. The map also keeps the symbols in the order of
 * BadgeSymbol, so in the guest list the stars line up below each other.
 */
using Badges = QMap<BadgeSymbol, BadgeColour>;

/// Names of the symbols and colours. How they are drawn lives in ui/BadgeIcon.
namespace Badge {

[[nodiscard]] QList<BadgeSymbol> symbols();
[[nodiscard]] QList<BadgeColour> colours();

/// Identifier in the event file, e.g. "star" or "yellow". Must never change.
[[nodiscard]] QString key(BadgeSymbol symbol);
[[nodiscard]] QString key(BadgeColour colour);
[[nodiscard]] std::optional<BadgeColour> colourFromKey(const QString &key);

/// Text for the user, e.g. "Stern (gelb), Herz (rot)"; empty without symbols.
[[nodiscard]] QString text(const Badges &badges);

} // namespace Badge
