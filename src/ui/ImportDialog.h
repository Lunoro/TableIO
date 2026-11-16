#pragma once

#include "model/Guest.h"

#include <QDialog>

#include <memory>

class ImportPreviewModel;

namespace Ui {
class ImportDialog;
}

/**
 * Dialog "Protel-Liste importieren": pick the file, check the preview, take it over.
 *
 * The dialog only reads and displays. After exec() the caller fetches the
 * guests via guests() and passes them to Event::mergeGuests.
 */
class ImportDialog : public QDialog {
    Q_OBJECT

public:
    explicit ImportDialog(QWidget *parent = nullptr);
    ~ImportDialog() override;

    /// Reads a PDF file into the preview. On failure the preview stays empty.
    bool loadFile(const QString &filePath);

    /// The guests ticked for import.
    [[nodiscard]] QList<Guest> guests() const;
    /// Should existing guests with the same room number be updated?
    [[nodiscard]] bool updateExisting() const;

    [[nodiscard]] ImportPreviewModel *previewModel() const { return m_model; }

private:
    void browse();
    void updateSummary();

    std::unique_ptr<Ui::ImportDialog> m_ui;
    ImportPreviewModel *m_model;
    QString m_defaultHint;
};
