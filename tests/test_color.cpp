// Color and Style.

#include "test.hpp"

using clige::Color;
using clige::Style;

// These must work at compile time.
static_assert(Color::rgb(1, 2, 3).g == 2);
static_assert(Color::hex(0x7FDBFF) == Color::rgb(0x7F, 0xDB, 0xFF));
static_assert(Style(Color::red).fg == Color::red);

TEST(rgb_sets_the_three_channels) {
    const Color color = Color::rgb(10, 20, 30);
    CHECK_EQ(color.r, 10);
    CHECK_EQ(color.g, 20);
    CHECK_EQ(color.b, 30);
}

TEST(hex_splits_a_number_into_channels) {
    const Color color = Color::hex(0xFF8800);
    CHECK_EQ(color.r, 255);
    CHECK_EQ(color.g, 136);
    CHECK_EQ(color.b, 0);
}

TEST(hex_ignores_bits_above_24) {
    CHECK_EQ(Color::hex(0xAB123456), Color::rgb(0x12, 0x34, 0x56));
}

TEST(colors_compare_by_value) {
    CHECK(Color::rgb(1, 2, 3) == Color::rgb(1, 2, 3));
    CHECK(Color::rgb(1, 2, 3) != Color::rgb(1, 2, 4));
}

TEST(named_colors_exist_and_differ) {
    const Color all[] = {
        Color::black, Color::white,  Color::gray, Color::red,     Color::green,
        Color::blue,  Color::yellow, Color::cyan, Color::magenta, Color::orange,
    };
    for (std::size_t i = 0; i < std::size(all); ++i) {
        for (std::size_t j = i + 1; j < std::size(all); ++j) CHECK(all[i] != all[j]);
    }
    CHECK_EQ(Color::black, Color::rgb(0, 0, 0));
    CHECK_EQ(Color::white, Color::rgb(255, 255, 255));
}

TEST(default_style_is_plain) {
    const Style style;
    CHECK(!style.fg);
    CHECK(!style.bg);
    CHECK(!style.bold);
    CHECK(!style.dim);
    CHECK(!style.italic);
    CHECK(!style.underline);
    CHECK(!style.reverse);
    CHECK(!style.strike);
}

TEST(color_becomes_a_style_with_that_foreground) {
    const Style style = Color::green;
    CHECK_EQ(style.fg, std::optional<Color>(Color::green));
    CHECK(!style.bg);
    CHECK(!style.bold);
}

TEST(style_can_name_only_some_fields) {
    const Style style{.fg = Color::black, .bg = Color::yellow, .bold = true};
    CHECK_EQ(style.fg, std::optional<Color>(Color::black));
    CHECK_EQ(style.bg, std::optional<Color>(Color::yellow));
    CHECK(style.bold);
    CHECK(!style.italic);
}

TEST(styles_compare_by_value) {
    CHECK(Style{.bold = true} == Style{.bold = true});
    CHECK(!(Style{.bold = true} == Style{.italic = true}));
    CHECK(!(Style{.fg = Color::red} == Style{.bg = Color::red}));
}
