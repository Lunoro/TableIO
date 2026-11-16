#include "TestFramework.h"

#include <QApplication>
#include <QStandardPaths>

#include <cstdio>
#include <cstring>

/// Runs every registered test. Optional argument: part of a test name as a filter.
int main(int argc, char *argv[]) {
    // Always send Qt's messages to the console, even when the output is redirected.
    qputenv("QT_FORCE_STDERR_LOGGING", "1");
    QApplication app(argc, argv); // the UI tests need a QApplication
    QApplication::setOrganizationName(QStringLiteral("TableIO"));
    QApplication::setApplicationName(QStringLiteral("TableIO-Tests"));
    QStandardPaths::setTestModeEnabled(true); // keep away from the real application's settings

    const char *filter = argc > 1 ? argv[1] : "";
    int executed = 0;
    int failedTests = 0;

    for (const testing::TestCase &test : testing::registry()) {
        if (std::strstr(test.name, filter) == nullptr) {
            continue;
        }
        const int failuresBefore = testing::failureCount();
        test.body();
        const bool passed = testing::failureCount() == failuresBefore;
        std::fprintf(stderr, "%s  %s\n", passed ? "[ ok ]" : "[FAIL]", test.name);
        ++executed;
        failedTests += passed ? 0 : 1;
    }

    std::fprintf(stderr, "\n%d tests, %d failed\n", executed, failedTests);
    return failedTests == 0 ? 0 : 1;
}
