// The mouse: a tiny paint program.
//
//   - hold the left button and move to paint, the right button to erase
//   - click a color at the top to pick it, or turn the wheel
//   - C clears the picture, Esc quits
//
// The picture is a buffer that is painted into as the mouse moves and stamped
// onto the screen every frame. It is painted in pixels, two to a cell. In a
// terminal that can say where inside a cell the pointer is, the brush follows
// it pixel by pixel; in any other it paints the pixel in the middle of the cell.

#include <clige.hpp>

#include <array>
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
    bool precise = false;          // does the terminal say where inside a cell the pointer is?
    std::optional<Point> last;     // the pixel the brush was on, while the left button is held
    std::optional<Point> pointer;  // the cell the mouse is in, once it has moved
};

// Paint from the pixel the brush was on to the one it is on now, so a fast
// stroke leaves a line and not a row of dots.
void paint(State& state, Point to) {
    const Point from = state.last.value_or(to);
    state.picture.pixels().line(from.x, from.y, to.x, to.y, colors[state.color]);
    state.last = to;
}

// Erase around a cell: clearing a small pane of the picture makes those cells
// see-through again.
void erase(State& state, Point cell) {
    state.picture.pane(cell.x - 1, cell.y, 3, 1).clear();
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

    // On the paper, a held button paints or erases. The picture is stamped at
    // the paper's corner, so a pixel of the paper is the same pixel of the picture.
    if (const auto cell = paper.where(event)) {
        state.pointer = cell;
        const bool pressed = event.mouse == Mouse::press;
        const bool dragged = event.mouse == Mouse::move && event.button != Button::none;
        const auto pixel = paper.pixels().where(event);

        if ((pressed || dragged) && event.button == Button::right) erase(state, *cell);
        if ((pressed || dragged) && event.button == Button::left && pixel) paint(state, *pixel);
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
    // What changes comes first, so a narrow terminal cuts off the help and not the news.
    std::string text = state.precise ? "mouse: precise" : "mouse: cells  ";
    text += state.pointer ? std::format("  {:>3},{:<3}", state.pointer->x, state.pointer->y) : "         ";
    text += "  left: paint  right: erase  wheel: color  C: clear  Esc: quit";
    where.text(1, 0, text, Color::black);
}

}  // namespace

int main() {
    clige::Screen screen;
    State state;

    // Ask for the precise mouse; where the terminal cannot do it, whole cells will do.
    state.precise = screen.mouse_precise();
    if (!state.precise) screen.mouse(true);

    while (screen.open()) {
        // The layout first: the events below are matched against these panes.
        auto [palette, rest] = screen.split_y(1);
        auto [paper, status] = rest.split_y(-1);

        while (const auto event = screen.poll()) handle(state, *event, screen, palette, paper);

        screen.clear();
        paper.draw(0, 0, state.picture);
        draw_palette(palette, state);
        draw_status(status, state);

        screen.present();
    }
}
