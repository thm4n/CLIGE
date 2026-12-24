// Small shared types used by the rest of CLIGE.

#pragma once

#include <stdexcept>

namespace clige {

/// A position. Used for polygon corners and for where the mouse is.
struct Point {
    int x = 0;
    int y = 0;

    friend constexpr bool operator==(const Point&, const Point&) noexcept = default;
};

/// Line style of a `box()`.
enum class Border {
    light,    // ┌─┐
    heavy,    // ┏━┓
    double_,  // ╔═╗
    rounded,  // ╭─╮
    ascii,    // +-+
};

/// How many pixels `pixels()` packs into one character cell.
enum class PixelMode {
    half,     // 1 x 2 pixels per cell, every pixel has its own color
    braille,  // 2 x 4 pixels per cell, one color per cell
};

/// Thrown when CLIGE cannot do what was asked, e.g. creating a `Screen`
/// while the output is not a terminal.
class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Internal. Not part of the public API.
namespace detail {

struct Grid;
struct Access;

// A rectangle of cells inside a grid. This is all a canvas really is.
struct Area {
    Grid* grid = nullptr;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// Stands for "no character given: paint the whole cell". It is not a real
// character (it lies just past the end of Unicode).
inline constexpr char32_t solid = 0x110000;

}  // namespace detail

}  // namespace clige
