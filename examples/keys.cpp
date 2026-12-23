// Keyboard input. Three things to try:
//
//   - the arrow keys move the ball (hold Ctrl to move faster), Tab changes its color
//   - anything you type lands in the text line; Backspace deletes, Enter clears
//   - every key you press is named in the list on the right
//
// Esc quits. So does Ctrl+C, as always.

#include <clige.hpp>

#include <algorithm>
#include <array>
#include <deque>
#include <string>
#include <vector>

using clige::Color;
using clige::Key;

namespace {

constexpr std::array ball_colors{Color::red, Color::green, Color::yellow, Color::cyan, Color::magenta};

// What a key is called, the way shortcuts are written: "Ctrl+Left", "a", "Space".
std::string name(const clige::Event& event) {
    static constexpr std::array names{"",     "",     "Enter", "Esc",  "Tab", "Backspace", "Insert",
                                      "Delete", "Home", "End",   "Page Up", "Page Down", "Up", "Down",
                                      "Left", "Right", "F1",   "F2",   "F3",  "F4",        "F5",
                                      "F6",   "F7",   "F8",    "F9",   "F10", "F11",       "F12"};

    std::string text;
    if (event.ctrl) text += "Ctrl+";
    if (event.alt) text += "Alt+";
    if (event.shift) text += "Shift+";

    if (event.key == Key::character) {
        text += event.ch == U' ' ? "Space" : clige::to_utf8(event.ch);
    } else {
        text += names[static_cast<std::size_t>(event.key)];
    }
    return text;
}

// Everything the keys change.
struct State {
    int ball_x = 10;  // in half-block pixels
    int ball_y = 10;
    std::size_t color = 0;
    std::vector<std::string> typed;  // one entry per character, so Backspace removes exactly one
    std::deque<std::string> recent;  // names of the last keys, newest first
};

void handle(State& state, const clige::Event& event, clige::Screen& screen) {
    const int step = event.ctrl ? 4 : 1;

    switch (event.key) {
        case Key::escape:
            screen.close();
            break;
        case Key::left:
            state.ball_x -= step;
            break;
        case Key::right:
            state.ball_x += step;
            break;
        case Key::up:
            state.ball_y -= step;
            break;
        case Key::down:
            state.ball_y += step;
            break;
        case Key::tab:
            state.color = (state.color + 1) % ball_colors.size();
            break;
        case Key::backspace:
            if (!state.typed.empty()) state.typed.pop_back();
            break;
        case Key::enter:
            state.typed.clear();
            break;
        case Key::character:
            if (!event.ctrl && !event.alt) state.typed.push_back(clige::to_utf8(event.ch));
            break;
        default:
            break;
    }

    state.recent.push_front(name(event));
    if (state.recent.size() > 100) state.recent.pop_back();
}

void draw_field(clige::Canvas& where, State& state) {
    where.box(0, 0, where.width(), where.height(), Color::gray, clige::Border::rounded);
    where.text(2, 0, " arrows move, Tab changes color ", Color::gray);

    auto inside = where.pane(1, 1, where.width() - 2, where.height() - 2);
    auto px = inside.pixels();

    // The ball stays inside the field, also after the terminal is resized.
    const int radius = 2;
    state.ball_x = std::clamp(state.ball_x, radius, std::max(radius, px.width() - 1 - radius));
    state.ball_y = std::clamp(state.ball_y, radius, std::max(radius, px.height() - 1 - radius));
    px.fill_circle(state.ball_x, state.ball_y, radius, ball_colors[state.color]);
}

void draw_text_line(clige::Canvas& where, const State& state) {
    std::string text;
    for (const std::string& character : state.typed) text += character;

    where.text(1, 0, "type:", Color::gray);
    where.text(7, 0, text, {.bold = true});
    where.put(7 + clige::text_width(text), 0, U'▏', Color::yellow);  // the cursor
}

void draw_recent(clige::Canvas& where, const State& state) {
    where.box(0, 0, where.width(), where.height(), Color::gray, clige::Border::rounded);
    where.text(2, 0, " keys ", {.fg = Color::white, .bold = true});

    auto inside = where.pane(2, 1, where.width() - 4, where.height() - 2);
    for (int row = 0; row < inside.height() && static_cast<std::size_t>(row) < state.recent.size(); ++row) {
        // The newest key stands out; older ones fade.
        const clige::Style style = row == 0 ? clige::Style{.fg = Color::yellow, .bold = true} : Color::gray;
        inside.text(0, row, state.recent[static_cast<std::size_t>(row)], style);
    }
}

}  // namespace

int main() {
    clige::Screen screen;
    State state;

    while (screen.open()) {
        // Every key pressed since the last frame.
        while (const auto event = screen.poll()) handle(state, *event, screen);

        screen.clear();

        auto [body, status] = screen.split_y(-1);
        auto [left, keys] = body.split_x(-22);
        auto [field, text_line] = left.split_y(-1);

        draw_field(field, state);
        draw_text_line(text_line, state);
        draw_recent(keys, state);

        status.fill_rect(0, 0, status.width(), 1, Color::gray);
        status.text(1, 0, "Esc to quit", Color::black);

        screen.present();
    }
}
