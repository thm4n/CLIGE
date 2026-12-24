// Widgets: ready-made pieces that draw into any canvas.
//
// A widget is a plain value. Its fields are its settings; name the ones you
// care about and leave the rest:
//
//     clige::Label{.text = "Paused", .align = clige::Align::center}.draw(header);
//
// `draw(canvas)` fills the canvas it is given. A widget has no position or
// size of its own: give it a pane.

#pragma once

#include <string>

#include <clige/canvas.hpp>
#include <clige/color.hpp>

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

}  // namespace clige
