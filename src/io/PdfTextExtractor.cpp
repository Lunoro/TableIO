#include "PdfTextExtractor.h"

#include <QFile>

#include <poppler/cpp/poppler-document.h>
#include <poppler/cpp/poppler-global.h>
#include <poppler/cpp/poppler-page.h>

#include <algorithm>
#include <memory>
#include <vector>

namespace {

struct Word {
    QString text;
    double left = 0;
    double centerY = 0;
    double height = 0;
};

QString toQString(const poppler::ustring &text) {
    const poppler::byte_array utf8 = text.to_utf8();
    return QString::fromUtf8(utf8.data(), static_cast<qsizetype>(utf8.size()));
}

/// Joins words at the same height into lines.
QStringList wordsToLines(std::vector<Word> words) {
    std::sort(words.begin(), words.end(), [](const Word &a, const Word &b) { return a.centerY < b.centerY; });

    QStringList lines;
    std::vector<Word> line;
    const auto flush = [&lines, &line] {
        if (line.empty()) {
            return;
        }
        std::sort(line.begin(), line.end(), [](const Word &a, const Word &b) { return a.left < b.left; });
        QStringList texts;
        for (const Word &word : line) {
            texts.append(word.text);
        }
        lines.append(texts.join(QLatin1Char(' ')));
        line.clear();
    };

    for (const Word &word : words) {
        // Start a new line once the word sits clearly below the first word of the current line.
        if (!line.empty() && word.centerY - line.front().centerY > 0.5 * qMax(word.height, line.front().height)) {
            flush();
        }
        line.push_back(word);
    }
    flush();
    return lines;
}

} // namespace

std::optional<QStringList> PdfTextExtractor::extractLines(const QString &filePath, QString *error) {
    const auto fail = [error](const QString &message) -> std::optional<QStringList> {
        if (error != nullptr) {
            *error = message;
        }
        return std::nullopt;
    };

    // Read the file with Qt and hand Poppler only the bytes: this way paths with
    // umlauts work, which Poppler's own file function cannot open on Windows.
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return fail(QStringLiteral("Die Datei konnte nicht geöffnet werden: %1").arg(file.errorString()));
    }
    const QByteArray bytes = file.readAll(); // must outlive the document

    // Otherwise Poppler prints errors to the console; they are reported through "error" instead.
    poppler::set_debug_error_function([](const std::string &, void *) {}, nullptr);

    const std::unique_ptr<poppler::document> document(
        poppler::document::load_from_raw_data(bytes.constData(), static_cast<int>(bytes.size())));
    if (!document) {
        return fail(QStringLiteral("Die Datei ist keine lesbare PDF-Datei."));
    }
    if (document->is_locked()) {
        return fail(QStringLiteral("Die PDF-Datei ist passwortgeschützt."));
    }

    QStringList lines;
    for (int pageIndex = 0; pageIndex < document->pages(); ++pageIndex) {
        const std::unique_ptr<poppler::page> page(document->create_page(pageIndex));
        if (!page) {
            continue;
        }
        std::vector<Word> words;
        for (const poppler::text_box &box : page->text_list()) {
            const poppler::rectf bounds = box.bbox();
            words.push_back(Word{toQString(box.text()), bounds.left(),
                                 bounds.top() + bounds.height() / 2.0, bounds.height()});
        }
        lines.append(wordsToLines(std::move(words)));
    }
    return lines;
}
