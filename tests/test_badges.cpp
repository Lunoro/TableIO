#include "TestFramework.h"
#include "TestSupport.h"

#include "model/Badge.h"
#include "ui/BadgeButton.h"
#include "ui/BadgeIcon.h"
#include "ui/BadgeMenu.h"
#include "ui/GuestDialog.h"
#include "ui/GuestFilterProxyModel.h"
#include "ui/GuestTableModel.h"
#include "ui/MainWindow.h"
#include "ui/ViewerWindow.h"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QIcon>
#include <QImage>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QStyle>
#include <QTableView>
#include <QTimer>
#include <QToolButton>
#include <QWindow>

#include <functional>

using support::child;

namespace {

const Badges YellowStar = {{BadgeSymbol::Star, BadgeColour::Yellow}};

/// Clicks a symbol in the menu, e.g. "star-yellow".
void clickBadge(QWidget &menu, const char *name) {
    child<QToolButton>(menu, name)->click();
}

/// How many pixels of the picture have roughly this colour?
int countPixels(const QPixmap &pixmap, const QColor &colour) {
    const QImage image = pixmap.toImage();
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            if (pixel.alpha() > 200 && qAbs(pixel.red() - colour.red()) < 12
                && qAbs(pixel.green() - colour.green()) < 12 && qAbs(pixel.blue() - colour.blue()) < 12) {
                ++count;
            }
        }
    }
    return count;
}

} // namespace

// --- Names -----------------------------------------------------------------------

TEST(badge_keys_are_complete_and_unique) {
    // A missing or double key would lose symbols when saving.
    QSet<QString> keys;
    for (const BadgeSymbol symbol : Badge::symbols()) {
        CHECK(!Badge::key(symbol).isEmpty());
        keys.insert(Badge::key(symbol));
    }
    CHECK_EQ(keys.size(), 10);

    for (const BadgeColour colour : Badge::colours()) {
        CHECK(Badge::colourFromKey(Badge::key(colour)) == colour);
    }
    CHECK_EQ(Badge::colours().size(), 7);
    CHECK(!Badge::colourFromKey("pink"));
    CHECK(!Badge::colourFromKey(""));
}

TEST(badge_text_lists_symbols_in_fixed_order) {
    CHECK(Badge::text({}).isEmpty());
    Badges badges;
    badges.insert(BadgeSymbol::Heart, BadgeColour::Red);
    badges.insert(BadgeSymbol::Star, BadgeColour::Yellow);
    CHECK_EQ(Badge::text(badges), QStringLiteral("Stern (gelb), Herz (rot)")); // not the order of pinning
}

// --- Drawing ---------------------------------------------------------------------

TEST(badge_icons_are_drawn_in_their_colour) {
    const QColor yellow(0xff, 0xcc, 0x00);
    CHECK(countPixels(BadgeIcon::pixmap(BadgeSymbol::Star, BadgeColour::Yellow), yellow) > 40);
    CHECK_EQ(countPixels(BadgeIcon::pixmap(BadgeSymbol::Star, BadgeColour::Blue), yellow), 0);

    // Every symbol shows something, and no two look the same
    QSet<QByteArray> pictures;
    for (const BadgeSymbol symbol : Badge::symbols()) {
        const QPixmap pixmap = BadgeIcon::pixmap(symbol, BadgeColour::Yellow);
        CHECK(countPixels(pixmap, yellow) > 15);
        const QImage image = pixmap.toImage();
        pictures.insert(QByteArray(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes()));
    }
    CHECK_EQ(pictures.size(), Badge::symbols().size());
}

TEST(badge_row_grows_with_the_number_of_symbols) {
    CHECK(BadgeIcon::row({}).isNull());
    const Badges two = {{BadgeSymbol::Star, BadgeColour::Yellow}, {BadgeSymbol::Leaf, BadgeColour::Green}};
    // With a screen scaling such as 125 % the width is rounded to whole pixels
    CHECK(qAbs(BadgeIcon::row(YellowStar).deviceIndependentSize().width() - 1.0 * BadgeIcon::Size) < 1);
    CHECK(qAbs(BadgeIcon::row(two).deviceIndependentSize().width() - 2.0 * BadgeIcon::Size) < 1);
}

// --- BadgeMenu and BadgeButton ---------------------------------------------------

TEST(badge_menu_pins_recolours_and_takes_off) {
    BadgeMenu menu;
    QList<Badges> reported;
    QObject::connect(&menu, &BadgeMenu::badgesChanged, [&reported](const Badges &badges) { reported.append(badges); });

    clickBadge(menu, "star-yellow");
    CHECK(menu.badges() == YellowStar);
    CHECK(child<QToolButton>(menu, "star-yellow")->isChecked());

    clickBadge(menu, "heart-red");                         // a second symbol is added
    CHECK_EQ(menu.badges().size(), 2);

    clickBadge(menu, "star-blue");                         // another colour replaces the old star
    CHECK_EQ(menu.badges().size(), 2);
    CHECK(menu.badges().value(BadgeSymbol::Star) == BadgeColour::Blue);
    CHECK(!child<QToolButton>(menu, "star-yellow")->isChecked());
    CHECK(child<QToolButton>(menu, "star-blue")->isChecked());

    clickBadge(menu, "star-blue");                         // a second click takes it off
    CHECK(!menu.badges().contains(BadgeSymbol::Star));
    CHECK(!child<QToolButton>(menu, "star-blue")->isChecked());
    CHECK(menu.badges().contains(BadgeSymbol::Heart));
    CHECK_EQ(reported.size(), 4);
    CHECK(reported.last() == menu.badges());

    menu.setBadges(YellowStar);                            // setting them from outside reports nothing
    CHECK_EQ(reported.size(), 4);
    CHECK(!child<QToolButton>(menu, "heart-red")->isChecked());
}

TEST(badge_button_shows_the_symbols) {
    BadgeButton button;
    CHECK_EQ(button.text(), QStringLiteral("Symbol anheften"));
    CHECK(button.icon().isNull());

    int changes = 0;
    QObject::connect(&button, &BadgeButton::badgesChanged, [&changes] { ++changes; });
    button.setBadges(YellowStar);
    CHECK_EQ(changes, 0);
    CHECK(button.text().isEmpty());
    CHECK(!button.icon().isNull());
    CHECK_EQ(button.toolTip(), QStringLiteral("Stern (gelb)"));

    clickBadge(*button.menu(), "star-yellow");             // takes the star off
    CHECK_EQ(changes, 1);
    CHECK(button.badges().isEmpty());
    CHECK_EQ(button.text(), QStringLiteral("Symbol anheften"));
}

// --- Guest list --------------------------------------------------------------------

TEST(guest_model_shows_badges) {
    const auto event = support::smallEvent();
    Guest guest = *event->guest(1);
    guest.setBadges(YellowStar);
    event->updateGuest(guest);
    GuestTableModel model;
    model.setEvent(event.get());

    CHECK_EQ(model.headerData(GuestTableModel::BadgesColumn, Qt::Horizontal).toString(), QStringLiteral("Symbole"));
    const QModelIndex marked = model.index(0, GuestTableModel::BadgesColumn);
    CHECK(!marked.data(Qt::DecorationRole).value<QIcon>().isNull());
    CHECK_EQ(marked.data(Qt::ToolTipRole).toString(), QStringLiteral("Stern (gelb)"));
    CHECK(marked.data(Qt::DisplayRole).toString().isEmpty());

    const QModelIndex unmarked = model.index(1, GuestTableModel::BadgesColumn);
    CHECK(!unmarked.data(Qt::DecorationRole).isValid());
    CHECK(unmarked.data(Qt::ToolTipRole).toString().isEmpty());
}

TEST(guest_proxy_sorts_by_badges) {
    const auto event = support::smallEvent();              // rooms 101 and 102, without symbols
    const auto addGuest = [&event](int room, const Badges &badges) {
        Guest guest(room, "Gast", "", 1);
        guest.setBadges(badges);
        event->addGuest(guest);
    };
    addGuest(201, {{BadgeSymbol::Leaf, BadgeColour::Green}});
    addGuest(205, YellowStar);
    addGuest(203, {{BadgeSymbol::Star, BadgeColour::Red}});
    addGuest(204, YellowStar);

    GuestTableModel model;
    model.setEvent(event.get());
    GuestFilterProxyModel proxy;
    proxy.setSourceModel(&model);
    proxy.sort(GuestTableModel::BadgesColumn, Qt::AscendingOrder);
    QStringList rooms;
    for (int row = 0; row < proxy.rowCount(); ++row) {
        rooms.append(proxy.index(row, GuestTableModel::RoomColumn).data().toString());
    }
    // Stars first (red, then yellow in room order), then the leaf, then the guests without a symbol
    CHECK_EQ(rooms, (QStringList{"203", "204", "205", "201", "101", "102"}));
}

// --- GuestDialog ---------------------------------------------------------------------

TEST(guest_dialog_edits_badges) {
    const auto event = support::smallEvent();
    Guest guest = *event->guest(1);
    guest.setBadges(YellowStar);
    GuestDialog dialog(*event);
    dialog.setGuest(guest);
    CHECK(dialog.guest() == guest);

    clickBadge(*child<BadgeButton>(dialog, "badgeButton")->menu(), "cake-purple");
    CHECK(dialog.guest().badges() == (Badges{{BadgeSymbol::Star, BadgeColour::Yellow},
                                             {BadgeSymbol::Cake, BadgeColour::Purple}}));
    CHECK(event->guest(1)->badges().isEmpty());            // the dialog itself changes nothing
}

// --- Main window -----------------------------------------------------------------------

namespace {

/// Window with rooms 101 to 160, so the guest list has to scroll.
struct LongList {
    MainWindow window;
    QTableView *view;

    LongList() : view(child<QTableView>(window, "guestTableView")) {
        for (int room = 101; room <= 160; ++room) {
            window.event()->addGuest(Guest(room, "Gast", "", 2));
        }
        window.resize(1300, 720);
        window.show();
        QApplication::processEvents();
    }
    ~LongList() {
        window.event()->setModified(false); // otherwise the window asks on closing
        window.hide();
    }
    const Guest *guest(int room) { return window.event()->guestByRoom(room); }
    void select(int room) { window.selectGuest(guest(room)->id()); }
    /// Pins via the button in the guest details.
    void pin(const char *badge) { clickBadge(*child<BadgeButton>(window, "guestBadgeButton")->menu(), badge); }
};

} // namespace

TEST(mainwindow_pins_symbols_in_the_details) {
    LongList f;
    f.select(105);
    f.pin("star-yellow");
    CHECK(f.guest(105)->badges() == YellowStar);
    CHECK(f.guest(106)->badges().isEmpty());
    CHECK(f.window.event()->isModified());
    CHECK_EQ(f.window.selectedGuest(), f.guest(105)->id()); // the guest stays selected

    auto *button = child<BadgeButton>(f.window, "guestBadgeButton");
    f.select(106);                                           // the button follows the selection
    CHECK(button->badges().isEmpty());
    f.select(105);
    CHECK(button->badges() == YellowStar);
    f.pin("star-yellow");
    CHECK(f.guest(105)->badges().isEmpty());
}

TEST(mainwindow_pinning_does_not_scroll_the_guest_list) {
    // Several guests are marked one after the other - the list must not jump in between.
    // Windows scrolls by whole rows and columns, macOS by pixels.
    for (const auto mode : {QAbstractItemView::ScrollPerItem, QAbstractItemView::ScrollPerPixel}) {
        LongList f;
        f.view->setVerticalScrollMode(mode);
        f.view->setHorizontalScrollMode(mode);
        QScrollBar *rows = f.view->verticalScrollBar();
        QScrollBar *columns = f.view->horizontalScrollBar();
        rows->setValue(rows->maximum() / 2);
        columns->setValue(columns->maximum());
        f.view->setCurrentIndex(f.view->indexAt(f.view->viewport()->rect().center()));
        QApplication::processEvents();
        const int row = rows->value();
        const int column = columns->value();
        CHECK(row > 0);
        CHECK(column > 0);

        f.pin("star-yellow");
        QApplication::processEvents();
        CHECK(!f.window.event()->guest(f.window.selectedGuest())->badges().isEmpty());
        CHECK_EQ(rows->value(), row);
        CHECK_EQ(columns->value(), column);
    }
}

TEST(mainwindow_symbols_keep_their_colour_in_the_selected_row) {
    // Some styles, the one of macOS among them, tint pictures in the selected row. Fusion does so
    // too and exists everywhere. The colours have a meaning here, so they must stay as they are.
    const QString style = QApplication::style()->name();
    QApplication::setStyle(QStringLiteral("fusion"));
    {
        LongList f;
        f.select(102);
        f.pin("star-yellow");
        f.pin("leaf-green");
        const QRect cell = f.view->visualRect(f.view->model()->index(1, GuestTableModel::BadgesColumn));
        CHECK(cell.width() >= 2 * BadgeIcon::Size);              // both symbols in full size
        const QPixmap selected = f.view->viewport()->grab(cell);
        f.select(103);
        const QPixmap normal = f.view->viewport()->grab(cell);
        const QColor yellow(0xff, 0xcc, 0x00);
        CHECK(countPixels(normal, yellow) > 40);
        CHECK_EQ(countPixels(selected, yellow), countPixels(normal, yellow));
    }
    QApplication::setStyle(style);
}

TEST(mainwindow_pinning_continues_picking_chairs) {
    LongList f;
    f.select(105);
    child<QPushButton>(f.window, "assignSeatsButton")->click();
    f.pin("star-yellow");
    CHECK_EQ(f.window.assigningGuest(), f.guest(105)->id());
}

namespace {

/// Right click on @p position in the guest list. @p action runs while the menu is open.
/// Returns whether a menu opened at all.
bool rightClick(QTableView *view, QPoint position, const std::function<void(BadgeMenu &menu)> &action = {}) {
    bool opened = false;
    // The menu blocks in exec() until it is closed; the timer fires inside its event loop.
    QTimer timer;
    int attemptsLeft = 600;
    QObject::connect(&timer, &QTimer::timeout, view, [&] {
        auto *menu = qobject_cast<BadgeMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr) {
            return;
        }
        // Until the system has put the menu on the screen its buttons are not in place yet
        // and a click would miss them. Give up after ~3 s and let the checks fail.
        if (!menu->windowHandle()->isExposed() && --attemptsLeft > 0) {
            return;
        }
        timer.stop();
        opened = true;
        if (action) {
            action(*menu);
        }
        menu->close();
    });
    timer.start(5);
    QContextMenuEvent event(QContextMenuEvent::Mouse, position, view->viewport()->mapToGlobal(position));
    QApplication::sendEvent(view->viewport(), &event);
    QApplication::processEvents();
    return opened;
}

/// A mouse click as it arrives from the system: at the menu's window, not directly at the button.
void mouseClick(BadgeMenu &menu, const char *badge) {
    auto *button = child<QToolButton>(menu, badge);
    const QPointF position = button->mapTo(&menu, button->rect().center());
    for (const QEvent::Type type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        QMouseEvent click(type, position, menu.mapToGlobal(position), Qt::LeftButton,
                          type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(menu.windowHandle(), &click);
    }
}

} // namespace

TEST(mainwindow_right_click_pins_a_symbol) {
    LongList f;
    f.select(101);
    const QPoint onRoom104 = f.view->visualRect(f.view->model()->index(3, GuestTableModel::NameColumn)).center();

    CHECK(rightClick(f.view, onRoom104, [&f](BadgeMenu &menu) {
        CHECK_EQ(f.window.selectedGuest(), f.guest(104)->id()); // the guest under the mouse
        CHECK(menu.badges().isEmpty());
        mouseClick(menu, "star-yellow");
        CHECK(!menu.isVisible());                               // one click is enough
    }));
    CHECK(f.guest(104)->badges() == YellowStar);
    CHECK(f.guest(101)->badges().isEmpty());
    const QModelIndex cell = f.view->model()->index(3, GuestTableModel::BadgesColumn);
    CHECK(!cell.data(Qt::DecorationRole).value<QIcon>().isNull());

    // Opening it again shows the star as pinned; the menu also offers editing and removing
    CHECK(rightClick(f.view, onRoom104, [&f](BadgeMenu &menu) {
        CHECK(child<QToolButton>(menu, "star-yellow")->isChecked());
        CHECK(menu.actions().contains(child<QAction>(f.window, "actionEditGuest")));
        CHECK(menu.actions().contains(child<QAction>(f.window, "actionRemoveGuest")));
    }));
    CHECK(f.guest(104)->badges() == YellowStar);                // closing the menu changes nothing
}

TEST(mainwindow_right_click_below_the_list_opens_no_menu) {
    MainWindow window;                                          // no guests: everything is empty space
    window.show();
    QApplication::processEvents();
    CHECK(!rightClick(child<QTableView>(window, "guestTableView"), {20, 60}));
    window.hide();
}

TEST(tv_view_never_shows_symbols) {
    // The symbols are notes for the staff, but the TV hangs where every guest can see it.
    MainWindow window;
    Event *event = window.event();
    QWidget *tv = window.viewerWindow();
    const QImage empty = tv->grab().toImage();
    event->addGuest(Guest(101, "Gast", "", 1));
    Guest guest = *event->guestByRoom(101);
    event->assignSeat({704, 1}, guest.id());
    const QImage seated = tv->grab().toImage();
    CHECK(seated != empty);

    guest.setBadges(YellowStar);
    event->updateGuest(guest);
    CHECK(tv->grab().toImage() == seated);
    event->setModified(false); // otherwise the window asks on closing
}
