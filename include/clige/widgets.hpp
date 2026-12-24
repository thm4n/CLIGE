// Widgets: ready-made pieces that draw into any canvas.
//
// A widget is a plain value. Its fields are its settings; name the ones you
// care about and leave the rest:
//
//     clige::Label{.text = "Paused", .align = clige::Align::center}.draw(header);
//
// `draw(canvas)` fills the canvas it is given. A widget has no position or
// size of its own: give it a pane.
//
// A widget the user can work with is kept outside the frame loop, because
// its fields are also its state. `handle(event)` gives it a key press or a
// mouse event, and returns true when the user made a choice:
//
//     clige::Menu menu{.items = {"New game", "Options", "Quit"}};
//     ...
//     while (auto event = screen.poll()) {
//         if (menu.handle(*event)) start(menu.selected);
//     }
//     menu.draw(side);

#pragma once

#include <limits>
#include <span>
#include <string>
#include <vector>

#include <clige/canvas.hpp>
#include <clige/color.hpp>
#include <clige/input.hpp>

namespace clige {

/// Where text sits between the left and the right edge.
enum class Align {
    left,
    center,
    right,
};

/// Text: aligned, and wrapped over as many rows as it needs.
///
///     clige::Label{.text = "Paused", .align = clige::Align::center, .style = {.bold = true}}.draw(header);
struct Label {
    /// What to show, as UTF-8. A line break in it starts a new row.
    std::string text{};

    Align align = Align::left;

    /// True: a line that is too long continues on the next row, broken
    /// between words (a word longer than a whole row is broken where the
    /// row ends). False: it is cut, and ends with "…".
    bool wrap = true;

    /// How the text looks. With a `bg`, the whole canvas is filled with it;
    /// without one, only the cells of the text itself are touched.
    Style style{};

    /// Draw it from the top row of `canvas` down. Rows that do not fit are
    /// left out.
    void draw(Canvas& canvas) const;

    /// The same, for a pane made on the spot: `label.draw(screen.pane(2, 1, 30, 3))`.
    void draw(Canvas&& canvas) const { this->draw(canvas); }
};

/// How far along something is: a bar that fills up from the left.
///
///     clige::ProgressBar{.value = 0.4f}.draw(status);
struct ProgressBar {
    /// From 0 (empty) to 1 (full). Anything outside is treated as the
    /// nearest end.
    float value = 0.0f;

    /// Drawn in the middle of the bar, in black or white, whichever reads
    /// better on the color behind it.
    std::string text{};

    /// The filled part.
    Color color = Color::green;

    /// The part that is still empty.
    Color back = Color::rgb(64, 64, 64);

    /// Draw it over the whole of `canvas`. The end of the bar moves in
    /// eighths of a cell, so it grows smoothly even when it is short.
    void draw(Canvas& canvas) const;

    /// The same, for a pane made on the spot.
    void draw(Canvas&& canvas) const { this->draw(canvas); }
};

/// A few rows to pick one from.
///
///     clige::Menu menu{.items = {"New game", "Options", "Quit"}};
///
///     if (menu.handle(*event)) start(menu.selected);   // in the event loop
///     menu.draw(side);                                 // when drawing
///
/// Keys: Up, Down, Page Up, Page Down, Home and End move the selection, and
/// Enter picks the selected row. Mouse: a click on a row selects and picks
/// it; the wheel scrolls when the rows do not all fit.
struct Menu {
    /// The rows, as UTF-8 text. Change them whenever you like. A row that is
    /// too long is cut, and ends with "…".
    std::vector<std::string> items{};

    /// Which row is selected, counted from 0. It is kept inside the rows
    /// there are, so it is always safe to use as an index while there are any.
    int selected = 0;

    /// Whether it takes the keyboard. The mouse works either way. While it is
    /// false the bar of the selected row is gray.
    bool focused = true;

    /// How the rows look. With a `bg`, the whole canvas is filled with it.
    Style style{};

    /// How the selected row looks.
    Style highlight{.reverse = true};

    /// The first row that is shown, when the rows do not all fit. It follows
    /// the selected row by itself.
    int top = 0;

    /// Where it was last drawn. `draw()` sets this and `handle()` reads it,
    /// to tell which row a click is on. It is not a setting.
    Pane drawn{};

    /// Give it a key press or a mouse event. True when the user picked a
    /// row: Enter, or a click on one. `selected` is that row.
    bool handle(const Event& event);

    /// Draw it from the top row of `canvas` down.
    void draw(Canvas& canvas);

    /// The same, for a pane made on the spot.
    void draw(Canvas&& canvas) { this->draw(canvas); }
};

/// Many rows, one of them selected. It scrolls, and shows a scroll bar on its
/// right edge when the rows do not all fit.
///
///     clige::List files{.items = names};
///
///     if (files.handle(*event)) open(files.items[files.selected]);
///     files.draw(sidebar);
///
/// Keys: as for a `Menu`. Mouse: a click on a row selects it, and a click on
/// the row that is already selected picks it; the wheel scrolls.
struct List {
    /// The rows, as UTF-8 text. Change them whenever you like. A row that is
    /// too long is cut, and ends with "…".
    std::vector<std::string> items{};

    /// Which row is selected, counted from 0. It is kept inside the rows
    /// there are, so it is always safe to use as an index while there are any.
    int selected = 0;

    /// Whether it takes the keyboard. The mouse works either way. While it is
    /// false the bar of the selected row is gray.
    bool focused = true;

    /// How the rows look. With a `bg`, the whole canvas is filled with it.
    Style style{};

    /// How the selected row looks.
    Style highlight{.reverse = true};

    /// The first row that is shown. It follows the selected row by itself,
    /// and the wheel moves it.
    int top = 0;

    /// Where it was last drawn. `draw()` sets this and `handle()` reads it,
    /// to tell which row a click is on. It is not a setting.
    Pane drawn{};

    /// Give it a key press or a mouse event. True when the user picked the
    /// selected row: Enter, or a click on it.
    bool handle(const Event& event);

    /// Draw it from the top row of `canvas` down.
    void draw(Canvas& canvas);

    /// The same, for a pane made on the spot.
    void draw(Canvas&& canvas) { this->draw(canvas); }
};

/// One line of text to type in, with a cursor.
///
///     clige::Input name{.placeholder = "Your name"};
///
///     if (name.handle(*event)) greet(name.text);   // Enter
///     name.draw(field);
///
/// Keys: typing puts characters in at the cursor; Backspace and Delete take
/// them out; Left, Right, Home and End move the cursor; Enter makes
/// `handle()` return true. Mouse: a click puts the cursor where you clicked.
///
/// It is one row high: it uses the top row of the canvas it is given. Text
/// that is longer than the row scrolls sideways, so the cursor stays in view.
struct Input {
    /// What was typed, as UTF-8. Set it to fill the field in.
    std::string text{};

    /// Where the cursor is: how many characters are in front of it. It
    /// starts after the last character, and is kept inside the text.
    int cursor = std::numeric_limits<int>::max();

    /// Shown dimmed while the field is empty, to say what belongs in it.
    std::string placeholder{};

    /// A character to show in place of every typed one, for passwords:
    /// `.mask = U'•'`. `text` still holds what was typed. 0 means no mask.
    char32_t mask = 0;

    /// Whether it takes the keyboard. The mouse works either way. The
    /// cursor is only shown while this is true.
    bool focused = true;

    /// How the field looks, over its whole row. Underlined by default, so
    /// that an empty field can be seen.
    Style style{.underline = true};

    /// The first character that is shown, when the text is longer than the
    /// row. It follows the cursor by itself.
    int left = 0;

    /// Where it was last drawn. `draw()` sets this and `handle()` reads it,
    /// to tell which character a click is on. It is not a setting.
    Pane drawn{};

    /// Give it a key press or a mouse event. True when Enter was pressed.
    bool handle(const Event& event);

    /// Draw it on the top row of `canvas`.
    void draw(Canvas& canvas);

    /// The same, for a pane made on the spot.
    void draw(Canvas&& canvas) { this->draw(canvas); }
};

/// One column of a `Table`: `{title, width, align}`.
///
///     {"Name"}                             // shares the room that is left
///     {"Size", 8, clige::Align::right}     // 8 cells wide, texts to the right
struct Column {
    /// Shown in the title row.
    std::string title{};

    /// How many cells wide. 0 means: share what the columns with a width
    /// leave over, equally with the other columns that say 0.
    int width = 0;

    /// Where the title and the texts go in the column.
    Align align = Align::left;
};

/// Rows and columns, with a title row that stays in place while the rows
/// scroll.
///
///     clige::Table table{
///         .columns = {{"Name"}, {"Size", 8, clige::Align::right}},
///         .rows = {{"README.md", "14 kB"}, {"main.cpp", "2 kB"}},
///     };
///
///     if (table.handle(*event)) open(table.rows[table.selected][0]);
///     table.draw(content);
///
/// Keys and mouse work as in a `List`: the arrow and page keys move the
/// selection, Enter picks the selected row, a click selects a row and a
/// click on the selected row picks it, the wheel scrolls.
struct Table {
    /// The columns, left to right, with one empty cell between them.
    /// Columns that do not fit are cut off on the right.
    std::vector<Column> columns{};

    /// The rows: one text per column. A row with fewer texts leaves the
    /// rest of its cells empty. A text that is too long for its column is
    /// cut, and ends with "…".
    std::vector<std::vector<std::string>> rows{};

    /// Which row is selected, counted from 0. It is kept inside the rows
    /// there are, so it is always safe to use as an index while there are any.
    int selected = 0;

    /// Whether it takes the keyboard. The mouse works either way. While it is
    /// false the bar of the selected row is gray.
    bool focused = true;

    /// How the rows look. With a `bg`, the room below the titles is filled
    /// with it.
    Style style{};

    /// How the title row looks, from edge to edge. Bold and underlined by
    /// default. A table whose columns have no titles has no title row.
    Style header{.bold = true, .underline = true};

    /// How the selected row looks.
    Style highlight{.reverse = true};

    /// The first row that is shown. It follows the selected row by itself,
    /// and the wheel moves it.
    int top = 0;

    /// Where it was last drawn, title row included. `draw()` sets this and
    /// `handle()` reads it, to tell which row a click is on. It is not a
    /// setting.
    Pane drawn{};

    /// Give it a key press or a mouse event. True when the user picked the
    /// selected row: Enter, or a click on it.
    bool handle(const Event& event);

    /// Draw the titles on the top row of `canvas` and the rows below it.
    void draw(Canvas& canvas);

    /// The same, for a pane made on the spot.
    void draw(Canvas&& canvas) { this->draw(canvas); }
};

namespace detail {

// What focus() needs of a widget.
struct Focusable {
    bool* focused;
    const Pane* drawn;
};

bool move_focus(const Event& event, std::span<const Focusable> widgets) noexcept;

}  // namespace detail

/// Moves the keyboard between several widgets: Tab gives it to the next one,
/// Shift+Tab to the one before, and a click gives it to the widget that was
/// clicked. Name the widgets in the order Tab should visit them, and call it
/// for every event, before the widgets get the event:
///
///     clige::Input name{.placeholder = "Name"};
///     clige::Input email{.placeholder = "Email", .focused = false};
///     clige::Menu buttons{.items = {"Save", "Cancel"}, .focused = false};
///
///     while (auto event = screen.poll()) {
///         clige::focus(*event, name, email, buttons);
///         name.handle(*event);
///         email.handle(*event);
///         if (buttons.handle(*event)) ...
///     }
///
/// Afterwards at most one of them has `focused` set. If more than one had
/// it, the first of them keeps it; if none had it, Tab gives it to the first
/// (Shift+Tab to the last). True when the keyboard went to another widget.
///
/// It works with anything that has a `focused` and a `drawn`, your own
/// widgets included.
template <typename First, typename... Others>
bool focus(const Event& event, First& first, Others&... others) {
    const detail::Focusable widgets[] = {{&first.focused, &first.drawn}, {&others.focused, &others.drawn}...};
    return detail::move_focus(event, widgets);
}

}  // namespace clige
