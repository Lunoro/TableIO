#pragma once

#include <QString>
#include <QStringList>

#include <optional>

/**
 * Reads the text of a PDF file line by line (using Poppler).
 *
 * Lines are rebuilt from the positions of the single words: words at the same
 * height form a line, sorted from left to right. For tables this is more
 * reliable than the flowing text Poppler produces.
 *
 * This class is the only place in the project that knows Poppler.
 */
class PdfTextExtractor {
public:
    /// All lines of all pages from top to bottom; std::nullopt on failure.
    static std::optional<QStringList> extractLines(const QString &filePath, QString *error = nullptr);
};
