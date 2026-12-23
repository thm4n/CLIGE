// Canvas: shapes drawn directly on cells.

#include <algorithm>

#include "test.hpp"

using clige::Buffer;
using clige::Color;
using clige::Point;
using clige::Style;

namespace {

// Draw into a fresh buffer and return its picture.
template <class Draw>
std::vector<std::string> picture(int width, int height, Draw&& draw) {
    Buffer buffer(width, height);
    draw(buffer);
    return test::rows(buffer);
}

using Picture = std::vector<std::string>;

}  // namespace

// ---- how a shape is drawn: character and style ----------------------------------

TEST(a_shape_with_a_character_is_made_of_that_character) {
    Buffer buffer(3, 1);
    buffer.point(1, 0, U'o', {.fg = Color::red, .bold = true});
    CHECK_ROWS(buffer, " o ");
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::red));
    CHECK(test::style(buffer, 1, 0).bold);
}

TEST(a_shape_without_character_or_color_is_a_block) {
    Buffer buffer(3, 1);
    buffer.point(1, 0);
    CHECK_ROWS(buffer, " █ ");
    CHECK(!test::style(buffer, 1, 0).fg);
}

TEST(a_shape_with_only_a_color_fills_the_cell_with_it) {
    Buffer buffer(3, 1);
    buffer.point(1, 0, Color::red);
    CHECK_EQ(test::ch(buffer, 1, 0), U' ');
    CHECK_EQ(test::style(buffer, 1, 0).bg, std::optional<Color>(Color::red));
    CHECK(!test::style(buffer, 1, 0).fg);
}

TEST(a_shape_with_a_background_style_fills_the_cell_with_it) {
    Buffer buffer(3, 1);
    buffer.point(1, 0, {.fg = Color::red, .bg = Color::blue});
    CHECK_EQ(test::ch(buffer, 1, 0), U' ');
    CHECK_EQ(test::style(buffer, 1, 0).bg, std::optional<Color>(Color::blue));
}

TEST(text_on_a_solid_shape_keeps_the_shape_color_behind_it) {
    Buffer buffer(5, 1);
    buffer.fill_rect(0, 0, 5, 1, Color::blue);
    buffer.text(1, 0, "hi", Color::white);
    CHECK_ROWS(buffer, " hi  ");
    CHECK_EQ(test::style(buffer, 1, 0).bg, std::optional<Color>(Color::blue));
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::white));
}

// ---- point ----------------------------------------------------------------------

TEST(point_draws_one_cell) {
    CHECK_EQ(picture(3, 2, [](Buffer& b) { b.point(2, 1, U'#'); }), (Picture{"   ", "  #"}));
}

TEST(point_outside_is_ignored) {
    CHECK_EQ(picture(2, 1, [](Buffer& b) {
                 b.point(-1, 0, U'#');
                 b.point(2, 0, U'#');
                 b.point(0, 5, U'#');
             }),
             (Picture{"  "}));
}

// ---- line -----------------------------------------------------------------------

TEST(line_horizontal_and_vertical) {
    CHECK_EQ(picture(4, 1, [](Buffer& b) { b.line(0, 0, 3, 0, U'#'); }), (Picture{"####"}));
    CHECK_EQ(picture(1, 3, [](Buffer& b) { b.line(0, 0, 0, 2, U'#'); }), (Picture{"#", "#", "#"}));
}

TEST(line_diagonal) {
    CHECK_EQ(picture(4, 4, [](Buffer& b) { b.line(0, 0, 3, 3, U'#'); }),
             (Picture{"#   ", " #  ", "  # ", "   #"}));
    CHECK_EQ(picture(4, 4, [](Buffer& b) { b.line(3, 0, 0, 3, U'#'); }),
             (Picture{"   #", "  # ", " #  ", "#   "}));
}

TEST(line_at_a_shallow_angle) {
    CHECK_EQ(picture(6, 3, [](Buffer& b) { b.line(0, 0, 5, 2, U'#'); }),
             (Picture{"##    ", "  ##  ", "    ##"}));
}

TEST(line_at_a_steep_angle) {
    CHECK_EQ(picture(3, 6, [](Buffer& b) { b.line(0, 0, 2, 5, U'#'); }),
             (Picture{"#  ", "#  ", " # ", " # ", "  #", "  #"}));
}

TEST(a_line_to_itself_is_one_point) {
    CHECK_EQ(picture(3, 1, [](Buffer& b) { b.line(1, 0, 1, 0, U'#'); }), (Picture{" # "}));
}

TEST(a_line_is_the_same_from_either_end) {
    const int ends[][4] = {{0, 0, 7, 3}, {0, 5, 7, 0}, {1, 0, 2, 5}, {7, 5, 0, 4}, {3, 0, 3, 5}, {0, 2, 7, 2}};
    for (const auto& e : ends) {
        const Picture forward = picture(8, 6, [&](Buffer& b) { b.line(e[0], e[1], e[2], e[3], U'#'); });
        const Picture backward = picture(8, 6, [&](Buffer& b) { b.line(e[2], e[3], e[0], e[1], U'#'); });
        CHECK_EQ(forward, backward);
    }
}

TEST(a_line_is_clipped_to_the_canvas) {
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.line(-3, -3, 5, 5, U'#'); }), (Picture{"#  ", " # ", "  #"}));
    CHECK_EQ(picture(3, 1, [](Buffer& b) { b.line(-1000000000, 0, 1000000000, 0, U'#'); }), (Picture{"###"}));
}

TEST(a_line_outside_the_canvas_draws_nothing) {
    CHECK_EQ(picture(2, 2, [](Buffer& b) {
                 b.line(-5, -1, 5, -1, U'#');
                 b.line(2, 0, 9, 9, U'#');
                 b.line(0, 2, 1, 7, U'#');
             }),
             (Picture{"  ", "  "}));
}

// ---- rect -----------------------------------------------------------------------

TEST(rect_draws_an_outline) {
    CHECK_EQ(picture(4, 3, [](Buffer& b) { b.rect(0, 0, 4, 3, U'#'); }), (Picture{"####", "#  #", "####"}));
    CHECK_EQ(picture(5, 4, [](Buffer& b) { b.rect(1, 1, 3, 2, U'#'); }),
             (Picture{"     ", " ### ", " ### ", "     "}));
}

TEST(small_rects) {
    CHECK_EQ(picture(2, 2, [](Buffer& b) { b.rect(0, 0, 1, 1, U'#'); }), (Picture{"# ", "  "}));
    CHECK_EQ(picture(3, 2, [](Buffer& b) { b.rect(0, 0, 3, 1, U'#'); }), (Picture{"###", "   "}));
    CHECK_EQ(picture(2, 3, [](Buffer& b) { b.rect(0, 0, 1, 3, U'#'); }), (Picture{"# ", "# ", "# "}));
}

TEST(a_rect_with_no_size_draws_nothing) {
    CHECK_EQ(picture(2, 2, [](Buffer& b) {
                 b.rect(0, 0, 0, 2, U'#');
                 b.rect(0, 0, 2, -1, U'#');
                 b.fill_rect(0, 0, 0, 2, U'#');
                 b.fill_rect(0, 0, 2, -1, U'#');
             }),
             (Picture{"  ", "  "}));
}

TEST(fill_rect_fills_an_area) {
    CHECK_EQ(picture(4, 3, [](Buffer& b) { b.fill_rect(1, 0, 2, 2, U'#'); }), (Picture{" ## ", " ## ", "    "}));
}

TEST(rects_are_clipped) {
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.fill_rect(-1, -1, 3, 3, U'#'); }), (Picture{"## ", "## ", "   "}));
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.rect(1, 1, 5, 5, U'#'); }), (Picture{"   ", " ##", " # "}));
    CHECK_EQ(picture(2, 2, [](Buffer& b) { b.fill_rect(-1000000000, -1000000000, 2000000000, 2000000000, U'#'); }),
             (Picture{"##", "##"}));
}

// ---- circle ---------------------------------------------------------------------

TEST(circles_of_small_radii) {
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.fill_circle(1, 1, 0, U'#'); }), (Picture{"   ", " # ", "   "}));
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.circle(1, 1, 0, U'#'); }), (Picture{"   ", " # ", "   "}));
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.fill_circle(1, 1, 1, U'#'); }), (Picture{"###", "###", "###"}));
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.circle(1, 1, 1, U'#'); }), (Picture{"###", "# #", "###"}));
}

TEST(fill_circle_is_round) {
    CHECK_EQ(picture(5, 5, [](Buffer& b) { b.fill_circle(2, 2, 2, U'#'); }),
             (Picture{" ### ", "#####", "#####", "#####", " ### "}));
    CHECK_EQ(picture(7, 7, [](Buffer& b) { b.fill_circle(3, 3, 3, U'#'); }),
             (Picture{"  ###  ", " ##### ", "#######", "#######", "#######", " ##### ", "  ###  "}));
}

TEST(circle_is_the_edge_of_fill_circle) {
    CHECK_EQ(picture(5, 5, [](Buffer& b) { b.circle(2, 2, 2, U'#'); }),
             (Picture{" ### ", "#   #", "#   #", "#   #", " ### "}));
    CHECK_EQ(picture(7, 7, [](Buffer& b) { b.circle(3, 3, 3, U'#'); }),
             (Picture{"  ###  ", " #   # ", "#     #", "#     #", "#     #", " #   # ", "  ###  "}));
}

TEST(a_circle_with_negative_radius_draws_nothing) {
    CHECK_EQ(picture(3, 3, [](Buffer& b) {
                 b.circle(1, 1, -1, U'#');
                 b.fill_circle(1, 1, -1, U'#');
             }),
             (Picture{"   ", "   ", "   "}));
}

TEST(circles_are_clipped) {
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.fill_circle(0, 0, 2, U'#'); }), (Picture{"###", "###", "## "}));
    // Far too big for the canvas: must finish at once and cover everything.
    CHECK_EQ(picture(3, 2, [](Buffer& b) { b.fill_circle(1, 1, 1000000, U'#'); }), (Picture{"###", "###"}));
    CHECK_EQ(picture(3, 2, [](Buffer& b) { b.circle(1, 1, 1000000, U'#'); }), (Picture{"   ", "   "}));
}

// ---- ellipse --------------------------------------------------------------------

TEST(fill_ellipse_and_ellipse) {
    CHECK_EQ(picture(7, 3, [](Buffer& b) { b.fill_ellipse(3, 1, 3, 1, U'#'); }),
             (Picture{" ##### ", "#######", " ##### "}));
    CHECK_EQ(picture(7, 3, [](Buffer& b) { b.ellipse(3, 1, 3, 1, U'#'); }),
             (Picture{" ##### ", "#     #", " ##### "}));
}

TEST(a_flat_ellipse_is_a_line) {
    CHECK_EQ(picture(5, 3, [](Buffer& b) { b.ellipse(2, 1, 2, 0, U'#'); }), (Picture{"     ", "#####", "     "}));
    CHECK_EQ(picture(3, 5, [](Buffer& b) { b.fill_ellipse(1, 2, 0, 2, U'#'); }),
             (Picture{" # ", " # ", " # ", " # ", " # "}));
}

TEST(an_ellipse_with_a_negative_radius_draws_nothing) {
    CHECK_EQ(picture(3, 3, [](Buffer& b) {
                 b.ellipse(1, 1, -1, 1, U'#');
                 b.fill_ellipse(1, 1, 1, -1, U'#');
             }),
             (Picture{"   ", "   ", "   "}));
}

TEST(a_circle_is_an_ellipse_with_equal_radii) {
    CHECK_EQ(picture(11, 11, [](Buffer& b) { b.circle(5, 5, 4, U'#'); }),
             picture(11, 11, [](Buffer& b) { b.ellipse(5, 5, 4, 4, U'#'); }));
    CHECK_EQ(picture(11, 11, [](Buffer& b) { b.fill_circle(5, 5, 4, U'#'); }),
             picture(11, 11, [](Buffer& b) { b.fill_ellipse(5, 5, 4, 4, U'#'); }));
}

// ---- triangle -------------------------------------------------------------------

TEST(triangle_draws_three_edges) {
    CHECK_EQ(picture(5, 5, [](Buffer& b) { b.triangle(0, 0, 4, 0, 0, 4, U'#'); }),
             (Picture{"#####", "#  # ", "# #  ", "##   ", "#    "}));
}

TEST(fill_triangle_fills_between_the_edges) {
    CHECK_EQ(picture(5, 5, [](Buffer& b) { b.fill_triangle(0, 0, 4, 0, 0, 4, U'#'); }),
             (Picture{"#####", "#### ", "###  ", "##   ", "#    "}));
    CHECK_EQ(picture(5, 3, [](Buffer& b) { b.fill_triangle(2, 0, 0, 2, 4, 2, U'#'); }),
             (Picture{"  #  ", " ### ", "#####"}));
}

TEST(a_filled_triangle_covers_its_own_outline) {
    const int corners[][6] = {
        {0, 0, 11, 3, 4, 9}, {5, 0, 0, 9, 11, 7}, {0, 9, 11, 9, 6, 0}, {2, 2, 9, 2, 2, 8}, {0, 0, 11, 9, 1, 8},
    };
    for (const auto& c : corners) {
        Buffer outline(12, 10);
        Buffer filled(12, 10);
        outline.triangle(c[0], c[1], c[2], c[3], c[4], c[5], U'#');
        filled.fill_triangle(c[0], c[1], c[2], c[3], c[4], c[5], U'#');
        for (int y = 0; y < 10; ++y) {
            for (int x = 0; x < 12; ++x) {
                if (test::ch(outline, x, y) == U'#') CHECK_EQ(test::ch(filled, x, y), U'#');
            }
        }
    }
}

TEST(thin_triangles) {
    CHECK_EQ(picture(3, 1, [](Buffer& b) { b.fill_triangle(1, 0, 1, 0, 1, 0, U'#'); }), (Picture{" # "}));
    CHECK_EQ(picture(4, 1, [](Buffer& b) { b.fill_triangle(0, 0, 3, 0, 1, 0, U'#'); }), (Picture{"####"}));
}

TEST(triangles_are_clipped) {
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.fill_triangle(-10, -10, 20, -10, -10, 20, U'#'); }),
             (Picture{"###", "###", "###"}));
    CHECK_EQ(picture(3, 3, [](Buffer& b) { b.fill_triangle(5, 5, 9, 5, 5, 9, U'#'); }),
             (Picture{"   ", "   ", "   "}));
}

// ---- polygon --------------------------------------------------------------------

TEST(polygon_connects_the_points_and_closes) {
    CHECK_EQ(picture(4, 3, [](Buffer& b) { b.polygon({{0, 0}, {3, 0}, {3, 2}, {0, 2}}, U'#'); }),
             (Picture{"####", "#  #", "####"}));
}

TEST(polygons_with_few_points) {
    CHECK_EQ(picture(3, 1, [](Buffer& b) { b.polygon(std::vector<Point>{}, U'#'); }), (Picture{"   "}));
    CHECK_EQ(picture(3, 1, [](Buffer& b) { b.polygon({{1, 0}}, U'#'); }), (Picture{" # "}));
    CHECK_EQ(picture(3, 1, [](Buffer& b) { b.polygon({{0, 0}, {2, 0}}, U'#'); }), (Picture{"###"}));
    CHECK_EQ(picture(3, 1, [](Buffer& b) { b.fill_polygon({{0, 0}, {2, 0}}, U'#'); }), (Picture{"###"}));
}

TEST(fill_polygon_fills_the_inside) {
    CHECK_EQ(picture(4, 3, [](Buffer& b) { b.fill_polygon({{0, 0}, {3, 0}, {3, 2}, {0, 2}}, U'#'); }),
             (Picture{"####", "####", "####"}));
}

TEST(fill_polygon_handles_a_shape_with_a_dent) {
    // An "L".
    CHECK_EQ(picture(4, 4, [](Buffer& b) { b.fill_polygon({{0, 0}, {1, 0}, {1, 2}, {3, 2}, {3, 3}, {0, 3}}, U'#'); }),
             (Picture{"##  ", "##  ", "####", "####"}));
}

TEST(fill_polygon_of_three_points_matches_fill_triangle) {
    CHECK_EQ(picture(12, 10, [](Buffer& b) { b.fill_polygon({{0, 0}, {11, 3}, {4, 9}}, U'#'); }),
             picture(12, 10, [](Buffer& b) { b.fill_triangle(0, 0, 11, 3, 4, 9, U'#'); }));
}

TEST(polygon_takes_any_list_of_points) {
    const std::vector<Point> points{{0, 0}, {3, 0}, {3, 2}, {0, 2}};
    const Picture expected{"####", "#  #", "####"};
    CHECK_EQ(picture(4, 3, [&](Buffer& b) { b.polygon(points, U'#'); }), expected);

    const Point array[] = {{0, 0}, {3, 0}, {3, 2}, {0, 2}};
    CHECK_EQ(picture(4, 3, [&](Buffer& b) { b.polygon(array, U'#'); }), expected);
}

TEST(polygons_are_clipped) {
    CHECK_EQ(picture(2, 2, [](Buffer& b) { b.fill_polygon({{-5, -5}, {9, -5}, {9, 9}, {-5, 9}}, U'#'); }),
             (Picture{"##", "##"}));
}

// ---- every shape accepts every way of saying how to draw it ---------------------

TEST(every_shape_works_solid_and_with_a_style) {
    Buffer buffer(12, 12);
    const std::vector<Point> points{{1, 1}, {9, 2}, {5, 9}};
    const Style style{.fg = Color::green};

    buffer.point(1, 1);
    buffer.line(0, 0, 5, 5);
    buffer.rect(0, 0, 5, 5);
    buffer.fill_rect(0, 0, 5, 5);
    buffer.circle(5, 5, 3);
    buffer.fill_circle(5, 5, 3);
    buffer.ellipse(5, 5, 4, 2);
    buffer.fill_ellipse(5, 5, 4, 2);
    buffer.triangle(1, 1, 9, 2, 5, 9);
    buffer.fill_triangle(1, 1, 9, 2, 5, 9);
    buffer.polygon(points);
    buffer.fill_polygon(points);
    buffer.polygon({{1, 1}, {9, 2}, {5, 9}});
    buffer.fill_polygon({{1, 1}, {9, 2}, {5, 9}});
    CHECK_EQ(test::ch(buffer, 5, 5), U'█');

    buffer.clear();
    buffer.point(1, 1, style);
    buffer.line(0, 0, 5, 5, style);
    buffer.rect(0, 0, 5, 5, style);
    buffer.fill_rect(0, 0, 5, 5, style);
    buffer.circle(5, 5, 3, style);
    buffer.fill_circle(5, 5, 3, style);
    buffer.ellipse(5, 5, 4, 2, style);
    buffer.fill_ellipse(5, 5, 4, 2, style);
    buffer.triangle(1, 1, 9, 2, 5, 9, style);
    buffer.fill_triangle(1, 1, 9, 2, 5, 9, style);
    buffer.polygon(points, style);
    buffer.fill_polygon(points, style);
    buffer.polygon({{1, 1}, {9, 2}, {5, 9}}, style);
    buffer.fill_polygon({{1, 1}, {9, 2}, {5, 9}}, style);
    CHECK_EQ(test::style(buffer, 5, 5).bg, std::optional<Color>(Color::green));

    buffer.clear();
    buffer.fill_circle(5, 5, 3, U'o', {.fg = Color::red, .bg = Color::black});
    buffer.fill_polygon(points, U'o', style);
    buffer.fill_polygon({{1, 1}, {9, 2}, {5, 9}}, U'o', style);
    CHECK_EQ(test::ch(buffer, 5, 5), U'o');
    CHECK_EQ(test::style(buffer, 5, 5).fg, std::optional<Color>(Color::green));
    CHECK_EQ(test::style(buffer, 5, 5).bg, std::optional<Color>(Color::black));
}
