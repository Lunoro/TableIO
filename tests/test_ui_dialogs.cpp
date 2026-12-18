#include "TestFramework.h"
#include "TestSupport.h"

#include "ui/EventDialog.h"
#include "ui/GuestDialog.h"
#include "ui/ImportDialog.h"
#include "ui/ImportPreviewModel.h"
#include "ui/SeatDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSpinBox>

using support::child;

// --- GuestDialog -----------------------------------------------------------------

TEST(guest_dialog_requires_last_name) {
    const auto event = support::smallEvent();
    GuestDialog dialog(*event);
    dialog.accept();
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Rejected));   // stays open
    CHECK(!child<QLabel>(dialog, "validationLabel")->text().isEmpty());

    child<QLineEdit>(dialog, "lastNameEdit")->setText("Claussen");
    dialog.accept();
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Accepted));
}

TEST(guest_dialog_rejects_duplicate_room) {
    const auto event = support::smallEvent();
    GuestDialog dialog(*event);
    child<QLineEdit>(dialog, "lastNameEdit")->setText("Claussen");
    child<QSpinBox>(dialog, "roomNumberSpinBox")->setValue(101);   // already belongs to Albrecht
    dialog.accept();
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Rejected));
    CHECK(child<QLabel>(dialog, "validationLabel")->text().contains("Albrecht"));

    child<QSpinBox>(dialog, "roomNumberSpinBox")->setValue(0);     // no room is always allowed
    dialog.accept();
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Accepted));
}

TEST(guest_dialog_returns_entered_guest) {
    const auto event = support::smallEvent();
    GuestDialog dialog(*event);
    child<QSpinBox>(dialog, "roomNumberSpinBox")->setValue(215);
    child<QLineEdit>(dialog, "lastNameEdit")->setText(" Claussen ");
    child<QLineEdit>(dialog, "firstNameEdit")->setText("Clara");
    child<QSpinBox>(dialog, "personCountSpinBox")->setValue(4);
    child<QComboBox>(dialog, "stateComboBox")->setCurrentText("Sachsen");
    child<QLineEdit>(dialog, "displayNameEdit")->setText("Familie Claussen");
    child<QComboBox>(dialog, "roomGroupComboBox")->setCurrentText("Kegelclub");

    const Guest guest = dialog.guest();
    CHECK_EQ(guest.id(), Guest::InvalidId);   // new guest: Event assigns the id
    CHECK_EQ(guest.roomNumber(), 215);
    CHECK_EQ(guest.fullName(), QStringLiteral("Claussen, Clara"));
    CHECK_EQ(guest.personCount(), 4);
    CHECK_EQ(guest.state(), QStringLiteral("Sachsen"));
    CHECK_EQ(guest.displayName(), QStringLiteral("Familie Claussen"));
    CHECK_EQ(guest.group(), QStringLiteral("Kegelclub"));
}

TEST(guest_dialog_edits_existing_guest) {
    const auto event = support::smallEvent();
    Guest original = *event->guest(2);
    original.setState(QStringLiteral("Thüringen"));
    original.setGroup("Kegelclub");
    event->updateGuest(original);

    GuestDialog dialog(*event);
    dialog.setGuest(original);
    CHECK(dialog.guest() == original);        // taken over unchanged, including the id
    CHECK_EQ(child<QComboBox>(dialog, "stateComboBox")->currentText(), QStringLiteral("Thüringen"));

    // The guest's own room does not count as a duplicate
    dialog.accept();
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Accepted));

    // "– bitte wählen –" means: no state
    child<QComboBox>(dialog, "stateComboBox")->setCurrentIndex(0);
    CHECK(dialog.guest().state().isEmpty());
}

TEST(guest_dialog_offers_existing_groups) {
    const auto event = support::smallEvent();
    Guest grouped = *event->guest(1);
    grouped.setGroup("Kegelclub");
    event->updateGuest(grouped);

    GuestDialog dialog(*event);
    auto *groups = child<QComboBox>(dialog, "roomGroupComboBox");
    CHECK(groups->findText("Kegelclub") >= 0);
    CHECK(groups->currentText().isEmpty());   // but nothing preselected
}

// --- EventDialog -----------------------------------------------------------------

TEST(event_dialog_has_sensible_defaults) {
    EventDialog dialog;
    CHECK_EQ(dialog.eventDate().month(), 12);
    CHECK_EQ(dialog.eventDate().day(), 31);
    CHECK(dialog.eventName().startsWith("Silvester"));

    auto *createButton = child<QPushButton>(dialog, "createButton");
    child<QLineEdit>(dialog, "eventNameEdit")->setText("   ");
    CHECK(!createButton->isEnabled());        // no name, no event
    child<QLineEdit>(dialog, "eventNameEdit")->setText(" Sommerfest ");
    CHECK(createButton->isEnabled());
    CHECK_EQ(dialog.eventName(), QStringLiteral("Sommerfest"));

    child<QDateEdit>(dialog, "eventDateEdit")->setDate(QDate(2027, 7, 3));
    CHECK_EQ(dialog.eventDate(), QDate(2027, 7, 3));
}

TEST(event_dialog_offers_floor_plan_sources) {
    EventDialog dialog;
    auto *templates = child<QComboBox>(dialog, "templateComboBox");
    CHECK_EQ(templates->count(), 3);
    CHECK(dialog.floorPlanSource() == EventDialog::FloorPlanSource::Default);

    templates->setCurrentIndex(1);
    CHECK(dialog.floorPlanSource() == EventDialog::FloorPlanSource::Current);

    dialog.selectTemplateFile(QStringLiteral("C:/Vorlagen/Sommerfest.tableplan"));
    CHECK(dialog.floorPlanSource() == EventDialog::FloorPlanSource::File);
    CHECK_EQ(dialog.templatePath(), QStringLiteral("C:/Vorlagen/Sommerfest.tableplan"));
    CHECK(templates->currentText().contains("Sommerfest.tableplan"));
}

// --- SeatDialog ------------------------------------------------------------------

TEST(seat_dialog_assigns_guest_with_neighbour_seats) {
    const auto event = support::smallEvent();
    SeatDialog dialog(*event, {1, 1});
    auto *list = child<QListView>(dialog, "guestResultListView");
    auto *assignButton = child<QPushButton>(dialog, "assignButton");

    CHECK_EQ(child<QLabel>(dialog, "seatTitleLabel")->text(), QStringLiteral("Tisch 1 / Platz 1"));
    CHECK_EQ(list->model()->rowCount(), 2);
    CHECK(!assignButton->isEnabled());                        // no guest chosen yet
    CHECK(!child<QPushButton>(dialog, "releaseSeatButton")->isEnabled());

    dialog.preselectGuest(2);                                 // room 102, 3 persons
    CHECK(assignButton->isEnabled());
    CHECK_EQ(dialog.guestId(), 2);
    CHECK_EQ(dialog.seats(), (QList<SeatId>{{1, 1}, {1, 2}, {1, 3}}));
    CHECK(child<QLabel>(dialog, "suggestionLabel")->text().contains("1/1, 1/2, 1/3"));

    // Without suggestions only the clicked seat is assigned
    child<QCheckBox>(dialog, "suggestNeighbourSeatsCheckBox")->setChecked(false);
    CHECK_EQ(dialog.seats(), (QList<SeatId>{{1, 1}}));
    CHECK(child<QLabel>(dialog, "suggestionLabel")->text().contains("2 Person(en) bleiben offen"));

    dialog.accept();
    CHECK(dialog.action() == SeatDialog::Action::AssignGuest);
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Accepted));
}

TEST(seat_dialog_search_narrows_guest_list) {
    const auto event = support::smallEvent();
    event->assignSeat({2, 1}, 1);
    event->assignSeat({2, 2}, 1);             // room 101 is fully placed
    SeatDialog dialog(*event, {1, 1});
    auto *list = child<QListView>(dialog, "guestResultListView");
    CHECK_EQ(list->model()->rowCount(), 1);   // only guests with open persons

    event->addGuest(Guest(103, "Claussen", "Clara", 1));
    child<QLineEdit>(dialog, "guestSearchEdit")->setText("clau");
    CHECK_EQ(list->model()->rowCount(), 1);
    CHECK_EQ(dialog.guestId(), 3);            // the only match is selected automatically
    child<QLineEdit>(dialog, "guestSearchEdit")->setText("gibtsnicht");
    CHECK_EQ(list->model()->rowCount(), 0);
    CHECK_EQ(dialog.guestId(), Guest::InvalidId);
    CHECK(!child<QPushButton>(dialog, "assignButton")->isEnabled());

    dialog.accept();                          // without a selection nothing happens
    CHECK(dialog.action() == SeatDialog::Action::None);
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Rejected));
}

TEST(seat_dialog_reports_when_table_is_too_small) {
    const auto event = support::smallEvent();
    SeatDialog dialog(*event, {2, 1});        // table 2 only has two seats
    dialog.preselectGuest(2);                 // 3 persons
    CHECK_EQ(dialog.seats(), (QList<SeatId>{{2, 1}, {2, 2}}));
    CHECK(child<QLabel>(dialog, "suggestionLabel")->text().contains("1 Person(en) bleiben offen"));
}

TEST(seat_dialog_placeholder_mode) {
    const auto event = support::smallEvent();
    SeatDialog dialog(*event, {1, 1});
    auto *placeholderBox = child<QGroupBox>(dialog, "placeholderGroupBox");
    auto *assignButton = child<QPushButton>(dialog, "assignButton");

    placeholderBox->setChecked(true);
    CHECK(!child<QGroupBox>(dialog, "assignGroupBox")->isEnabled());
    CHECK(assignButton->isEnabled());
    CHECK_EQ(assignButton->text(), QStringLiteral("Blockieren"));
    child<QLineEdit>(dialog, "placeholderNoteEdit")->setText("  für Sachsen  ");
    dialog.accept();
    CHECK(dialog.action() == SeatDialog::Action::SetPlaceholder);
    CHECK_EQ(dialog.note(), QStringLiteral("für Sachsen"));
}

TEST(seat_dialog_for_existing_placeholder) {
    const auto event = support::smallEvent();
    event->setPlaceholder({1, 1}, "Technik");
    SeatDialog dialog(*event, {1, 1});

    CHECK(child<QGroupBox>(dialog, "placeholderGroupBox")->isChecked());
    CHECK_EQ(child<QLineEdit>(dialog, "placeholderNoteEdit")->text(), QStringLiteral("Technik"));
    CHECK_EQ(child<QPushButton>(dialog, "assignButton")->text(), QStringLiteral("Notiz speichern"));
    CHECK(child<QLabel>(dialog, "seatStatusLabel")->text().contains("Platzhalter"));

    auto *releaseButton = child<QPushButton>(dialog, "releaseSeatButton");
    CHECK(releaseButton->isEnabled());
    releaseButton->click();
    CHECK(dialog.action() == SeatDialog::Action::Release);
    CHECK_EQ(dialog.result(), static_cast<int>(QDialog::Accepted));
}

TEST(seat_dialog_for_occupied_seat_only_allows_release) {
    const auto event = support::smallEvent();
    event->assignSeat({1, 1}, 1);
    SeatDialog dialog(*event, {1, 1});

    CHECK(child<QLabel>(dialog, "seatStatusLabel")->text().contains("Albrecht"));
    CHECK(!child<QGroupBox>(dialog, "assignGroupBox")->isEnabled());
    CHECK(!child<QGroupBox>(dialog, "placeholderGroupBox")->isEnabled());
    CHECK(!child<QPushButton>(dialog, "assignButton")->isEnabled());
    CHECK(child<QPushButton>(dialog, "releaseSeatButton")->isEnabled());
    dialog.preselectGuest(1);                 // the guest selected in the main window
    CHECK(child<QLabel>(dialog, "suggestionLabel")->text().isEmpty());

    dialog.accept();
    CHECK(dialog.action() == SeatDialog::Action::None);
}

// --- ImportDialog ----------------------------------------------------------------

TEST(import_dialog_loads_sample_pdf) {
    ImportDialog dialog;
    auto *importButton = child<QPushButton>(dialog, "importButton");
    CHECK(!importButton->isEnabled());        // no file, nothing to import

    CHECK(dialog.loadFile(support::samplePdfPath()));
    CHECK_EQ(dialog.previewModel()->rowCount(), 52);
    CHECK_EQ(dialog.guests().size(), 50);     // the two house accounts are unticked
    CHECK(importButton->isEnabled());
    CHECK(dialog.updateExisting());
    CHECK(child<QLabel>(dialog, "summaryLabel")->text().contains("50 werden übernommen (101 Personen)"));
    CHECK(child<QLabel>(dialog, "previewHintLabel")->text().contains("31.12.2026"));

    child<QCheckBox>(dialog, "replaceExistingCheckBox")->setChecked(false);
    CHECK(!dialog.updateExisting());
}

TEST(import_dialog_blocks_import_while_rows_have_errors) {
    ImportDialog dialog;
    dialog.loadFile(support::samplePdfPath());
    auto *importButton = child<QPushButton>(dialog, "importButton");
    ImportPreviewModel *model = dialog.previewModel();

    model->setData(model->index(0, ImportPreviewModel::LastNameColumn), "");
    CHECK(!importButton->isEnabled());
    CHECK(child<QLabel>(dialog, "summaryLabel")->text().contains("1 mit Fehlern"));
    model->setData(model->index(0, ImportPreviewModel::LastNameColumn), "Korrigiert");
    CHECK(importButton->isEnabled());
    CHECK_EQ(dialog.guests().first().lastName(), QStringLiteral("Korrigiert"));
}

TEST(import_dialog_shows_error_for_unreadable_file) {
    ImportDialog dialog;
    CHECK(!dialog.loadFile(QStringLiteral("Z:/gibt/es/nicht.pdf")));
    CHECK_EQ(dialog.previewModel()->rowCount(), 0);
    CHECK(!child<QPushButton>(dialog, "importButton")->isEnabled());
    CHECK(child<QLabel>(dialog, "previewHintLabel")->text().contains("nicht geöffnet"));
}
