#include "Guest.h"

Guest::Guest(int roomNumber, const QString &lastName, const QString &firstName, int personCount)
    : m_roomNumber(roomNumber),
      m_lastName(lastName.trimmed()),
      m_firstName(firstName.trimmed()),
      m_personCount(qMax(1, personCount)) {
}

QString Guest::roomLabel() const {
    if (m_roomNumber <= 0) {
        return QStringLiteral("–");
    }
    return QStringLiteral("%1").arg(m_roomNumber, 3, 10, QLatin1Char('0'));
}

QString Guest::fullName() const {
    if (m_firstName.isEmpty()) {
        return m_lastName;
    }
    if (m_lastName.isEmpty()) {
        return m_firstName;
    }
    return m_lastName + QStringLiteral(", ") + m_firstName;
}

QString Guest::nameCardText() const {
    if (!m_displayName.isEmpty()) {
        return m_displayName;
    }
    return (m_firstName + QLatin1Char(' ') + m_lastName).trimmed();
}

QString Guest::summary() const {
    if (m_roomNumber <= 0) {
        return fullName();
    }
    return QStringLiteral("Zimmer %1 – %2").arg(roomLabel(), fullName());
}

bool Guest::matches(const QString &searchText) const {
    const QString needle = searchText.trimmed();
    if (needle.isEmpty()) {
        return true;
    }
    const auto contains = [&needle](const QString &text) {
        return text.contains(needle, Qt::CaseInsensitive);
    };
    return contains(m_lastName) || contains(m_firstName) || contains(fullName())
           || contains(nameCardText()) || contains(m_group) || contains(roomLabel());
}
