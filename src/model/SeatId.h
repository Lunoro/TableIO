#pragma once

#include <QHashFunctions>
#include <QString>

#include <compare>

/// Unique address of a seat: table number plus the seat number shown at that table.
struct SeatId {
    int table = 0;
    int seat = 0;

    [[nodiscard]] bool isValid() const { return table > 0 && seat > 0; }

    /// Short form for lists and exports, e.g. "203/4".
    [[nodiscard]] QString toString() const { return QStringLiteral("%1/%2").arg(table).arg(seat); }

    friend auto operator<=>(const SeatId &, const SeatId &) = default;
};

inline size_t qHash(const SeatId &id, size_t seed = 0) {
    return qHashMulti(seed, id.table, id.seat);
}
