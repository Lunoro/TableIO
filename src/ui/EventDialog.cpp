#include "EventDialog.h"

#include "io/FloorPlanStorage.h"
#include "ui_eventdialog.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QStandardPaths>

namespace {

// Entries of templateComboBox
constexpr int DefaultIndex = 0;
constexpr int CurrentIndex = 1;
constexpr int FileIndex = 2;

} // namespace

EventDialog::EventDialog(QWidget *parent) : QDialog(parent), m_ui(std::make_unique<Ui::EventDialog>()) {
    m_ui->setupUi(this);
    m_ui->eventDateEdit->setDate(defaultDate());
    m_ui->eventNameEdit->setText(defaultName(defaultDate()));
    m_ui->eventNameEdit->selectAll();

    m_ui->templateComboBox->clear();
    m_ui->templateComboBox->addItems({QStringLiteral("Standard-Tischplan"),
                                      QStringLiteral("Tischplan der aktuellen Veranstaltung"),
                                      QStringLiteral("Vorlage aus Datei …")});
    connect(m_ui->templateComboBox, &QComboBox::activated, this, &EventDialog::onTemplateChosen);

    // Without a name the event cannot be created.
    connect(m_ui->eventNameEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_ui->createButton->setEnabled(!text.trimmed().isEmpty());
    });
}

EventDialog::~EventDialog() = default;

QString EventDialog::eventName() const {
    return m_ui->eventNameEdit->text().trimmed();
}

QDate EventDialog::eventDate() const {
    return m_ui->eventDateEdit->date();
}

EventDialog::FloorPlanSource EventDialog::floorPlanSource() const {
    switch (m_ui->templateComboBox->currentIndex()) {
    case CurrentIndex:
        return FloorPlanSource::Current;
    case FileIndex:
        return FloorPlanSource::File;
    default:
        return FloorPlanSource::Default;
    }
}

void EventDialog::selectTemplateFile(const QString &filePath) {
    m_templatePath = filePath;
    m_ui->templateComboBox->setItemText(FileIndex, QStringLiteral("Vorlage: %1").arg(QFileInfo(filePath).fileName()));
    m_ui->templateComboBox->setCurrentIndex(FileIndex);
}

void EventDialog::onTemplateChosen(int index) {
    if (index != FileIndex) {
        return;
    }
    const QString filePath = QFileDialog::getOpenFileName(
        this, QStringLiteral("Tischplan-Vorlage öffnen"),
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), FloorPlanStorage::fileFilter());
    if (filePath.isEmpty()) {
        // Cancelled: fall back to the previous template or the default plan.
        m_ui->templateComboBox->setCurrentIndex(m_templatePath.isEmpty() ? DefaultIndex : FileIndex);
        return;
    }
    selectTemplateFile(filePath);
}

QDate EventDialog::defaultDate() {
    return QDate(QDate::currentDate().year(), 12, 31);
}

QString EventDialog::defaultName(QDate date) {
    return QStringLiteral("Silvester %1").arg(date.year());
}
