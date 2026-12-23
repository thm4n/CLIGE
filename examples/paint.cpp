// The mouse: a tiny paint program.
//
//   - hold the left button and move to paint, the right button to erase
//   - click a color at the top to pick it, or turn the wheel
//   - C clears the picture, Esc quits
//
// The picture is a buffer that is painted into as the mouse moves and stamped
// onto the screen every frame.

#include <clige.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>

using clige::Button;
using clige::Color;
using clige::Key;
using clige::Mouse;
using clige::Point;

namespace {

constexpr std::array colors{Color::white, Color::red,  Color::orange,  Color::yellow,
                            Color::green, Color::cyan, Color::blue,    Color::magenta};
constexpr int swatch_width = 4;  // cells per color in the palette

// Everything the mouse and the keys change.
struct State {
    clige::Buffer picture{400, 120};  // larger than any terminal; the part that fits is shown
    std::size_t color = 1;
    std::optional<Point> last;     // where the brush was, while a button is held
    std::optional<Point> pointer;  // where the mouse is, once it has moved
};

// Paint (or erase) from where the brush was to where it is now, so a fast
// stroke leaves a line and not a row of dots.
void stroke(State& state, Point to, Button button) {
    const Point from = state.last.value_or(to);
    state.last = to;

    if (button != Button::right) {
        // Two cells wide: a cell is twice as tall as it is wide, so this
        // makes the brush square.
        state.picture.line(from.x, from.y, to.x, to.y, colors[state.color]);
        state.picture.line(from.x + 1, from.y, to.x + 1, to.y, colors[state.color]);
        return;
    }

    // Erasing: clearing a small pane of the picture makes those cells
    // see-through again, step by step along the way.
    const int steps = std::max({std::abs(to.x - from.x), std::abs(to.y - from.y), 1});
    for (int i = 0; i <= steps; ++i) {
        const int x = from.x + (to.x - from.x) * i / steps;
        const int y = from.y + (to.y - from.y) * i / steps;
        state.picture.pane(x - 1, y, 4, 1).clear();
    }
}

void handle(State& state, const clige::Event& event, clige::Screen& screen, clige::Canvas& palette,
            clige::Canvas& paper) {
    // Keys.
    if (event.key == Key::escape) screen.close();
    if (event.ch == U'c' || event.ch == U'C') state.picture.clear();

    // The wheel steps through the colors, wherever the pointer is.
    if (event.mouse == Mouse::scroll_up) state.color = (state.color + colors.size() - 1) % colors.size();
    if (event.mouse == Mouse::scroll_down) state.color = (state.color + 1) % colors.size();

    // A click on the palette picks the color under it.
    if (const auto at = palette.where(event); at && event.mouse == Mouse::press) {
        const auto picked = static_cast<std::size_t>(at->x / swatch_width);
        if (picked < colors.size()) state.color = picked;
    }

    // On the paper, a held button paints.
    if (const auto at = paper.where(event)) {
        state.pointer = at;
        const bool pressed = event.mouse == Mouse::press;
        const bool dragged = event.mouse == Mouse::move && event.button != Button::none;
        if (pressed || dragged) stroke(state, *at, event.button);
    }
    if (event.mouse == Mouse::release) state.last.reset();
}

void draw_palette(clige::Canvas& where, const State& state) {
    for (std::size_t i = 0; i < colors.size(); ++i) {
        const int x = static_cast<int>(i) * swatch_width;
        where.fill_rect(x, 0, swatch_width, 1, colors[i]);
        if (i == state.color) where.text(x, 0, "[  ]", {.fg = Color::black, .bold = true});
    }
}

void draw_status(clige::Canvas& where, const State& state) {
    where.fill_rect(0, 0, where.width(), 1, Color::gray);
    std::string text = "left: paint  right: erase  wheel: color  C: clear  Esc: quit";
    if (state.pointer) text += std::format("   {},{}", state.pointer->x, state.pointer->y);
    where.text(1, 0, text, Color::black);
}

}  // namespace

int main() {
    clige::Screen screen;
    screen.mouse(true);  // mouse events are off until asked for
    State state;

    while (screen.open()) {
        // The layout first: the events below are matched against these panes.
        auto [palette, rest] = screen.split_y(1);
        auto [paper, status] = rest.split_y(-1);

        while (const auto event = screen.poll()) handle(state, *event, screen, palette, paper);

        screen.clear();
        paper.draw(0, 0, state.picture);
        draw_palette(palette, state);
        draw_status(status, state);

        // A brush-colored mark under the pointer.
        if (state.pointer) paper.put(state.pointer->x, state.pointer->y, U'·', colors[state.color]);

        screen.present();
    }
}
