#pragma once

#include "model/Badge.h"

#include <QPixmap>

/**
 * Draws the symbols that can be pinned to guests.
 *
 * The symbols are vector paths instead of image files or emoji: they look the
 * same on Windows and macOS, take any colour and stay sharp on
 * high-resolution displays.
 */
namespace BadgeIcon {

/// Edge length in the guest list and on buttons.
constexpr int Size = 18;

[[nodiscard]] QPixmap pixmap(BadgeSymbol symbol, BadgeColour colour, int size = Size);

/// All symbols of a guest side by side; a null pixmap if there are none.
[[nodiscard]] QPixmap row(const Badges &badges, int size = Size);

} // namespace BadgeIcon
