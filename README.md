# CLIGE

**Command Line Interface Graphics Engine** — a small C++ library for drawing in the terminal.

Simple to learn, fast to run, hard to misuse.

> **Status: early.** Drawing, keyboard input, mouse input and [widgets](#widgets-step-3) (steps 1 to 3 of the [roadmap](#roadmap)) work on Linux and are covered by unit tests. Nothing has been tried on macOS yet, and names may still change.

```cpp
#include <clige.hpp>
using clige::Color;

int main() {
    clige::Screen screen;                    // takes over the terminal, gives it back on exit

    while (screen.open()) {                  // false after Ctrl+C
        screen.clear();

        screen.box(0, 0, screen.width(), screen.height(), Color::cyan);
        screen.text(2, 1, "Hello, terminal!", Color::green);

        auto px = screen.pixels();           // finer grid for smooth shapes
        px.fill_circle(px.width() / 2, px.height() / 2, 10, Color::red);

        screen.present();                    // show the frame
    }
}
```

## Why CLIGE

- **Simple.** One header, one namespace, a handful of types. Every drawing call looks like `where.what(position, size, style)`.
- **Fast.** You redraw the whole frame; CLIGE sends the terminal only the cells that changed, in a single write.
- **Safe.** Drawing outside the edges is clipped, never an error. Your terminal is always restored — on normal exit, on exceptions and on Ctrl+C.
- **Portable.** Linux and macOS first, Windows later, with the same API.

## Install

Requirements: a C++20 compiler (GCC 11+ or Clang 14+), CMake 3.20+, and a UTF-8 terminal.

```sh
git clone https://github.com/thm4n/CLIGE.git
cd CLIGE
make                 # build the library
make examples        # build the example programs
make test            # build everything and run the unit tests
sudo make install    # install headers and library
```

The `Makefile` is a thin wrapper around CMake, so you can also use CMake directly.

To see it move, run one of the examples after `make examples`:

```sh
./build/examples/orbit    # a small solar system
./build/examples/tour     # each kind of drawing, side by side
./build/examples/keys     # move a ball, type text, see which keys arrive
./build/examples/paint    # paint with the mouse
./build/examples/widgets  # labels, progress bars, a menu, a list, a text field
./build/examples/table    # a table that filters as you type
```

Their source is in [`examples/`](examples/); `orbit.cpp` is a good one to read first.

### Use it from CMake

```cmake
include(FetchContent)
FetchContent_Declare(clige GIT_REPOSITORY https://github.com/thm4n/CLIGE.git GIT_TAG main)
FetchContent_MakeAvailable(clige)

target_link_libraries(my_app PRIVATE clige::clige)
```

If CLIGE is installed on the system, `find_package(clige REQUIRED)` works in place of the `FetchContent` lines.

## The seven ideas

The examples below assume `using clige::Color;` so colors read as `Color::red`.

### 1. The screen and the frame loop

A `Screen` is the terminal. Creating it switches to a clean full-screen page and hides the cursor; destroying it puts everything back.

Each frame has three steps: `clear()`, draw, `present()`. Nothing reaches the terminal until `present()`.

```cpp
clige::Screen screen;
screen.fps(30);                              // optional, the default is 60

float x = 0;
while (screen.open()) {
    x += 20 * screen.dt();                   // dt() = seconds since the last frame

    screen.clear();
    screen.text(int(x) % screen.width(), 3, "~~>");
    screen.present();                        // also waits to hold the frame rate
}
```

The screen follows the terminal size by itself. `screen.width()` and `screen.height()` are always current, so a layout computed from them each frame survives resizing.

### 2. Cells: text, boxes and blocky shapes

The terminal is a grid of character cells. `x` is the column, `y` is the row, and `(0, 0)` is the top-left corner.

```cpp
screen.text(2, 1, "Score: 120");                         // UTF-8 text
screen.put(0, 0, U'★', Color::yellow);                   // one character
screen.hline(0, 2, screen.width());                      // ─────
screen.vline(20, 0, screen.height());                    // │
screen.box(4, 4, 30, 8, Color::cyan, clige::Border::rounded);
```

Borders: `light` (default), `heavy`, `double_`, `rounded`, `ascii`.

Formatting is plain C++20: `screen.text(2, 1, std::format("FPS: {}", fps));`

Shapes work directly on cells too. They are drawn as solid cells, or with any character you pass before the style:

```cpp
screen.fill_rect(5, 5, 28, 6, Color::blue);              // solid blue area
screen.line(0, 0, 30, 10, Color::green);                 // solid green cells
screen.circle(40, 12, 6, U'o', Color::red);              // made of red o
screen.fill_triangle(5, 20, 25, 20, 15, 12, U'#');       // made of #
```

A solid cell is filled with the style's color, so text you draw on top of it keeps that color behind it.

A cell is about twice as tall as it is wide, so a cell `circle` looks like a tall oval. For a round one use `ellipse` with `rx` twice `ry`, or draw it on pixels.

### 3. Pixels: smooth shapes

`pixels()` gives you a finer grid over the same area, with the same top-left origin and the same shape calls.

```cpp
auto px = screen.pixels();                               // 1 cell = 1 x 2 pixels

px.point(3, 3, Color::white);
px.line(0, 0, px.width() - 1, px.height() - 1, Color::green);
px.rect(10, 4, 30, 12, Color::yellow);
px.fill_rect(12, 6, 26, 8, Color::blue);
px.circle(60, 20, 12, Color::red);
px.fill_triangle(5, 30, 25, 30, 15, 18, Color::magenta);
```

| Mode | Pixels per cell | Colors | Best for |
|---|---|---|---|
| `clige::PixelMode::half` (default) | 1 × 2 | every pixel has its own color | games, filled shapes — pixels are square, so circles are round |
| `clige::PixelMode::braille` | 2 × 4 | one color per cell | plots, thin lines, highest resolution |

```cpp
auto plot = screen.pixels(clige::PixelMode::braille);
```

Cells and pixels share the same screen. Whatever you draw last wins, so draw shapes first and labels on top.

**Which grid?** Use cells when you want a character look or need to line up with text. Use pixels when you want the shape to look smooth and correctly proportioned.

### 4. Colors and styles

Anywhere a style is expected you can pass just a color:

```cpp
screen.text(2, 2, "plain");
screen.text(2, 3, "red", Color::red);
screen.text(2, 4, "custom", Color::rgb(255, 136, 0));
screen.text(2, 5, "hex", Color::hex(0x7FDBFF));
```

or a full style, naming only the parts you care about:

```cpp
screen.text(2, 7, " WARNING ", {.fg = Color::black, .bg = Color::yellow, .bold = true});
```

Style fields: `fg`, `bg`, `bold`, `dim`, `italic`, `underline`, `reverse`, `strike`.

Named colors, all under `clige::Color`: `black`, `white`, `gray`, `red`, `green`, `blue`, `yellow`, `cyan`, `magenta`, `orange`.

Text drawn without a `bg` keeps the background that is already in the cell, so labels sit naturally on filled areas.

You always work in full 24-bit color. CLIGE detects what the terminal supports and falls back to 256 or 16 colors by itself. It also honors `NO_COLOR`.

### 5. Panes and buffers: more than one drawing area

A **pane** is a rectangular part of the screen. It has its own `(0, 0)`, its own size, and everything drawn into it is clipped to it. Use panes to split the terminal into independent areas.

```cpp
auto [sidebar, rest]   = screen.split_x(24);     // 24 columns on the left, the rest on the right
auto [content, status] = rest.split_y(-1);       // negative = measured from the other edge

sidebar.box(0, 0, sidebar.width(), sidebar.height());
content.pixels().circle(20, 20, 10, Color::red);
status.text(0, 0, " ready ", {.reverse = true});
```

You can also cut a pane by hand: `auto hud = screen.pane(x, y, width, height);`

Panes are cheap handles. Make them inside the frame loop and your layout follows the terminal size for free. A pane must not outlive the screen it came from. A pane that would stick out of its parent is cut to fit.

A **buffer** is an off-screen drawing area. Draw into it once, then stamp it wherever you like. Cells of the buffer you never drew are see-through, so a buffer works as a sprite:

```cpp
clige::Buffer logo(12, 3);
logo.box(0, 0, 12, 3, Color::cyan);
logo.text(2, 1, "CLIGE", {.bold = true});

screen.draw(4, 2, logo);
screen.draw(30, 10, logo);
```

`Screen`, `Pane` and `Buffer` are all a `Canvas`, and every drawing call works on all three. Write your own drawing functions against `Canvas` and they work everywhere:

```cpp
void draw_health(clige::Canvas& where, int hp) {
    where.text(0, 0, std::format("HP {:3}", hp), hp > 20 ? Color::green : Color::red);
}
```

### 6. The keyboard

`screen.poll()` hands you the keys that were pressed, one at a time, and nothing when there are none left. It never waits. Read them all at the start of each frame:

```cpp
using clige::Key;

while (screen.open()) {
    while (auto event = screen.poll()) {
        if (event->key == Key::escape) screen.close();     // a named key
        if (event->key == Key::left)   --x;
        if (event->ch == U'q')         screen.close();     // a typed character
        if (event->ctrl && event->ch == U's') save();      // Ctrl+S
    }

    screen.clear();
    // ... draw ...
    screen.present();
}
```

A key event has these fields:

| Field | Meaning |
|---|---|
| `key` | Which key: `Key::character` for a key that types something, otherwise its name. |
| `ch` | The character that was typed, for `Key::character`; `0` for every other key. |
| `ctrl`, `alt`, `shift` | Held together with the key. |

Named keys: `enter`, `escape`, `tab`, `backspace`, `insert`, `delete_`, `home`, `end`, `page_up`, `page_down`, `up`, `down`, `left`, `right`, `f1` to `f12`.

Typed characters arrive as Unicode, with Shift already applied: Shift+A is `U'A'`, and `é` or `漢` is one event. To collect typed text in a string, use `text += clige::to_utf8(event->ch);`.

A key that is held down arrives again and again, at the keyboard's repeat rate. Terminals do not report a key being let go, so there is no "is this key down right now".

### 7. The mouse

Mouse events come out of the same `screen.poll()`, once you ask for them:

```cpp
using clige::Button;
using clige::Mouse;

screen.mouse(true);                                      // off until you ask

while (screen.open()) {
    while (auto event = screen.poll()) {
        if (event->mouse == Mouse::press && event->button == Button::left) {
            select(event->x, event->y);                  // the cell that was clicked
        }
        if (event->mouse == Mouse::scroll_up)   --first_row;
        if (event->mouse == Mouse::scroll_down) ++first_row;
    }
    // ... draw ...
}
```

| Field | Meaning |
|---|---|
| `mouse` | What happened: `press`, `release`, `move`, `scroll_up` or `scroll_down`. |
| `button` | `left`, `middle` or `right`: the button of a press or release, or the one held during a move. `Button::none` when no button is involved. |
| `x`, `y` | The cell under the pointer, counted like drawing coordinates. |
| `sub_x`, `sub_y` | Where inside that cell, from 0 to 1. See [Finer than a cell](#finer-than-a-cell). |
| `ctrl`, `alt`, `shift` | Held together with the mouse. |

An event is either a key press or a mouse event, never both: for a mouse event `key` is `Key::none`, and for a key press `mouse` is `Mouse::none`. So key checks and mouse checks can sit side by side in one loop, as above.

`move` arrives every time the pointer enters another cell, with or without a button held. Moving with a button held is a drag: `event->mouse == Mouse::move && event->button == Button::left`.

To find out **which pane** an event happened in, ask the pane. `where()` gives the position inside that pane, or nothing when the event was somewhere else:

```cpp
auto [sidebar, content] = screen.split_x(24);

while (auto event = screen.poll()) {
    if (event->mouse != Mouse::press) continue;
    if (auto at = sidebar.where(*event)) open_item(at->y);        // row inside the sidebar
    if (auto at = content.where(*event)) place_cursor(at->x, at->y);
}
```

Mouse events are off at first because, while they are on, the terminal no longer selects text with the mouse by itself. In most terminals holding Shift still selects.

#### Finer than a cell

A terminal normally says only which **cell** the pointer is in. Some terminals can say more, and `mouse_precise()` asks for that. It tells you whether it worked:

```cpp
if (!screen.mouse_precise()) screen.mouse(true);         // this terminal cannot: whole cells will do
```

- `true`: mouse events are on, and every event also knows where inside its cell the pointer is.
- `false`: this terminal cannot do it. Nothing was changed, so mouse events are still off (or still whole cells, if they were on).

Everything above works the same either way; `x` and `y` are still the cell. What you gain is the pixel under the pointer on a [pixel grid](#3-pixels-smooth-shapes):

```cpp
auto px = screen.pixels();
if (auto at = px.where(*event)) px.point(at->x, at->y, Color::red);
```

`px.where()` works without the precise mouse too; it then gives the pixel in the middle of the clicked cell. The raw numbers are in the event as `sub_x` and `sub_y`: `0` is the left (or top) edge of the cell, just under `1` the right (or bottom) edge, and `0.5`, the middle, when the terminal does not say.

`mouse_precise()` asks the terminal a question and waits for the answer, up to half a second in a terminal that does not answer at all. Call it once at the start, not every frame. `screen.mouse(true)` goes back to whole cells and `screen.mouse(false)` turns the mouse off.

### Bonus: no full screen needed

For a command line tool that just wants to print a picture or a chart and move on, draw into a buffer and print it like normal output:

```cpp
clige::Buffer chart(40, 10);
chart.pixels(clige::PixelMode::braille).line(0, 39, 79, 0, Color::green);
clige::print(chart);
```

## Widgets (step 3)

Widgets are ready-made pieces for what most programs need: a line of text, a progress bar, a menu, a field to type in, a table. They are built on the seven ideas above and add three rules:

1. **A widget is a plain value that you keep.** Make it once, outside the frame loop. Its fields are its settings and its state, so you read and change them whenever you like: `bar.value = 0.7f`, `menu.selected`, `name.text`.
2. **`draw(canvas)` draws it**, filling the canvas it is given. A widget has no position or size of its own: give it a [pane](#5-panes-and-buffers-more-than-one-drawing-area).
3. **`handle(event)` gives it a key press or a mouse event.** It returns `true` when the user made a choice: picked a row, or pressed Enter in a field.

```cpp
clige::Menu menu{.items = {"New game", "Options", "Quit"}};

screen.mouse(true);                                      // optional: widgets work with the keyboard alone
while (screen.open()) {
    while (auto event = screen.poll()) {
        if (menu.handle(*event)) start(menu.selected);   // Enter or a click picked a row
    }

    screen.clear();
    auto [side, rest] = screen.split_x(20);
    menu.draw(side);
    screen.present();
}
```

A widget takes mouse events in the place where it was last drawn, so `handle()` needs no position.

| Widget | What it is | `handle()` returns `true` when |
|---|---|---|
| `Label` | Text: aligned, wrapped. | (has no `handle`) |
| `ProgressBar` | How far along something is. | (has no `handle`) |
| `Menu` | A few rows to pick one from. | A row was picked: Enter, or a click on it. |
| `List` | Many rows, scrolling, one of them selected. | The selected row was picked: Enter, or a click on it. |
| `Input` | One line to type in. | Enter was pressed. |
| `Table` | Rows and columns with titles, scrolling. | As for `List`. |

### Label and ProgressBar

These two only show something, so they can also be made on the spot:

```cpp
clige::Label{.text = "Paused", .align = clige::Align::center, .style = {.bold = true}}.draw(header);

clige::ProgressBar{.value = 0.4f}.draw(status);
clige::ProgressBar{.value = loaded / total, .text = "loading", .color = Color::green}.draw(status);
```

| `Label` field | Meaning |
|---|---|
| `text` | What to show. Line breaks in it start a new row. |
| `align` | `Align::left` (default), `Align::center` or `Align::right`. |
| `wrap` | `true` (default): a line that is too long continues on the next row, broken between words. `false`: it is cut, and ends with `…`. |
| `style` | How the text looks. With a `bg`, the whole pane is filled with it; without one, only the cells of the text are touched. |

| `ProgressBar` field | Meaning |
|---|---|
| `value` | From `0` (empty) to `1` (full). Anything outside is treated as the nearest end. |
| `text` | Drawn in the middle of the bar, in black or white, whichever reads better on the color behind it. Empty by default. |
| `color` | The filled part. Green by default. |
| `back` | The part that is still empty. Dark gray by default. |

A label starts at the top row of its pane and leaves out the rows that do not fit. A bar covers its whole pane, however many rows that is. The end of the bar moves in eighths of a cell, so it grows smoothly even when it is short.

Both can also be drawn into a pane made on the spot: `bar.draw(status.pane(0, 0, 20, 1));`

### Menu and List

Both show rows and keep one of them selected. A `Menu` is for a few choices: a single click picks. A `List` is for many rows: it scrolls, a click only selects, and Enter (or a click on the selected row) picks.

```cpp
clige::List files{.items = names};                       // names: std::vector<std::string>

while (auto event = screen.poll()) {
    if (files.handle(*event)) open(files.items[files.selected]);
}
preview(files.selected);                                 // the selected row is always there to read
files.draw(sidebar);
```

| Field | Meaning |
|---|---|
| `items` | The rows, as text. Change them whenever you like. A row that is too long is cut, and ends with `…`. |
| `selected` | Which row is selected, counted from 0. Kept inside the rows there are by itself, so it is safe to use as an index while there are any. |
| `focused` | Whether it takes the keyboard (`true` by default). The mouse works either way. See [Several widgets](#several-widgets-who-gets-the-keys). |
| `style` | How the rows look. With a `bg`, the whole pane is filled with it. |
| `highlight` | How the selected row looks: a bar from edge to edge. Reversed colors by default. While not focused the bar is gray. |
| `top` | The first row that is shown, when the rows do not all fit. It follows the selected row by itself. |
| `drawn` | Where it was last drawn. `draw()` sets it; it is not a setting. Handy to ask whether a click was on the widget: `if (files.drawn.where(*event))`. |

Keys: Up, Down, Page Up, Page Down, Home, End move the selection; Enter picks. Keys held with Ctrl or Alt are left for your program. Mouse: a click selects (and in a `Menu`, picks); the wheel scrolls by one row, and takes the selected row along when it would leave the view. A `List` whose rows do not all fit shows a scroll bar on its right edge.

With no rows at all nothing is selected and nothing can be picked: `handle()` returns `false`.

### Input

One line of text with a cursor. It is one row high: it uses the top row of its pane.

```cpp
clige::Input name{.placeholder = "Your name"};

while (auto event = screen.poll()) {
    if (name.handle(*event)) greet(name.text);           // Enter
}
name.draw(field);
```

| Field | Meaning |
|---|---|
| `text` | What was typed, as UTF-8. Set it to fill the field in. |
| `cursor` | Where the cursor is: how many characters are in front of it. It starts after the last character, and is kept inside the text by itself. |
| `placeholder` | Shown dimmed while the field is empty. |
| `mask` | A character to show in place of every typed one, for passwords: `.mask = U'•'`. `text` still holds what was typed. |
| `focused` | Whether it takes the keyboard (`true` by default). The cursor is only shown while it does; the mouse works either way. |
| `style` | How the field looks, over its whole row. Underlined by default, so that an empty field can be seen. |
| `left` | The first character that is shown, when the text is longer than the field. It follows the cursor by itself. |
| `drawn` | Where it was last drawn. `draw()` sets it; it is not a setting. |

Keys: typing inserts at the cursor; Backspace and Delete remove; Left, Right, Home, End move the cursor; Enter makes `handle()` return `true`. Keys held with Ctrl or Alt are left for your program, and so are Up, Down, Tab and Esc. A click puts the cursor where you clicked. Text longer than the field scrolls sideways so the cursor stays in view.

The cursor is the cell it is on with its colors swapped; it does not blink. There is no selecting, copying or pasting inside the field: what your terminal pastes arrives as typed characters.

### Table

Rows and columns, with a title row that stays in place while the rows scroll.

```cpp
clige::Table table{
    .columns = {{"Name"}, {"Size", 8, clige::Align::right}, {"Changed", 12}},
    .rows = {{"README.md", "14 kB", "today"}, {"main.cpp", "2 kB", "yesterday"}},
};

while (auto event = screen.poll()) {
    if (table.handle(*event)) open(table.rows[table.selected][0]);
}
table.draw(content);
```

A column is a `clige::Column`: `{title, width, align}`. A `width` of `0` (the default) means "share what is left": the columns without a width divide the remaining space equally. There is one empty cell between two columns. Columns that do not fit are cut off on the right.

| Field | Meaning |
|---|---|
| `columns` | The columns, left to right. |
| `rows` | The rows: one text per column. A row that is too short gets empty cells. A text that is too long for its column is cut, and ends with `…`. |
| `selected` | Which row is selected, counted from 0. Kept inside the rows there are by itself. |
| `focused` | Whether it takes the keyboard (`true` by default). The mouse works either way. |
| `style` | How the rows look. With a `bg`, the room below the titles is filled with it. |
| `header` | How the title row looks, from edge to edge. Bold and underlined by default. |
| `highlight` | How the selected row looks: a bar from edge to edge. Reversed colors by default. While not focused the bar is gray. |
| `top` | The first row that is shown. It follows the selected row by itself. |
| `drawn` | Where it was last drawn, title row included. `draw()` sets it; it is not a setting. |

Keys and mouse work as in a `List`, and so does the scroll bar. A click on the title row does nothing. A table whose columns all have an empty title has no title row.

[`examples/table.cpp`](examples/table.cpp) puts an `Input` above a `Table` and filters the rows as you type.

### Several widgets: who gets the keys

Every widget takes the mouse where it was drawn. The keyboard goes only to widgets whose `focused` is `true`, which is the default, so a single widget just works. With several, say which one starts with the keys, and let `clige::focus()` move it:

```cpp
clige::Input name{.placeholder = "Name"};
clige::Input email{.placeholder = "Email", .focused = false};
clige::Menu buttons{.items = {"Save", "Cancel"}, .focused = false};

while (auto event = screen.poll()) {
    clige::focus(*event, name, email, buttons);          // Tab, Shift+Tab, or a click on one of them
    name.handle(*event);
    email.handle(*event);
    if (buttons.handle(*event)) buttons.selected == 0 ? save(name.text, email.text) : screen.close();
}
```

`focus()` takes the widgets in the order Tab should visit them, and wraps around at both ends. Call it for every event, before the widgets get the event. A focused widget shows it: an `Input` shows its cursor, and a `Menu`, `List` or `Table` shows its selected row in full color (in gray while it is not focused).

- Afterwards at most one of the widgets has the keyboard. If several said they had it (every widget starts with `focused` set), the first of them keeps it. If none had it, Tab gives it to the first and Shift+Tab to the last.
- A click on a widget gives it the keyboard, and the widget still gets the click: a click on a row of a `Menu` that did not have the keyboard picks that row. A click next to all of them changes nothing.
- It returns `true` when the keyboard went to another widget.
- Tab held with Ctrl or Alt is left for your program.
- It works with anything that has a `bool focused` and a `Pane drawn`, so your own widgets can take part.

`focus()` does not know whether a widget is still on the screen: name only the ones that are. Two widgets can also share the keyboard without it, when they use different keys: [`examples/table.cpp`](examples/table.cpp) gives the letters to an `Input` and Up and Down to a `Table`.

## API at a glance

Everything lives in namespace `clige` and comes from `#include <clige.hpp>`.

**Types**

| Type | What it is |
|---|---|
| `Screen` | The terminal. Owns the frame loop. |
| `Pane` | A rectangular part of another canvas. |
| `Buffer` | An off-screen canvas you can stamp or print. |
| `Canvas` | The common base of the three above — anything you can draw on. |
| `Pixels` | A finer drawing grid over a canvas, returned by `pixels()`. |
| `Color`, `Style` | How things look. |
| `Event` | One thing the user did: a key press or a mouse event. |
| `Key`, `Mouse`, `Button` | Which key it was; what the mouse did; which mouse button. |
| `Point` | A position: `x` and `y`. |

**Screen only**

| Call | Does |
|---|---|
| `Screen screen;` | Take over the terminal. Restored automatically. |
| `screen.open()` | `true` until the program is asked to quit. |
| `screen.close()` | Make `open()` return `false`. |
| `screen.present()` | Show the frame and hold the frame rate. |
| `screen.poll()` | The next key press or mouse event, or nothing. Never waits. |
| `screen.mouse(on)` | Turn mouse events on or off, with positions in whole cells. Off at first. |
| `screen.mouse_precise()` | Turn mouse events on with positions finer than a cell. `false`, and nothing changes, when the terminal cannot. |
| `screen.fps(n)` | Frame rate cap. Default 60, `0` = unlimited. |
| `screen.dt()` | Seconds since the previous frame. |

**Any canvas** — coordinates in cells

| Call | Does |
|---|---|
| `width()`, `height()` | Size in cells. |
| `clear()` | Reset every cell. |
| `put(x, y, ch, style)` | One character. |
| `text(x, y, str, style)` | A line of UTF-8 text. |
| `hline(x, y, length, style)` | Horizontal line. |
| `vline(x, y, length, style)` | Vertical line. |
| `box(x, y, w, h, style, border)` | Border frame. |
| `draw(x, y, buffer)` | Stamp a buffer. |
| `pane(x, y, w, h)` | Cut out a pane. |
| `split_x(n)`, `split_y(n)` | Split into two panes. |
| `pixels(mode)` | Get the pixel grid. |
| `where(event)` | Where on this canvas a mouse event happened, or nothing. |
| `pixels(mode).where(event)` | The same, as a pixel of the pixel grid. |

**Shapes** — the same calls on a canvas (in cells) and on `Pixels` (in pixels)

| Call | Does |
|---|---|
| `point(x, y, …)` | One cell or pixel. |
| `line(x0, y0, x1, y1, …)` | Line. |
| `rect` / `fill_rect(x, y, w, h, …)` | Rectangle. |
| `circle` / `fill_circle(cx, cy, r, …)` | Circle. |
| `ellipse` / `fill_ellipse(cx, cy, rx, ry, …)` | Ellipse. |
| `triangle` / `fill_triangle(x0, y0, x1, y1, x2, y2, …)` | Triangle. |
| `polygon` / `fill_polygon(points, …)` | Any polygon. |

The `…` is what the shape is drawn with:

- on a canvas: an optional character, then an optional style — `circle(40, 12, 6)` (solid), `circle(40, 12, 6, Color::red)` (solid red), `circle(40, 12, 6, U'o', Color::red)` (made of red `o`)
- on `Pixels`: a color — `circle(60, 20, 12, Color::red)`; `width()` and `height()` there are in pixels

Optional arguments always come last, and the style is the last of them — except `box`, where the border kind follows the style.

**Widgets** — plain values; name the fields you need

| Call | Does |
|---|---|
| `Label{.text, .align, .wrap, .style}.draw(canvas)` | Text, aligned and wrapped, from the top row of the canvas down. |
| `ProgressBar{.value, .text, .color, .back}.draw(canvas)` | A bar over the whole canvas, filled from the left up to `value` (0 to 1). |
| `Align` | `left`, `center` or `right`. |
| `Menu{.items, .selected, .focused, .style, .highlight}` | A few rows to pick one from. Keep it outside the frame loop. |
| `List{.items, .selected, .focused, .style, .highlight}` | Many rows, scrolling, with a scroll bar. Keep it outside the frame loop. |
| `menu.handle(event)` / `list.handle(event)` → `bool` | Give it a key press or a mouse event. `true` when a row was picked; `selected` is that row. |
| `menu.draw(canvas)` / `list.draw(canvas)` | Draw the rows from the top of the canvas down, and remember where for the mouse. |
| `Input{.text, .cursor, .placeholder, .mask, .focused, .style}` | One line to type in. Keep it outside the frame loop. |
| `input.handle(event)` → `bool` | Give it a key press or a mouse event. `true` when Enter was pressed; `text` is what was typed. |
| `input.draw(canvas)` | Draw the field on the top row of the canvas, and remember where for the mouse. |
| `Table{.columns, .rows, .selected, .focused, .style, .header, .highlight}` | Rows and columns under a title row, scrolling. Keep it outside the frame loop. |
| `Column{title, width, align}` | One column of a table. A `width` of 0 shares the room that is left. |
| `table.handle(event)` → `bool` | Give it a key press or a mouse event. `true` when the selected row was picked. |
| `table.draw(canvas)` | Draw the titles and the rows, and remember where for the mouse. |
| `focus(event, a, b, c)` → `bool` | Move the keyboard between widgets: Tab, Shift+Tab, or a click on one. `true` when it moved. |

**Text helpers**

| Call | Does |
|---|---|
| `clige::text_width(str)` | How many cells a UTF-8 string takes on screen. |
| `clige::to_utf8(ch)` | One character as UTF-8 text. |
| `clige::print(buffer)` | Print a buffer like normal output, no screen needed. |

## Good to know

- Coordinates are whole numbers, start at 0, and grow right and down.
- Drawing partly or fully outside a canvas is fine; the outside part is dropped.
- `Screen` needs a real terminal. If output is redirected to a file or a pipe, creating one throws `clige::Error`.
- Use one `Screen` at a time, from one thread. Creating a second one while the first exists throws `clige::Error`.
- Ctrl+C makes `screen.open()` return false so your loop ends normally. A second Ctrl+C stops the program at once. Either way, and also after a crash, the terminal is put back.
- Wide characters (CJK, emoji) take two cells; `clige::text_width(str)` tells you how many cells a string needs. Character widths are a close approximation of the Unicode tables, and combining marks (accents added as separate characters) are not drawn.
- While a screen is up, typed keys are not shown by the terminal; they only go to `screen.poll()`. Keys you never read are thrown away when the screen is gone, so they do not end up in the shell.
- Ctrl+C is not a key event: it ends the loop, as above. Every other Ctrl combination is one, including Ctrl+Z, Ctrl+S and Ctrl+Q, which do not stop or pause the program while a screen is up. Ctrl+\ stops the program at once.
- The Escape key arrives about 50 ms after it is pressed. Terminals send the named keys as an Escape followed by more, so CLIGE has to wait a moment to tell the two apart.
- What the terminal does not send cannot be reported: many terminals keep some keys for themselves (F11, Ctrl+Tab), and some combinations look the same to a program (Ctrl+I and Tab, Ctrl+M and Enter).
- Key and mouse events need the keyboard to be a terminal. If standard input is redirected from a file or a pipe, `poll()` simply never has an event.
- Mouse positions are whole cells unless `mouse_precise()` succeeded. Which terminals can do that differs: for a program run from Windows through WSL, WezTerm can and Windows Terminal 1.25 cannot. It can also change when the program runs inside tmux, screen or over a remote connection, so always look at what it returns.
- Double clicks are not detected for you, and a sideways wheel and extra mouse buttons are not reported.
- Mouse reports are turned off again when the screen is gone, also after a crash, so the shell never gets them.

## Roadmap

CLIGE is built in steps. Each step is usable on its own.

- [x] **Step 1 — Drawing.** Screen, cells, pixels, colors, panes, buffers. Done on Linux; macOS still to be tried.
- [x] **Step 2 — Input.** Keyboard and mouse, read from the same frame loop. Done on Linux; macOS still to be tried.
- [x] **Step 3 — Widgets.** Ready-made pieces that draw into any canvas: labels, progress bars, lists and menus, text input, tables. Done on Linux; macOS still to be tried.
- [ ] **Later — Windows.** Same API, no code changes for users.

## License

Not chosen yet.
