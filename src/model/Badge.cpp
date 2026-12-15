#include "Badge.h"

#include <QStringList>

namespace {

struct Names {
    QString key;  ///< identifier in the event file
    QString text; ///< German name for the user
};

// A new symbol needs an entry here, a drawing in ui/BadgeIcon.cpp and a new
// format version in io/EventStorage.cpp (older programs do not know it).
const QMap<BadgeSymbol, Names> &symbolNames() {
    static const QMap<BadgeSymbol, Names> names = {
        {BadgeSymbol::Star, {QStringLiteral("star"), QStringLiteral("Stern")}},
        {BadgeSymbol::Heart, {QStringLiteral("heart"), QStringLiteral("Herz")}},
        {BadgeSymbol::Flag, {QStringLiteral("flag"), QStringLiteral("Flagge")}},
        {BadgeSymbol::Dot, {QStringLiteral("dot"), QStringLiteral("Punkt")}},
        {BadgeSymbol::Attention, {QStringLiteral("attention"), QStringLiteral("Achtung")}},
        {BadgeSymbol::Leaf, {QStringLiteral("leaf"), QStringLiteral("Blatt")}},
        {BadgeSymbol::Cake, {QStringLiteral("cake"), QStringLiteral("Torte")}},
        {BadgeSymbol::Pram, {QStringLiteral("pram"), QStringLiteral("Kinderwagen")}},
        {BadgeSymbol::Wheelchair, {QStringLiteral("wheelchair"), QStringLiteral("Rollstuhl")}},
        {BadgeSymbol::Paw, {QStringLiteral("paw"), QStringLiteral("Pfote")}},
    };
    return names;
}

const QMap<BadgeColour, Names> &colourNames() {
    static const QMap<BadgeColour, Names> names = {
        {BadgeColour::Red, {QStringLiteral("red"), QStringLiteral("rot")}},
        {BadgeColour::Orange, {QStringLiteral("orange"), QStringLiteral("orange")}},
        {BadgeColour::Yellow, {QStringLiteral("yellow"), QStringLiteral("gelb")}},
        {BadgeColour::Green, {QStringLiteral("green"), QStringLiteral("grün")}},
        {BadgeColour::Blue, {QStringLiteral("blue"), QStringLiteral("blau")}},
        {BadgeColour::Purple, {QStringLiteral("purple"), QStringLiteral("lila")}},
        {BadgeColour::Grey, {QStringLiteral("grey"), QStringLiteral("grau")}},
    };
    return names;
}

} // namespace

QList<BadgeSymbol> Badge::symbols() {
    return symbolNames().keys();
}

QList<BadgeColour> Badge::colours() {
    return colourNames().keys();
}

QString Badge::key(BadgeSymbol symbol) {
    return symbolNames().value(symbol).key;
}

QString Badge::key(BadgeColour colour) {
    return colourNames().value(colour).key;
}

std::optional<BadgeColour> Badge::colourFromKey(const QString &key) {
    for (auto it = colourNames().cbegin(); it != colourNames().cend(); ++it) {
        if (it->key == key) {
            return it.key();
        }
    }
    return std::nullopt;
}

QString Badge::text(const Badges &badges) {
    QStringList texts;
    for (auto it = badges.cbegin(); it != badges.cend(); ++it) {
        texts.append(QStringLiteral("%1 (%2)").arg(symbolNames().value(it.key()).text,
                                                   colourNames().value(it.value()).text));
    }
    return texts.join(QStringLiteral(", "));
}
