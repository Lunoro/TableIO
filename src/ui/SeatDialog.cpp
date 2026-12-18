#include "SeatDialog.h"

#include "SelectedRowDelegate.h"
#include "model/Event.h"
#include "ui_seatdialog.h"

#include <QStandardItemModel>

#include <algorithm>

namespace {

QString seatListText(const QList<SeatId> &seats) {
    QStringList texts;
    for (const SeatId seat : seats) {
        texts.append(seat.toString());
    }
    return texts.join(QStringLiteral(", "));
}

} // namespace

SeatDialog::SeatDialog(const Event &event, SeatId seat, QWidget *parent)
    : QDialog(parent),
      m_ui(std::make_unique<Ui::SeatDialog>()),
      m_event(event),
      m_seat(seat),
      m_guestListModel(new QStandardItemModel(this)) {
    m_ui->setupUi(this);
    m_ui->seatTitleLabel->setText(QStringLiteral("Tisch %1 / Platz %2").arg(seat.table).arg(seat.seat));
    m_ui->guestResultListView->setModel(m_guestListModel);
    m_ui->guestResultListView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ui->guestResultListView->setItemDelegate(new SelectedRowDelegate(m_ui->guestResultListView));

    // What the dialog offers depends on the current occupancy.
    const SeatOccupancy occupancy = m_event.occupancy(seat);
    switch (occupancy.kind) {
    case SeatOccupancy::Kind::Free:
        m_ui->seatStatusLabel->setText(QStringLiteral("Status: frei"));
        m_ui->releaseSeatButton->setEnabled(false);
        break;
    case SeatOccupancy::Kind::Guest: {
        const Guest *guest = m_event.guest(occupancy.guestId);
        m_ui->seatStatusLabel->setText(QStringLiteral("Status: belegt – %1")
                                           .arg(guest ? guest->summary() : QStringLiteral("unbekannter Gast")));
        // An occupied seat has to be released before it can be given to someone else.
        m_ui->assignGroupBox->setEnabled(false);
        m_ui->placeholderGroupBox->setEnabled(false);
        break;
    }
    case SeatOccupancy::Kind::Placeholder:
        m_ui->seatStatusLabel->setText(QStringLiteral("Status: Platzhalter"));
        m_ui->placeholderGroupBox->setChecked(true);
        m_ui->placeholderNoteEdit->setText(occupancy.note);
        break;
    }

    connect(m_ui->guestSearchEdit, &QLineEdit::textChanged, this, &SeatDialog::rebuildGuestList);
    connect(m_ui->guestResultListView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
        updateSuggestion();
        updateButtons();
    });
    connect(m_ui->guestResultListView, &QListView::doubleClicked, this, &SeatDialog::accept);
    connect(m_ui->suggestNeighbourSeatsCheckBox, &QCheckBox::toggled, this, &SeatDialog::updateSuggestion);
    connect(m_ui->placeholderGroupBox, &QGroupBox::toggled, this, &SeatDialog::updateButtons);
    connect(m_ui->releaseSeatButton, &QPushButton::clicked, this, &SeatDialog::releaseSeat);

    rebuildGuestList();
    updateButtons();
    m_ui->guestSearchEdit->setFocus();
}

SeatDialog::~SeatDialog() = default;

void SeatDialog::preselectGuest(Guest::Id guestId) {
    for (int row = 0; row < m_guestListModel->rowCount(); ++row) {
        if (m_guestListModel->item(row)->data(Qt::UserRole).toInt() == guestId) {
            m_ui->guestResultListView->setCurrentIndex(m_guestListModel->index(row, 0));
            m_ui->guestResultListView->scrollTo(m_guestListModel->index(row, 0));
            return;
        }
    }
}

Guest::Id SeatDialog::guestId() const {
    const QModelIndex current = m_ui->guestResultListView->currentIndex();
    return current.isValid() ? current.data(Qt::UserRole).toInt() : Guest::InvalidId;
}

QList<SeatId> SeatDialog::seats() const {
    const Guest::Id id = guestId();
    if (id != Guest::InvalidId && m_ui->suggestNeighbourSeatsCheckBox->isChecked()) {
        const QList<SeatId> suggestion = m_event.suggestSeats(m_seat, m_event.openPersonCount(id));
        if (!suggestion.isEmpty()) {
            return suggestion;
        }
    }
    return {m_seat};
}

QString SeatDialog::note() const {
    return m_ui->placeholderNoteEdit->text().trimmed();
}

void SeatDialog::accept() {
    if (m_ui->placeholderGroupBox->isEnabled() && m_ui->placeholderGroupBox->isChecked()) {
        m_action = Action::SetPlaceholder;
    } else if (m_ui->assignGroupBox->isEnabled() && guestId() != Guest::InvalidId) {
        m_action = Action::AssignGuest;
    } else {
        return; // nothing selected - the dialog stays open
    }
    QDialog::accept();
}

void SeatDialog::releaseSeat() {
    m_action = Action::Release;
    QDialog::accept();
}

void SeatDialog::rebuildGuestList() {
    const Guest::Id previous = guestId();
    m_guestListModel->clear();

    // Only guests with persons still lacking a seat are offered.
    QList<Guest> candidates;
    for (const Guest &guest : m_event.guests()) {
        if (m_event.openPersonCount(guest.id()) > 0 && guest.matches(m_ui->guestSearchEdit->text())) {
            candidates.append(guest);
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Guest &a, const Guest &b) {
        return a.roomNumber() != b.roomNumber() ? a.roomNumber() < b.roomNumber() : a.fullName() < b.fullName();
    });

    for (const Guest &guest : std::as_const(candidates)) {
        auto *item = new QStandardItem(QStringLiteral("%1 · %2 · %3 offen")
                                           .arg(guest.roomLabel(), guest.fullName())
                                           .arg(m_event.openPersonCount(guest.id())));
        item->setData(guest.id(), Qt::UserRole);
        m_guestListModel->appendRow(item);
    }

    preselectGuest(previous);
    // If exactly one guest is left after searching, that is the one meant.
    if (!m_ui->guestResultListView->currentIndex().isValid() && m_guestListModel->rowCount() == 1) {
        m_ui->guestResultListView->setCurrentIndex(m_guestListModel->index(0, 0));
    }
    updateSuggestion();
    updateButtons();
}

void SeatDialog::updateSuggestion() {
    const Guest::Id id = guestId();
    if (id == Guest::InvalidId || !m_ui->assignGroupBox->isEnabled()) { // an occupied seat is not given away
        m_ui->suggestionLabel->clear();
        return;
    }
    const int open = m_event.openPersonCount(id);
    const QList<SeatId> chosen = seats();
    const int remaining = open - static_cast<int>(chosen.size());

    QString text = chosen.size() == 1 ? QStringLiteral("Platz %1 wird vergeben.").arg(seatListText(chosen))
                                      : QStringLiteral("Vorschlag: %1").arg(seatListText(chosen));
    if (remaining > 0) {
        text += m_ui->suggestNeighbourSeatsCheckBox->isChecked()
                    ? QStringLiteral(" – an diesem Tisch ist nicht mehr frei, %1 Person(en) bleiben offen.").arg(remaining)
                    : QStringLiteral(" %1 Person(en) bleiben offen.").arg(remaining);
    }
    m_ui->suggestionLabel->setText(text);
}

void SeatDialog::updateButtons() {
    const bool placeholderMode = m_ui->placeholderGroupBox->isEnabled() && m_ui->placeholderGroupBox->isChecked();
    const bool wasPlaceholder = m_event.occupancy(m_seat).kind == SeatOccupancy::Kind::Placeholder;

    if (placeholderMode) {
        m_ui->assignButton->setText(wasPlaceholder ? QStringLiteral("Notiz speichern") : QStringLiteral("Blockieren"));
        m_ui->assignButton->setEnabled(true);
    } else {
        m_ui->assignButton->setText(QStringLiteral("Zuweisen"));
        m_ui->assignButton->setEnabled(m_ui->assignGroupBox->isEnabled() && guestId() != Guest::InvalidId);
    }
}
