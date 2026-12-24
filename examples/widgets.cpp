// The widgets that exist so far: labels and progress bars. Resize the
// terminal while it runs to see the text wrap again. Esc or Ctrl+C quits.

#include <clige.hpp>

#include <cmath>
#include <format>

using clige::Align;
using clige::Color;
using clige::Label;
using clige::ProgressBar;

namespace {

const char* const story =
    "A label wraps its text between words, so it fits whatever room it is given. "
    "Make the terminal narrower and watch.\n\nA line break starts a new row.";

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

void draw_bars(clige::Canvas& where, float time) {
    auto inside = framed(where, " ProgressBar ", Color::green);

    // Goes from 0 to 1 in this many seconds, then starts again.
    const auto every = [time](float seconds) { return std::fmod(time, seconds) / seconds; };

    const float download = every(6);
    draw_bar(inside, 0, 1, "with text", {.value = download, .text = std::format("{:.0f}%", download * 100)});
    draw_bar(inside, 3, 1, "plain, in another color", {.value = every(9), .color = Color::magenta});
    draw_bar(inside, 6, 3, "as tall as its pane", {.value = every(14), .text = "building", .color = Color::orange});

    // A short bar shows why the end moves in eighths of a cell.
    inside.text(0, 11, "eight cells wide, and still smooth", {.dim = true});
    ProgressBar{.value = every(8), .color = Color::cyan}.draw(inside.pane(0, 12, 8, 1));
}

}  // namespace

int main() {
    clige::Screen screen;

    float time = 0;
    while (screen.open()) {
        while (auto event = screen.poll()) {
            if (event->key == clige::Key::escape) screen.close();
        }
        time += screen.dt();

        screen.clear();

        auto [title, rest] = screen.split_y(1);
        auto [body, footer] = rest.split_y(-1);
        auto [left, right] = body.split_x(body.width() / 2);

        Label{.text = "CLIGE widgets",
              .align = Align::center,
              .style = {.fg = Color::black, .bg = Color::cyan, .bold = true}}
            .draw(title);
        Label{.text = "Esc quits", .align = Align::right, .style = {.dim = true}}.draw(footer);

        draw_labels(left);
        draw_bars(right, time);

        screen.present();
    }
}
