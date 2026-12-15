#include "ImportDialog.h"

#include "ImportPreviewModel.h"
#include "SelectedRowDelegate.h"
#include "io/InhouseListParser.h"
#include "ui_importdialog.h"

#include <QDir>
#include <QFileDialog>
#include <QHeaderView>
#include <QSettings>

ImportDialog::ImportDialog(QWidget *parent)
    : QDialog(parent), m_ui(std::make_unique<Ui::ImportDialog>()), m_model(new ImportPreviewModel(this)) {
    m_ui->setupUi(this);
    resize(820, 600);
    m_defaultHint = m_ui->previewHintLabel->text();

    m_ui->previewTableView->setModel(m_model);
    m_ui->previewTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_ui->previewTableView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_ui->previewTableView->setItemDelegate(new SelectedRowDelegate(m_ui->previewTableView));
    m_ui->previewTableView->verticalHeader()->hide();
    m_ui->previewTableView->horizontalHeader()->setStretchLastSection(true);

    connect(m_ui->browseButton, &QPushButton::clicked, this, &ImportDialog::browse);
    connect(m_ui->addRowButton, &QPushButton::clicked, this, [this] {
        const int row = m_model->addEmptyRow();
        const QModelIndex cell = m_model->index(row, ImportPreviewModel::RoomColumn);
        m_ui->previewTableView->setCurrentIndex(cell);
        m_ui->previewTableView->scrollTo(cell);
        m_ui->previewTableView->edit(cell);
    });
    connect(m_ui->removeRowButton, &QPushButton::clicked, this, [this] {
        m_model->removeRowAt(m_ui->previewTableView->currentIndex().row());
    });
    connect(m_model, &ImportPreviewModel::summaryChanged, this, &ImportDialog::updateSummary);
    updateSummary();
}

ImportDialog::~ImportDialog() = default;

bool ImportDialog::loadFile(const QString &filePath) {
    m_ui->filePathEdit->setText(QDir::toNativeSeparators(filePath));

    QString error;
    const std::optional<InhouseList> list = InhouseListParser::parseFile(filePath, &error);
    if (!list) {
        m_model->setEntries({});
        m_ui->previewHintLabel->setStyleSheet(QStringLiteral("color: #c00000;"));
        m_ui->previewHintLabel->setText(error);
        return false;
    }

    m_model->setEntries(list->entries);
    m_ui->previewTableView->resizeColumnsToContents();

    // The parser's warnings appear right above the table, where they get checked.
    if (list->warnings.isEmpty()) {
        QString hint = m_defaultHint;
        if (list->inHouseDate.isValid()) {
            hint.prepend(QStringLiteral("Liste „Im Haus“ vom %1. ")
                             .arg(list->inHouseDate.toString(QStringLiteral("dd.MM.yyyy"))));
        }
        m_ui->previewHintLabel->setStyleSheet(QStringLiteral("color: #595959;"));
        m_ui->previewHintLabel->setText(hint);
    } else {
        m_ui->previewHintLabel->setStyleSheet(QStringLiteral("color: #c55a11;"));
        m_ui->previewHintLabel->setText(QStringLiteral("Bitte prüfen: ") + list->warnings.join(QLatin1Char(' ')));
    }
    return true;
}

QList<Guest> ImportDialog::guests() const {
    return m_model->includedGuests();
}

bool ImportDialog::updateExisting() const {
    return m_ui->replaceExistingCheckBox->isChecked();
}

void ImportDialog::browse() {
    QSettings settings;
    const QString lastDirectory = settings.value(QStringLiteral("import/lastDirectory"), QDir::homePath()).toString();
    const QString filePath = QFileDialog::getOpenFileName(this, QStringLiteral("Protel-Liste auswählen"),
                                                          lastDirectory, QStringLiteral("PDF-Dateien (*.pdf)"));
    if (filePath.isEmpty()) {
        return;
    }
    settings.setValue(QStringLiteral("import/lastDirectory"), QFileInfo(filePath).absolutePath());
    loadFile(filePath);
}

void ImportDialog::updateSummary() {
    const int errors = m_model->errorCount();
    m_ui->summaryLabel->setText(QStringLiteral("%1 Datensätze erkannt · %2 werden übernommen (%3 Personen) · %4 mit Fehlern")
                                    .arg(m_model->rowCount())
                                    .arg(m_model->includedCount())
                                    .arg(m_model->includedPersonCount())
                                    .arg(errors));
    // Importing is only possible once every ticked row is fine.
    m_ui->importButton->setEnabled(m_model->includedCount() > 0 && errors == 0);
}
