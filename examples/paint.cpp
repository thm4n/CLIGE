// The mouse: a small paint program.
//
//   - hold the left button and move to paint, the right button to erase
//   - turn the wheel up for a larger brush, down for a smaller one
//   - drag the R, G and B bars at the top to mix a color, or click a ready-made one
//   - C clears the picture, Esc quits
//   - Up and Down pick the upper or lower pixel of a cell, where the mouse cannot
//
// Everything is done in pixels, two to a cell: the picture, the brush and the
// ring that shows where the brush is. In a terminal that can say where inside
// a cell the pointer is, the brush follows it pixel by pixel. Any other
// terminal only says which cell the pointer is in, which leaves open which of
// the cell's two pixels is meant: there the Up and Down keys decide.
//
// The picture is a buffer that is painted into as the mouse moves and stamped
// onto the screen every frame.

#include <clige.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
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

constexpr Color paper_color = Color::rgb(20, 20, 26);
constexpr int largest_brush = 64;  // pixels across

constexpr std::array presets{Color::white, Color::gray,  Color::black, Color::red,  Color::orange,
                             Color::yellow, Color::green, Color::cyan,  Color::blue, Color::magenta};

// ---- the state ------------------------------------------------------------

// What a held mouse button is doing.
enum class Doing {
    nothing,
    painting,
    erasing,
    mixing,  // dragging one of the R, G, B bars
};

// Everything the mouse and the keys change.
struct State {
    clige::Buffer picture{400, 120};  // larger than any terminal; the part that fits is shown
    Color color = Color::red;
    int brush = 1;         // how many pixels across
    bool precise = false;  // does the terminal say where inside a cell the pointer is?
    bool upper = false;    // when it does not: is the brush on the upper pixel of the cell?

    Doing doing = Doing::nothing;
    int mixing = 0;                // which bar is being dragged: 0 red, 1 green, 2 blue
    std::optional<Point> last;     // the pixel the brush was on, during a stroke
    std::optional<Point> pointer;  // the pixel of the paper under the pointer
};

// The three parts of the screen.
struct Layout {
    clige::Pane picker;  // the color mixer, at the top
    clige::Pane paper;
    clige::Pane status;  // two lines at the bottom
};

Layout layout(clige::Canvas& screen) {
    auto [picker, rest] = screen.split_y(3);
    auto [paper, status] = rest.split_y(-2);
    return {picker, paper, status};
}

// Where things are in the picker, from left to right: a letter, a bar, the
// number the bar stands at, the mixed color, and the ready-made colors.
struct Picker {
    int bar_x = 3;
    int bar_width = 0;
    int value_x = 0;
    int preview_x = 0;
    int presets_x = 0;
};

constexpr int preview_width = 9;
constexpr int preset_width = 3;

// The bars take the room that the rest leaves.
Picker measure(int width) {
    Picker picker;
    const int presets_width = preset_width * static_cast<int>(presets.size());
    const int everything_else = picker.bar_x + 1 + 3 + 2 + preview_width + 2 + presets_width + 1;
    picker.bar_width = std::clamp(width - everything_else, 8, 64);
    picker.value_x = picker.bar_x + picker.bar_width + 1;
    picker.preview_x = picker.value_x + 3 + 2;
    picker.presets_x = picker.preview_x + preview_width + 2;
    return picker;
}

// ---- colors ---------------------------------------------------------------

// The red (0), green (1) or blue (2) part of a color.
std::uint8_t& part(Color& color, int which) {
    if (which == 0) return color.r;
    return which == 1 ? color.g : color.b;
}

int lightness(Color color) {
    return (color.r * 299 + color.g * 587 + color.b * 114) / 1000;
}

// Black or white, whichever can be read on this color.
Color readable_on(Color color) {
    return lightness(color) > 140 ? Color::black : Color::white;
}

// The number a bar stands at when the pointer is at `at`: 0 in the middle of
// its first cell, 255 in the middle of its last. `sub_x` is where inside the
// cell the pointer is, which makes the bar finer than its cells when the
// terminal says so.
std::uint8_t bar_value(const Picker& picker, Point at, float sub_x) {
    const float along = static_cast<float>(at.x - picker.bar_x) + sub_x - 0.5f;
    const float value = along / static_cast<float>(picker.bar_width - 1) * 255.0f;
    return static_cast<std::uint8_t>(std::clamp(std::lround(value), 0L, 255L));
}

// ---- the brush ------------------------------------------------------------

// The brush is a disc, `size` pixels across. Is the pixel (dx, dy), counted
// from the corner of the square around it, part of the disc?
bool in_brush(int dx, int dy, int size) {
    if (dx < 0 || dy < 0 || dx >= size || dy >= size) return false;
    const float middle = static_cast<float>(size) / 2.0f;
    const float x = static_cast<float>(dx) + 0.5f - middle;
    const float y = static_cast<float>(dy) + 0.5f - middle;
    return x * x + y * y <= middle * middle;
}

// Press the brush onto the pixel `at`.
void stamp(clige::Pixels px, Point at, int size, Color color) {
    for (int dy = 0; dy < size; ++dy) {
        for (int dx = 0; dx < size; ++dx) {
            if (in_brush(dx, dy, size)) px.point(at.x - size / 2 + dx, at.y - size / 2 + dy, color);
        }
    }
}

// Only the rim of the brush: shows where it is without hiding what is under it.
void ring(clige::Pixels px, Point at, int size, Color color) {
    for (int dy = 0; dy < size; ++dy) {
        for (int dx = 0; dx < size; ++dx) {
            const bool on_rim = !in_brush(dx - 1, dy, size) || !in_brush(dx + 1, dy, size) ||
                                !in_brush(dx, dy - 1, size) || !in_brush(dx, dy + 1, size);
            if (in_brush(dx, dy, size) && on_rim) px.point(at.x - size / 2 + dx, at.y - size / 2 + dy, color);
        }
    }
}

// Move the brush from the pixel it was on to `to`, pressing it down all the
// way, so a fast stroke leaves a line and not a row of dots.
void stroke(State& state, Point to, Color ink) {
    const Point from = state.last.value_or(to);
    const int steps = std::max({std::abs(to.x - from.x), std::abs(to.y - from.y), 1});
    for (int i = 0; i <= steps; ++i) {
        const float done = static_cast<float>(i) / static_cast<float>(steps);
        const Point at{from.x + static_cast<int>(std::lround(static_cast<float>(to.x - from.x) * done)),
                       from.y + static_cast<int>(std::lround(static_cast<float>(to.y - from.y) * done))};
        stamp(state.picture.pixels(), at, state.brush, ink);
    }
    state.last = to;
}

// A fresh sheet. Erasing is painting with the color of the paper.
void clear_picture(State& state) {
    state.picture.fill_rect(0, 0, state.picture.width(), state.picture.height(), paper_color);
}

// ---- what the mouse and the keys do ---------------------------------------

// A button went down: what is it going to do while it is held?
void press(State& state, const clige::Event& event, Layout& panes) {
    state.doing = Doing::nothing;
    state.last.reset();

    if (panes.paper.where(event)) {
        if (event.button == Button::left) state.doing = Doing::painting;
        if (event.button == Button::right) state.doing = Doing::erasing;
        return;
    }

    const auto at = panes.picker.where(event);
    if (!at || event.button != Button::left) return;

    const Picker picker = measure(panes.picker.width());
    if (at->x >= picker.bar_x - 1 && at->x <= picker.bar_x + picker.bar_width) {
        // On a bar, or just beside it, which makes its two ends easy to reach.
        state.doing = Doing::mixing;
        state.mixing = at->y;
    } else if (at->x >= picker.presets_x) {
        const auto picked = static_cast<std::size_t>((at->x - picker.presets_x) / preset_width);
        if (picked < presets.size()) state.color = presets[picked];
    }
}

// The pixel of the paper the brush is on for this mouse event, if any.
std::optional<Point> brush_pixel(const State& state, clige::Event event, Layout& panes) {
    // A terminal that only says the cell puts every event in the middle of
    // it. Move it into the half that was picked with Up and Down instead.
    if (!state.precise) event.sub_y = state.upper ? 0.25f : 0.75f;
    return panes.paper.pixels().where(event);
}

// Paint or erase where the brush is now, if a button is held for that.
void use_brush(State& state) {
    if (!state.pointer) return;
    if (state.doing == Doing::painting) stroke(state, *state.pointer, state.color);
    if (state.doing == Doing::erasing) stroke(state, *state.pointer, paper_color);
}

void handle(State& state, const clige::Event& event, Layout& panes) {
    if (event.ch == U'c' || event.ch == U'C') clear_picture(state);

    // Up and Down move the brush to the other pixel of the cell it is in.
    if (!state.precise && (event.key == Key::up || event.key == Key::down)) {
        state.upper = event.key == Key::up;
        if (state.pointer) {
            state.pointer->y += (state.upper ? 0 : 1) - state.pointer->y % 2;
            use_brush(state);
        }
    }
    if (event.mouse == Mouse::none) return;

    // The wheel makes the brush larger and smaller, down to a single pixel.
    if (event.mouse == Mouse::scroll_up) state.brush = std::min(state.brush + 1, largest_brush);
    if (event.mouse == Mouse::scroll_down) state.brush = std::max(state.brush - 1, 1);

    // A move without a button also ends a stroke: the button may have been
    // let go where the terminal could not see it.
    const bool let_go = event.mouse == Mouse::release || (event.mouse == Mouse::move && event.button == Button::none);
    if (let_go) {
        state.doing = Doing::nothing;
        state.last.reset();
    }
    if (event.mouse == Mouse::press) press(state, event, panes);

    // The picture is stamped at the paper's corner, so a pixel of the paper
    // is the same pixel of the picture.
    state.pointer = brush_pixel(state, event, panes);
    use_brush(state);

    if (state.doing == Doing::mixing) {
        const Picker picker = measure(panes.picker.width());
        if (const auto at = panes.picker.where(event)) {
            part(state.color, state.mixing) = bar_value(picker, *at, event.sub_x);
        }
    }
}

// ---- drawing --------------------------------------------------------------

void draw_picker(clige::Canvas& where, const State& state) {
    const Picker picker = measure(where.width());
    constexpr std::array letters{"R", "G", "B"};
    constexpr std::array letter_colors{Color::red, Color::green, Color::blue};

    for (int row = 0; row < 3; ++row) {
        const auto which = static_cast<std::size_t>(row);
        where.text(1, row, letters[which], {.fg = letter_colors[which], .bold = true});

        // The bar shows every color this part can make with the other two as they are.
        Color mixed = state.color;
        const int value = part(mixed, row);
        for (int i = 0; i < picker.bar_width; ++i) {
            Color shade = state.color;
            part(shade, row) = static_cast<std::uint8_t>(i * 255 / (picker.bar_width - 1));
            where.point(picker.bar_x + i, row, shade);
        }

        // A mark where the bar stands.
        const int mark = (value * (picker.bar_width - 1) + 127) / 255;
        where.put(picker.bar_x + mark, row, U'┃', {.fg = readable_on(state.color), .bg = state.color, .bold = true});
        where.text(picker.value_x, row, std::format("{:>3}", value));
    }

    // The mixed color, large, with its name.
    where.fill_rect(picker.preview_x, 0, preview_width, 3, state.color);
    where.text(picker.preview_x + 1, 1, std::format("#{:02X}{:02X}{:02X}", state.color.r, state.color.g, state.color.b),
               {.fg = readable_on(state.color), .bg = state.color});

    for (std::size_t i = 0; i < presets.size(); ++i) {
        where.fill_rect(picker.presets_x + static_cast<int>(i) * preset_width, 0, preset_width, 3, presets[i]);
    }
}

void draw_status(clige::Canvas& where, const State& state) {
    const clige::Style style{.fg = Color::black, .bg = Color::gray};
    where.fill_rect(0, 0, where.width(), 2, Color::gray);

    std::string now = std::format("brush: {:>2} px   ", state.brush);
    if (state.precise) {
        now += "mouse: precise";
    } else {
        now += std::format("mouse: whole cells - Up/Down pick the pixel: {}", state.upper ? "upper" : "lower");
    }
    where.text(1, 0, now, style);
    where.text(1, 1, "left: paint  right: erase  wheel: brush size  C: clear  Esc: quit", style);
}

void draw(const State& state, Layout& panes) {
    panes.paper.draw(0, 0, state.picture);

    // The rim of the brush, in the color it paints (or gray, when that would not show).
    if (state.pointer) {
        const Color shown = std::abs(lightness(state.color) - lightness(paper_color)) < 50 ? Color::gray : state.color;
        ring(panes.paper.pixels(), *state.pointer, state.brush, shown);
    }

    draw_picker(panes.picker, state);
    draw_status(panes.status, state);
}

}  // namespace

int main() {
    clige::Screen screen;
    State state;
    clear_picture(state);

    // Ask for the precise mouse; where the terminal cannot do it, whole cells will do.
    state.precise = screen.mouse_precise();
    if (!state.precise) screen.mouse(true);

    while (screen.open()) {
        // The layout first: the events below are matched against these panes.
        Layout panes = layout(screen);

        while (const auto event = screen.poll()) {
            if (event->key == Key::escape) screen.close();
            handle(state, *event, panes);
        }

        screen.clear();
        draw(state, panes);
        screen.present();
    }
}
