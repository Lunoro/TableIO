#include "TestFramework.h"
#include "TestSupport.h"

TEST(guest_room_label_is_zero_padded) {
    CHECK_EQ(Guest(22, "Schmidt", "Ole", 2).roomLabel(), QStringLiteral("022"));
    CHECK_EQ(Guest(436, "Schmidt", "Ole", 2).roomLabel(), QStringLiteral("436"));
    CHECK_EQ(Guest(8001, "Schmidt", "Ole", 2).roomLabel(), QStringLiteral("8001"));
    CHECK_EQ(Guest(0, "Schmidt", "Ole", 2).roomLabel(), QStringLiteral("–"));
}

TEST(guest_names_are_composed_and_trimmed) {
    const Guest guest(125, "  Mertens ", " Greta  ", 2);
    CHECK_EQ(guest.lastName(), QStringLiteral("Mertens"));
    CHECK_EQ(guest.fullName(), QStringLiteral("Mertens, Greta"));
    CHECK_EQ(guest.nameCardText(), QStringLiteral("Greta Mertens"));
    CHECK_EQ(guest.summary(), QStringLiteral("Zimmer 125 – Mertens, Greta"));

    // Without a first name (e.g. companies) there is no dangling comma
    CHECK_EQ(Guest(0, "Kabarett", "", 1).fullName(), QStringLiteral("Kabarett"));
    CHECK_EQ(Guest(0, "Kabarett", "", 1).summary(), QStringLiteral("Kabarett"));
}

TEST(guest_display_name_overrides_name_card) {
    Guest guest(125, "Mertens", "Greta", 2);
    guest.setDisplayName(" Familie Mertens ");
    CHECK_EQ(guest.nameCardText(), QStringLiteral("Familie Mertens"));
    CHECK_EQ(guest.fullName(), QStringLiteral("Mertens, Greta")); // the list keeps showing the real name
}

TEST(guest_person_count_is_at_least_one) {
    CHECK_EQ(Guest(1, "A", "B", 0).personCount(), 1);
    Guest guest(1, "A", "B", 4);
    guest.setPersonCount(-3);
    CHECK_EQ(guest.personCount(), 1);
}

TEST(guest_matches_search_text) {
    Guest guest(22, QStringLiteral("Köhler"), "Rolf", 2);
    guest.setDisplayName("Familie Sonnenschein");
    guest.setGroup("Reisegruppe Kranz");

    CHECK(guest.matches(""));            // an empty search finds everything
    CHECK(guest.matches("   "));
    CHECK(guest.matches(QStringLiteral("köhl")));
    CHECK(guest.matches(QStringLiteral("KÖHLER")));
    CHECK(guest.matches("rolf"));
    CHECK(guest.matches(QStringLiteral("Köhler, R"))); // as it appears in the list
    CHECK(guest.matches("sonnen"));      // display name
    CHECK(guest.matches("kranz"));        // group
    CHECK(guest.matches("022"));         // room with leading zero
    CHECK(guest.matches("22"));
    CHECK(!guest.matches("Schulze"));
    CHECK(!guest.matches("23"));
}
