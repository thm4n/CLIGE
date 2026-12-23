// Pixels: the finer grid, in half-block and braille mode.

#include <algorithm>

#include "test.hpp"

using clige::Buffer;
using clige::Color;
using clige::PixelMode;
using clige::Pixels;
using clige::Point;
using clige::Style;

namespace {

using Picture = std::vector<std::string>;

// The same picture format as the pixel helpers: '#' for drawn, '.' for empty.
Picture cells_as_pixels(const Buffer& buffer) {
    Picture rows = test::rows(buffer);
    for (std::string& row : rows) std::replace(row.begin(), row.end(), ' ', '.');
    return rows;
}

// Draw the same shape three ways - on cells, on half-block pixels and on
// braille pixels - and check that all three give the same picture.
template <class OnCells, class OnPixels>
void check_same_on_every_grid(const char* file, int line, OnCells&& on_cells, OnPixels&& on_pixels) {
    constexpr int width = 16;
    constexpr int height = 16;

    Buffer cells(width, height);
    on_cells(cells);
    const Picture expected = cells_as_pixels(cells);

    Buffer half(width, height / 2);
    Pixels half_pixels = half.pixels(PixelMode::half);
    on_pixels(half_pixels);
    if (!(test::half_pixels(half) == expected)) {
        test::fail(file, line,
                   "half-block pixels differ from cells\n      actual:   " + test::show(test::half_pixels(half)) +
                       "\n      expected: " + test::show(expected));
    }

    Buffer braille(width / 2, height / 4);
    Pixels braille_pixels = braille.pixels(PixelMode::braille);
    on_pixels(braille_pixels);
    if (!(test::braille_pixels(braille) == expected)) {
        test::fail(file, line,
                   "braille pixels differ from cells\n      actual:   " + test::show(test::braille_pixels(braille)) +
                       "\n      expected: " + test::show(expected));
    }
}

#define CHECK_SAME_ON_EVERY_GRID(on_cells, on_pixels) check_same_on_every_grid(__FILE__, __LINE__, on_cells, on_pixels)

const std::vector<Point> star{{8, 0}, {10, 6}, {15, 6}, {11, 9}, {13, 15}, {8, 11}, {3, 15}, {5, 9}, {0, 6}, {6, 6}};

}  // namespace

// ---- size -----------------------------------------------------------------------

TEST(half_mode_has_two_pixels_per_cell) {
    Buffer buffer(4, 3);
    const Pixels px = buffer.pixels();
    CHECK_EQ(px.width(), 4);
    CHECK_EQ(px.height(), 6);
    CHECK(px.mode() == PixelMode::half);
}

TEST(braille_mode_has_eight_pixels_per_cell) {
    Buffer buffer(4, 3);
    const Pixels px = buffer.pixels(PixelMode::braille);
    CHECK_EQ(px.width(), 8);
    CHECK_EQ(px.height(), 12);
    CHECK(px.mode() == PixelMode::braille);
}

// ---- half-block pixels ------------------------------------------------------------

TEST(half_top_pixel_is_an_upper_half_block) {
    Buffer buffer(2, 1);
    buffer.pixels().point(0, 0, Color::red);
    CHECK_EQ(test::ch(buffer, 0, 0), U'▀');
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::red));
    CHECK(!test::style(buffer, 0, 0).bg);
    CHECK_EQ(test::ch(buffer, 1, 0), U' ');
}

TEST(half_bottom_pixel_is_a_lower_half_block) {
    Buffer buffer(2, 1);
    buffer.pixels().point(1, 1, Color::green);
    CHECK_EQ(test::ch(buffer, 1, 0), U'▄');
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::green));
    CHECK(!test::style(buffer, 1, 0).bg);
}

TEST(half_two_pixels_of_one_cell_keep_their_own_colors) {
    Buffer first_top(1, 1);
    first_top.pixels().point(0, 0, Color::red);
    first_top.pixels().point(0, 1, Color::blue);

    Buffer first_bottom(1, 1);
    first_bottom.pixels().point(0, 1, Color::blue);
    first_bottom.pixels().point(0, 0, Color::red);

    for (const Buffer* buffer : {&first_top, &first_bottom}) {
        CHECK_EQ(test::ch(*buffer, 0, 0), U'▀');
        CHECK_EQ(test::style(*buffer, 0, 0).fg, std::optional<Color>(Color::red));
        CHECK_EQ(test::style(*buffer, 0, 0).bg, std::optional<Color>(Color::blue));
    }
}

TEST(half_two_pixels_of_the_same_color_make_a_full_block) {
    Buffer buffer(1, 1);
    buffer.pixels().point(0, 0, Color::red);
    buffer.pixels().point(0, 1, Color::red);
    CHECK_EQ(test::ch(buffer, 0, 0), U'█');
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::red));
}

TEST(half_recoloring_one_pixel_keeps_the_other) {
    Buffer buffer(1, 1);
    Pixels px = buffer.pixels();
    px.point(0, 0, Color::red);
    px.point(0, 1, Color::red);   // full block
    px.point(0, 0, Color::blue);  // top changes, bottom stays red
    CHECK_EQ(test::ch(buffer, 0, 0), U'▀');
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::blue));
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::red));

    px.point(0, 1, Color::green);  // bottom changes, top stays blue
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::blue));
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::green));
}

TEST(half_pixel_on_a_colored_cell_keeps_that_color_in_the_other_half) {
    Buffer buffer(1, 1);
    buffer.fill_rect(0, 0, 1, 1, Color::blue);
    buffer.pixels().point(0, 1, Color::red);
    // top stays blue, bottom is red
    CHECK_EQ(test::ch(buffer, 0, 0), U'▀');
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::blue));
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::red));
}

TEST(half_pixels_outside_are_ignored) {
    Buffer buffer(2, 2);
    Pixels px = buffer.pixels();
    px.point(-1, 0, Color::red);
    px.point(0, -1, Color::red);
    px.point(2, 0, Color::red);
    px.point(0, 4, Color::red);
    CHECK_ROWS(buffer, "  ", "  ");
}

// ---- braille pixels ---------------------------------------------------------------

TEST(braille_each_dot_has_its_own_bit) {
    const struct {
        int x, y;
        char32_t expected;
    } dots[] = {
        {0, 0, 0x2801}, {1, 0, 0x2808}, {0, 1, 0x2802}, {1, 1, 0x2810},
        {0, 2, 0x2804}, {1, 2, 0x2820}, {0, 3, 0x2840}, {1, 3, 0x2880},
    };
    for (const auto& dot : dots) {
        Buffer buffer(1, 1);
        buffer.pixels(PixelMode::braille).point(dot.x, dot.y, Color::white);
        CHECK_EQ(test::ch(buffer, 0, 0), dot.expected);
    }
}

TEST(braille_dots_in_one_cell_add_up) {
    Buffer buffer(1, 1);
    Pixels px = buffer.pixels(PixelMode::braille);
    px.point(0, 0, Color::white);
    px.point(1, 3, Color::white);
    CHECK_EQ(test::ch(buffer, 0, 0), char32_t{0x2881});

    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 2; ++x) px.point(x, y, Color::white);
    }
    CHECK_EQ(test::ch(buffer, 0, 0), char32_t{0x28FF});
}

TEST(braille_pixels_land_in_the_right_cell) {
    Buffer buffer(3, 2);
    buffer.pixels(PixelMode::braille).point(5, 6, Color::white);  // cell (2, 1), dot (1, 2)
    CHECK_EQ(test::ch(buffer, 2, 1), char32_t{0x2820});
    CHECK_EQ(test::ch(buffer, 0, 0), U' ');
}

TEST(braille_cell_takes_the_last_color) {
    Buffer buffer(1, 1);
    Pixels px = buffer.pixels(PixelMode::braille);
    px.point(0, 0, Color::red);
    px.point(1, 1, Color::green);
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::green));
}

TEST(braille_keeps_the_background_of_the_cell) {
    Buffer buffer(1, 1);
    buffer.fill_rect(0, 0, 1, 1, Color::blue);
    buffer.pixels(PixelMode::braille).point(0, 0, Color::white);
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::blue));
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::white));
}

TEST(braille_pixels_outside_are_ignored) {
    Buffer buffer(1, 1);
    Pixels px = buffer.pixels(PixelMode::braille);
    px.point(-1, 0, Color::red);
    px.point(2, 0, Color::red);
    px.point(0, 4, Color::red);
    CHECK_ROWS(buffer, " ");
}

// ---- pixels and cells share the canvas ----------------------------------------------

TEST(text_drawn_after_pixels_replaces_them) {
    Buffer buffer(3, 1);
    buffer.pixels().fill_rect(0, 0, 3, 2, Color::red);
    buffer.text(1, 0, "x");
    CHECK_ROWS(buffer, "█x█");
}

TEST(pixels_drawn_after_text_replace_it) {
    Buffer buffer(3, 1);
    buffer.text(0, 0, "abc");
    buffer.pixels().point(1, 0, Color::red);
    CHECK_ROWS(buffer, "a▀c");

    buffer.pixels(PixelMode::braille).point(0, 0, Color::red);
    CHECK_EQ(test::ch(buffer, 0, 0), char32_t{0x2801});
}

TEST(pixels_of_a_pane_stay_inside_the_pane) {
    Buffer buffer(4, 2);
    clige::Pane pane = buffer.pane(1, 0, 2, 1);
    Pixels px = pane.pixels();
    CHECK_EQ(px.width(), 2);
    CHECK_EQ(px.height(), 2);
    px.fill_rect(-5, -5, 20, 20, Color::red);
    CHECK_ROWS(buffer, " ██ ", "    ");
}

// ---- shapes: the same picture on cells, half-blocks and braille -----------------------

TEST(point_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.point(5, 9, U'#'); }, [](Pixels& p) { p.point(5, 9, Color::red); });
}

TEST(line_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.line(1, 2, 14, 11, U'#'); },
                             [](Pixels& p) { p.line(1, 2, 14, 11, Color::red); });
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.line(-4, 13, 20, -2, U'#'); },
                             [](Pixels& p) { p.line(-4, 13, 20, -2, Color::red); });
}

TEST(rect_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.rect(2, 3, 9, 7, U'#'); },
                             [](Pixels& p) { p.rect(2, 3, 9, 7, Color::red); });
}

TEST(fill_rect_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.fill_rect(2, 3, 9, 7, U'#'); },
                             [](Pixels& p) { p.fill_rect(2, 3, 9, 7, Color::red); });
}

TEST(circle_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.circle(7, 8, 6, U'#'); },
                             [](Pixels& p) { p.circle(7, 8, 6, Color::red); });
}

TEST(fill_circle_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.fill_circle(7, 8, 6, U'#'); },
                             [](Pixels& p) { p.fill_circle(7, 8, 6, Color::red); });
}

TEST(ellipse_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.ellipse(8, 7, 7, 3, U'#'); },
                             [](Pixels& p) { p.ellipse(8, 7, 7, 3, Color::red); });
}

TEST(fill_ellipse_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.fill_ellipse(8, 7, 7, 3, U'#'); },
                             [](Pixels& p) { p.fill_ellipse(8, 7, 7, 3, Color::red); });
}

TEST(triangle_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.triangle(1, 1, 14, 5, 6, 14, U'#'); },
                             [](Pixels& p) { p.triangle(1, 1, 14, 5, 6, 14, Color::red); });
}

TEST(fill_triangle_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.fill_triangle(1, 1, 14, 5, 6, 14, U'#'); },
                             [](Pixels& p) { p.fill_triangle(1, 1, 14, 5, 6, 14, Color::red); });
}

TEST(polygon_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.polygon(star, U'#'); }, [](Pixels& p) { p.polygon(star, Color::red); });
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.polygon({{1, 1}, {14, 5}, {6, 14}}, U'#'); },
                             [](Pixels& p) { p.polygon({{1, 1}, {14, 5}, {6, 14}}, Color::red); });
}

TEST(fill_polygon_matches_on_every_grid) {
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.fill_polygon(star, U'#'); },
                             [](Pixels& p) { p.fill_polygon(star, Color::red); });
    CHECK_SAME_ON_EVERY_GRID([](Buffer& c) { c.fill_polygon({{1, 1}, {14, 5}, {6, 14}}, U'#'); },
                             [](Pixels& p) { p.fill_polygon({{1, 1}, {14, 5}, {6, 14}}, Color::red); });
}

TEST(pixel_shapes_use_the_color) {
    Buffer buffer(8, 4);
    buffer.pixels().fill_circle(4, 4, 3, Color::orange);
    CHECK_EQ(test::ch(buffer, 4, 2), U'█');
    CHECK_EQ(test::style(buffer, 4, 2).fg, std::optional<Color>(Color::orange));

    buffer.clear();
    buffer.pixels(PixelMode::braille).fill_circle(8, 8, 6, Color::cyan);
    CHECK_EQ(test::ch(buffer, 4, 2), char32_t{0x28FF});
    CHECK_EQ(test::style(buffer, 4, 2).fg, std::optional<Color>(Color::cyan));
}
