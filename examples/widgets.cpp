// The widgets that exist so far: labels, progress bars, a menu and a list.
// Pick a color in the menu and a word in the list, with the keyboard or the
// mouse, and the bars change. Tab moves the keyboard between the two. Resize
// the terminal while it runs to see the text wrap again. Esc or Ctrl+C quits.

#include <clige.hpp>

#include <cmath>
#include <cstddef>
#include <format>
#include <string>

using clige::Align;
using clige::Color;
using clige::Label;
using clige::ProgressBar;

namespace {

const char* const story =
    "A label wraps its text between words, so it fits whatever room it is given. "
    "Make the terminal narrower and watch.\n\nA line break starts a new row.";

// The colors the menu offers, in the order of its rows.
const Color bar_colors[] = {Color::green, Color::cyan, Color::magenta, Color::orange, Color::yellow};

// A box with a title; what comes back is the room inside it.
clige::Pane framed(clige::Canvas& where, const char* title, Color color) {
    where.box(0, 0, where.width(), where.height(), color, clige::Border::rounded);
    where.text(2, 0, title, color);
    return where.pane(2, 1, where.width() - 4, where.height() - 2);
}

void draw_labels(clige::Canvas& where) {
    auto inside = framed(where, " Label ", Color::cyan);

    // Three labels below each other, each with a third of the room.
    const int third = inside.height() / 3;
    auto [first, others] = inside.split_y(third);
    auto [second, last] = others.split_y(third);

    Label{.text = story}.draw(first);
    Label{.text = "Centered, every row by itself:\nshort\nand a longer one",
          .align = Align::center,
          .style = Color::yellow}
        .draw(second);
    Label{.text = "Without wrapping, a line that is too long is cut and ends with dots, like this one does",
          .align = Align::right,
          .wrap = false,
          .style = Color::orange}
        .draw(last);
}

// One bar with its name on the row above it.
void draw_bar(clige::Canvas& where, int y, int height, const char* name, const ProgressBar& bar) {
    where.text(0, y, name, {.dim = true});
    bar.draw(where.pane(0, y + 1, where.width(), height));
}

void draw_bars(clige::Canvas& where, float time, Color color, const std::string& word) {
    auto inside = framed(where, " ProgressBar ", Color::green);

    // Goes from 0 to 1 in this many seconds, then starts again.
    const auto every = [time](float seconds) { return std::fmod(time, seconds) / seconds; };

    const float download = every(6);
    // All of them have the color picked in the menu; the tall one shows the word picked in the list.
    const std::string percent = std::format("{:.0f}%", download * 100);
    draw_bar(inside, 0, 1, "with text", {.value = download, .text = percent, .color = color});
    draw_bar(inside, 3, 1, "plain", {.value = every(9), .color = color});
    draw_bar(inside, 6, 3, "as tall as its pane", {.value = every(14), .text = word, .color = color});

    // A short bar shows why the end moves in eighths of a cell.
    inside.text(0, 11, "eight cells wide, and still smooth", {.dim = true});
    ProgressBar{.value = every(8), .color = color}.draw(inside.pane(0, 12, 8, 1));
}

}  // namespace

int main() {
    clige::Screen screen;
    screen.mouse(true);

    // These two are kept from frame to frame: their fields are also their state.
    clige::Menu colors{.items = {"Green", "Cyan", "Magenta", "Orange", "Yellow"}};
    clige::List words{.items = {"building", "loading",  "copying",  "packing",  "sending", "testing",
                                "linking",  "saving",   "sorting",  "counting", "waiting", "thinking",
                                "drawing",  "painting", "cleaning", "checking"},
                      .focused = false};

    Color color = bar_colors[0];
    std::string word = words.items[0];

    float time = 0;
    while (screen.open()) {
        while (auto event = screen.poll()) {
            if (event->key == clige::Key::escape) screen.close();

            // The keyboard goes to one of the two: Tab moves it, and so does a click.
            if (event->key == clige::Key::tab) colors.focused = !colors.focused;
            if (event->mouse == clige::Mouse::press) {
                if (colors.drawn.where(*event)) colors.focused = true;
                if (words.drawn.where(*event)) colors.focused = false;
            }
            words.focused = !colors.focused;

            if (colors.handle(*event)) color = bar_colors[static_cast<std::size_t>(colors.selected)];
            if (words.handle(*event)) word = words.items[static_cast<std::size_t>(words.selected)];
        }
        time += screen.dt();

        screen.clear();

        auto [title, rest] = screen.split_y(1);
        auto [body, footer] = rest.split_y(-1);
        auto [left, right] = body.split_x(body.width() / 2);
        auto [labels, choices] = left.split_y(left.height() / 2);
        auto [menu_box, list_box] = choices.split_x(choices.width() / 2);

        Label{.text = "CLIGE widgets",
              .align = Align::center,
              .style = {.fg = Color::black, .bg = Color::cyan, .bold = true}}
            .draw(title);
        Label{.text = "Tab: menu or list   Enter or a click: pick   Esc: quit",
              .align = Align::right,
              .style = {.dim = true}}
            .draw(footer);

        draw_labels(labels);
        draw_bars(right, time, color, word);

        // The one that has the keyboard gets the brighter frame.
        colors.draw(framed(menu_box, " Menu ", colors.focused ? Color::yellow : Color::gray));
        words.draw(framed(list_box, " List ", words.focused ? Color::yellow : Color::gray));

        screen.present();
    }
}
