#pragma once

// A deliberately tiny test framework - no extra dependency.
//
//   TEST(event_assigns_seat) {
//       CHECK(condition);
//       CHECK_EQ(actual, expected);
//   }
//
// Every TEST registers itself; tests/main.cpp runs them all. A failing CHECK
// does not abort the test - it is counted and printed with file and line.

#include <QDebug>
#include <QString>

#include <functional>
#include <vector>

namespace testing {

struct TestCase {
    const char *name;
    std::function<void()> body;
};

inline std::vector<TestCase> &registry() {
    static std::vector<TestCase> cases;
    return cases;
}

inline int &failureCount() {
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(const char *name, std::function<void()> body) { registry().push_back({name, std::move(body)}); }
};

inline void reportFailure(const char *file, int line, const QString &message) {
    ++failureCount();
    qCritical().noquote() << QStringLiteral("    FAILED %1:%2: %3").arg(QString::fromUtf8(file)).arg(line).arg(message);
}

/// Turns any value into text via QDebug (for the failure message).
template <typename T>
QString describe(const T &value) {
    QString text;
    QDebug(&text).nospace() << value;
    return text;
}

} // namespace testing

#define TEST(name)                                                                  \
    static void test_##name();                                                      \
    static const testing::Registrar registrar_##name(#name, &test_##name);          \
    static void test_##name()

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            testing::reportFailure(__FILE__, __LINE__, QStringLiteral("CHECK(" #condition ")")); \
        }                                                                           \
    } while (false)

// The values are copied on purpose: "actual" may be a reference into a temporary
// (e.g. dialog.guests().first().lastName()) that dies at the end of the line.
#define CHECK_EQ(actual, expected)                                                  \
    do {                                                                            \
        const auto actualValue = (actual);                                          \
        const auto expectedValue = (expected);                                      \
        if (!(actualValue == expectedValue)) {                                      \
            testing::reportFailure(__FILE__, __LINE__,                              \
                QStringLiteral("CHECK_EQ(" #actual ", " #expected "): is %1, expected %2") \
                    .arg(testing::describe(actualValue), testing::describe(expectedValue))); \
        }                                                                           \
    } while (false)
