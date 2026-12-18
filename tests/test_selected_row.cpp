#include "TestFramework.h"
#include "TestSupport.h"

#include "ui/GuestTableModel.h"
#include "ui/ImportDialog.h"
#include "ui/ImportPreviewModel.h"
#include "ui/MainWindow.h"
#include "ui/SeatDialog.h"

#include <QApplication>
#include <QHoverEvent>
#include <QImage>
#include <QListView>
#include <QSplitter>
#include <QStyle>
#include <QStyleFactory>
#include <QTableView>

#include <functional>

using support::child;

// The marking of the selected row, see SelectedRowDelegate. The tests look at the
// pictures the lists paint, because each style of Qt would do it differently.

namespace {

/// Runs @p check once in every style that exists on this system, e.g. Windows 11 and Fusion.
void inEveryStyle(const std::function<void()> &check) {
    const QString original = QApplication::style()->name();
    for (const QString &name : QStyleFactory::keys()) {
        const int failuresBefore = testing::failureCount();
        QApplication::setStyle(name);
        check();
        if (testing::failureCount() > failuresBefore) {
            qInfo().noquote() << "    in the style" << name;
        }
    }
    QApplication::setStyle(original);
}

/// Equal to the eye: where two cells meet inside a pixel, rounding changes the colour by a hair.
bool isSame(const QColor &a, const QColor &b) {
    return qAbs(a.red() - b.red()) < 5 && qAbs(a.green() - b.green()) < 5 && qAbs(a.blue() - b.blue()) < 5;
}

/// What the list paints in @p area, as on a screen with this scaling (1.25 = 125 %).
class Picture {
public:
    Picture(const QAbstractItemView *view, const QRect &area, qreal scaling = 1)
        : m_image((QSizeF(area.size()) * scaling).toSize(), QImage::Format_RGB32), m_size(area.size()),
          // Ask the list, not the application: on macOS they have different colours.
          m_barColour(view->palette().color(QPalette::Active, QPalette::Highlight)) {
        m_image.setDevicePixelRatio(scaling);
        view->viewport()->render(&m_image, QPoint(), area);
    }
    bool operator==(const Picture &other) const = default;

    [[nodiscard]] QColor topLeft() const { return m_image.pixelColor(0, 0); }
    [[nodiscard]] QColor right() const { return m_image.pixelColor(m_image.width() - 1, m_image.height() / 2); }
    [[nodiscard]] QColor bottom() const { return m_image.pixelColor(m_image.width() / 2, m_image.height() - 1); }

    /// Is it a bar without gaps, round corners and lines? Looks along the upper and the lower edge,
    /// so the row must be higher than its text.
    [[nodiscard]] bool isBar() const {
        const qreal scaling = m_image.devicePixelRatio();
        const int top = static_cast<int>(0.5 * scaling);
        const int bottom = static_cast<int>((m_size.height() - 0.5) * scaling);
        for (int x = 0; x < static_cast<int>(m_size.width() * scaling); ++x) {
            for (const int y : {top, bottom}) {
                if (!isSame(m_image.pixelColor(x, y), m_barColour)) {
                    return false;
                }
            }
        }
        return true;
    }
    /// Does a bar fill the left edge from top to bottom? Also works for rows as low as their text,
    /// where the tail of a comma can reach the lower edge (Fusion with the font of macOS).
    [[nodiscard]] bool startsWithBar() const {
        for (int y = 0; y < m_image.height(); ++y) {
            if (!isSame(m_image.pixelColor(0, y), m_barColour)) {
                return false;
            }
        }
        return true;
    }
    /// No dark letters on the bar, but light ones? Thin strokes do not get completely white,
    /// but lighter than the grey of "offen", which is 50 above the bar.
    [[nodiscard]] bool hasLightText() const {
        const int bar = qGray(m_barColour.rgb());
        const auto [darkest, lightest] = brightness();
        return darkest > bar - 5 && lightest > bar + 60;
    }
    /// Brightness of the darkest and of the lightest pixel, 0 (black) to 255 (white)
    [[nodiscard]] std::pair<int, int> brightness() const {
        std::pair<int, int> range(255, 0);
        for (int y = 0; y < m_image.height(); ++y) {
            for (int x = 0; x < m_image.width(); ++x) {
                const int grey = qGray(m_image.pixel(x, y));
                range = {qMin(range.first, grey), qMax(range.second, grey)};
            }
        }
        return range;
    }

private:
    QImage m_image;
    QSize m_size;
    QColor m_barColour;
};

/// Moves the mouse over a cell.
void hover(const QAbstractItemView *view, const QModelIndex &index) {
    const QPointF position = view->visualRect(index).center();
    for (const auto type : {QEvent::HoverEnter, QEvent::HoverMove}) {
        QHoverEvent event(type, position, view->viewport()->mapToGlobal(position), QPointF(-1, -1));
        QApplication::sendEvent(view->viewport(), &event);
    }
}

/// Guest list wide enough for all columns, with a text in each of them
struct GuestList {
    MainWindow window;
    QTableView *view;

    GuestList() : view(child<QTableView>(window, "guestTableView")) {
        for (int room = 101; room <= 104; ++room) {
            Guest guest(room, "Muster", "Mia", 2);
            guest.setDisplayName("Familie Muster");
            guest.setGroup("Kegelclub");
            guest.setState("Sachsen");
            guest.setBadges({{BadgeSymbol::Star, BadgeColour::Yellow}});
            window.event()->addGuest(guest);
        }
        window.resize(2000, 700);
        child<QSplitter>(window, "mainSplitter")->setSizes({1300, 350, 350});
        window.grab(); // lays out the window without showing it
    }
    ~GuestList() { window.event()->setModified(false); } // otherwise the window asks on closing

    [[nodiscard]] QModelIndex cell(int row, int column) const { return view->model()->index(row, column); }
    [[nodiscard]] Picture picture(int row, int column) const { return {view, view->visualRect(cell(row, column))}; }
    [[nodiscard]] Picture rowPicture(int row, qreal scaling = 1) const {
        const QRect first = view->visualRect(cell(row, 0));
        return {view, first.united(view->visualRect(cell(row, GuestTableModel::ColumnCount - 1))), scaling};
    }
};

} // namespace

TEST(selected_guest_is_marked_by_one_bar_with_light_text) {
    inEveryStyle([] {
        GuestList f;
        CHECK(!f.rowPicture(1).isBar());
        f.window.selectGuest(f.window.event()->guestByRoom(102)->id());
        for (const qreal scaling : {1.0, 1.25, 1.5, 2.0}) {
            CHECK(f.rowPicture(1, scaling).isBar());
        }
        CHECK(!f.rowPicture(2).isBar());

        for (int column = 0; column < GuestTableModel::ColumnCount; ++column) {
            if (column != GuestTableModel::BadgesColumn) { // the symbols have their own colours
                CHECK(f.picture(1, column).hasLightText()); // also the grey "offen" of the status
            }
        }
    });
}

TEST(other_guests_keep_their_colours_and_lines) {
    inEveryStyle([] {
        GuestList f;
        f.window.selectGuest(f.window.event()->guestByRoom(102)->id());
        for (const int row : {0, 2, 3}) {
            const Picture name = f.picture(row, GuestTableModel::NameColumn);
            CHECK(name.brightness().first < 120);    // dark text
            CHECK(name.topLeft().lightness() > 200); // on a light background
            CHECK(name.right() != name.topLeft());   // with lines between the columns
            CHECK(name.bottom() != name.topLeft());  // and the rows
        }
    });
}

TEST(mouse_over_the_guest_list_paints_no_box) {
    inEveryStyle([] {
        GuestList f;
        f.window.selectGuest(f.window.event()->guestByRoom(102)->id());
        const auto list = [&f] { return Picture(f.view, f.view->viewport()->rect()); };
        const Picture before = list();
        hover(f.view, f.cell(3, GuestTableModel::NameColumn)); // another guest
        CHECK(list() == before);
        hover(f.view, f.cell(1, GuestTableModel::NameColumn)); // the selected one
        CHECK(list() == before);
    });
}

TEST(import_dialog_marks_errors_in_the_selected_row) {
    inEveryStyle([] {
        ImportDialog dialog;
        dialog.loadFile(support::samplePdfPath());
        auto *view = child<QTableView>(dialog, "previewTableView");
        const QModelIndex name = view->model()->index(2, ImportPreviewModel::LastNameColumn);
        view->setCurrentIndex(name);
        dialog.grab();
        const auto picture = [&] { return Picture(view, view->visualRect(name)); };
        CHECK(picture().isBar());

        view->model()->setData(name, QString()); // the name is missing now: red instead of blue
        const QColor red = picture().topLeft();
        CHECK(red.red() > 2 * red.blue());
        CHECK(red.lightness() < 120);            // dark enough for the light text
        view->model()->setData(name, "Muster");
        CHECK(picture().isBar());
    });
}

TEST(import_dialog_keeps_the_tick_readable) {
    inEveryStyle([] {
        ImportDialog dialog;
        dialog.loadFile(support::samplePdfPath());
        auto *view = child<QTableView>(dialog, "previewTableView");
        const QModelIndex tick = view->model()->index(2, ImportPreviewModel::IncludeColumn);
        dialog.grab();
        const auto picture = [&] { return Picture(view, view->visualRect(tick)); };
        for (const Qt::CheckState state : {Qt::Checked, Qt::Unchecked}) {
            view->model()->setData(tick, state, Qt::CheckStateRole);
            view->clearSelection();
            const Picture before = picture();
            view->setCurrentIndex(tick.siblingAtColumn(ImportPreviewModel::RoomColumn));
            CHECK(view->selectionModel()->isSelected(tick));
            CHECK(picture() == before); // the bar starts beside it
        }
    });
}

TEST(seat_dialog_marks_the_guest_only_if_the_seat_is_free) {
    inEveryStyle([] {
        const auto event = support::smallEvent();
        event->assignSeat({1, 2}, 2);
        const auto pictureOfGuest = [&event](SeatId seat, bool selected) {
            SeatDialog dialog(*event, seat);
            if (selected) {
                dialog.preselectGuest(1);
            }
            dialog.grab();
            const auto *view = child<QListView>(dialog, "guestResultListView");
            return Picture(view, view->visualRect(view->model()->index(0, 0)));
        };
        const Picture marked = pictureOfGuest({1, 1}, true);
        CHECK(marked.startsWithBar());
        CHECK(marked.hasLightText());
        CHECK(!pictureOfGuest({1, 1}, false).startsWithBar());

        // Occupied: the list is disabled, so nobody is marked in it.
        CHECK(pictureOfGuest({1, 2}, true) == pictureOfGuest({1, 2}, false));
    });
}
