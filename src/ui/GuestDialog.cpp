#include "GuestDialog.h"

#include "model/Event.h"
#include "ui_guestdialog.h"

GuestDialog::GuestDialog(const Event &event, QWidget *parent)
    : QDialog(parent), m_ui(std::make_unique<Ui::GuestDialog>()), m_event(event) {
    m_ui->setupUi(this);
    setWindowTitle(QStringLiteral("Gast anlegen"));
    m_ui->roomGroupComboBox->addItems(m_event.groups());
    m_ui->roomGroupComboBox->setCurrentText(QString());
    m_ui->validationLabel->clear();
    m_ui->lastNameEdit->setFocus();
}

GuestDialog::~GuestDialog() = default;

void GuestDialog::setGuest(const Guest &guest) {
    m_original = guest;
    setWindowTitle(QStringLiteral("Gast bearbeiten"));
    m_ui->roomNumberSpinBox->setValue(guest.roomNumber());
    m_ui->lastNameEdit->setText(guest.lastName());
    m_ui->firstNameEdit->setText(guest.firstName());
    m_ui->personCountSpinBox->setValue(guest.personCount());
    m_ui->displayNameEdit->setText(guest.displayName());
    m_ui->roomGroupComboBox->setCurrentText(guest.group());
    m_ui->badgeButton->setBadges(guest.badges());

    // Index 0 is "– bitte wählen –" and stands for "no state".
    const int stateIndex = guest.state().isEmpty() ? 0 : m_ui->stateComboBox->findText(guest.state());
    m_ui->stateComboBox->setCurrentIndex(qMax(0, stateIndex));
}

Guest GuestDialog::guest() const {
    Guest result = m_original;
    result.setRoomNumber(m_ui->roomNumberSpinBox->value());
    result.setLastName(m_ui->lastNameEdit->text());
    result.setFirstName(m_ui->firstNameEdit->text());
    result.setPersonCount(m_ui->personCountSpinBox->value());
    result.setState(m_ui->stateComboBox->currentIndex() > 0 ? m_ui->stateComboBox->currentText() : QString());
    result.setDisplayName(m_ui->displayNameEdit->text());
    result.setGroup(m_ui->roomGroupComboBox->currentText());
    result.setBadges(m_ui->badgeButton->badges());
    return result;
}

void GuestDialog::accept() {
    const QString problem = validate();
    if (!problem.isEmpty()) {
        m_ui->validationLabel->setText(problem);
        return;
    }
    QDialog::accept();
}

QString GuestDialog::validate() const {
    if (m_ui->lastNameEdit->text().trimmed().isEmpty()) {
        return QStringLiteral("Bitte einen Nachnamen eingeben.");
    }
    // A room number may only occur once - otherwise imports would be ambiguous.
    const Guest *sameRoom = m_event.guestByRoom(m_ui->roomNumberSpinBox->value());
    if (sameRoom != nullptr && sameRoom->id() != m_original.id()) {
        return QStringLiteral("Zimmer %1 ist bereits vergeben (%2).").arg(sameRoom->roomLabel(), sameRoom->fullName());
    }
    return {};
}
