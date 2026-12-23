// Buffer: construction, moving, draw() and print().

#include <cstdio>
#include <unistd.h>

#include "test.hpp"

using clige::Buffer;
using clige::Color;
using clige::Style;

namespace {

// Run `action` with standard output going to a file; return what it wrote.
template <class Action>
std::string capture_stdout(Action&& action) {
    std::fflush(stdout);
    const int saved = ::dup(STDOUT_FILENO);
    std::FILE* file = std::tmpfile();
    ::dup2(::fileno(file), STDOUT_FILENO);

    action();

    std::fflush(stdout);
    ::dup2(saved, STDOUT_FILENO);
    ::close(saved);

    std::string text;
    std::rewind(file);
    char chunk[256];
    std::size_t count = 0;
    while ((count = std::fread(chunk, 1, sizeof(chunk), file)) > 0) text.append(chunk, count);
    std::fclose(file);
    return text;
}

}  // namespace

TEST(a_buffer_has_the_size_it_was_given) {
    Buffer buffer(7, 3);
    CHECK_EQ(buffer.width(), 7);
    CHECK_EQ(buffer.height(), 3);
}

TEST(a_buffer_with_a_negative_size_is_empty) {
    Buffer buffer(-4, 3);
    CHECK_EQ(buffer.width(), 0);
    buffer.text(0, 0, "hello");  // harmless

    Buffer other(3, -1);
    CHECK_EQ(other.height(), 0);
    other.fill_rect(0, 0, 9, 9, U'#');
}

TEST(moving_a_buffer_moves_its_content) {
    Buffer original(3, 1);
    original.text(0, 0, "abc");

    Buffer moved = std::move(original);
    CHECK_EQ(moved.width(), 3);
    CHECK_ROWS(moved, "abc");

    // The old one is empty and still safe to use.
    CHECK_EQ(original.width(), 0);
    CHECK_EQ(original.height(), 0);
    original.text(0, 0, "xyz");
    original.clear();
}

TEST(move_assigning_a_buffer_replaces_its_content) {
    Buffer target(2, 2);
    target.text(0, 0, "zz");
    Buffer source(3, 1);
    source.text(0, 0, "abc");

    target = std::move(source);
    CHECK_EQ(target.width(), 3);
    CHECK_EQ(target.height(), 1);
    CHECK_ROWS(target, "abc");
    CHECK_EQ(source.width(), 0);
}

TEST(draw_stamps_a_buffer_at_a_position) {
    Buffer stamp(2, 2);
    stamp.text(0, 0, "ab");
    stamp.text(0, 1, "cd");

    Buffer buffer(5, 3);
    buffer.draw(1, 1, stamp);
    buffer.draw(3, 0, stamp);
    CHECK_ROWS(buffer, "   ab", " abcd", " cd  ");
}

TEST(draw_copies_the_style) {
    Buffer stamp(1, 1);
    stamp.put(0, 0, U'x', {.fg = Color::red, .bg = Color::blue, .bold = true});
    Buffer buffer(2, 1);
    buffer.draw(1, 0, stamp);
    CHECK(test::style(buffer, 1, 0) == (Style{.fg = Color::red, .bg = Color::blue, .bold = true}));
}

TEST(cells_never_drawn_in_the_stamp_are_see_through) {
    Buffer stamp(3, 1);
    stamp.put(0, 0, U'<');
    stamp.put(2, 0, U'>');

    Buffer buffer(3, 1);
    buffer.text(0, 0, "abc", Color::green);
    buffer.draw(0, 0, stamp);
    CHECK_ROWS(buffer, "<b>");
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::green));
}

TEST(a_cell_with_only_a_background_is_not_see_through) {
    Buffer stamp(1, 1);
    stamp.fill_rect(0, 0, 1, 1, Color::blue);

    Buffer buffer(1, 1);
    buffer.put(0, 0, U'a');
    buffer.draw(0, 0, stamp);
    CHECK_EQ(test::ch(buffer, 0, 0), U' ');
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::blue));
}

TEST(a_stamp_without_background_keeps_the_one_underneath) {
    Buffer stamp(1, 1);
    stamp.put(0, 0, U'x', Color::white);

    Buffer buffer(1, 1);
    buffer.fill_rect(0, 0, 1, 1, Color::blue);
    buffer.draw(0, 0, stamp);
    CHECK_EQ(test::ch(buffer, 0, 0), U'x');
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::blue));
}

TEST(draw_is_clipped_at_every_edge) {
    Buffer stamp(3, 3);
    stamp.fill_rect(0, 0, 3, 3, U'#');
    stamp.put(1, 1, U'o');

    Buffer buffer(3, 3);
    buffer.draw(-1, -1, stamp);
    CHECK_ROWS(buffer, "o# ", "## ", "   ");

    buffer.clear();
    buffer.draw(2, 2, stamp);
    CHECK_ROWS(buffer, "   ", "   ", "  #");

    buffer.clear();
    buffer.draw(3, 0, stamp);
    buffer.draw(0, -3, stamp);
    buffer.draw(2000000000, 2000000000, stamp);
    buffer.draw(-2000000000, -2000000000, stamp);
    CHECK_ROWS(buffer, "   ", "   ", "   ");
}

TEST(draw_into_a_pane_stays_in_the_pane) {
    Buffer stamp(4, 1);
    stamp.text(0, 0, "abcd");

    Buffer buffer(6, 2);
    clige::Pane pane = buffer.pane(1, 1, 2, 1);
    pane.draw(0, 0, stamp);
    CHECK_ROWS(buffer, "      ", " ab   ");
}

TEST(draw_keeps_wide_characters_whole) {
    Buffer stamp(4, 1);
    stamp.text(0, 0, "漢字");

    Buffer buffer(5, 1);
    buffer.draw(1, 0, stamp);
    CHECK_EQ(test::ch(buffer, 1, 0), U'漢');
    CHECK_EQ(test::ch(buffer, 2, 0), clige::detail::wide_tail);
    CHECK_EQ(test::ch(buffer, 3, 0), U'字');
}

TEST(drawing_a_buffer_onto_itself_does_nothing) {
    Buffer buffer(3, 1);
    buffer.text(0, 0, "abc");
    buffer.draw(1, 0, buffer);
    CHECK_ROWS(buffer, "abc");
}

TEST(print_writes_the_rows_as_plain_text_when_output_is_not_a_terminal) {
    Buffer buffer(6, 3);
    buffer.text(0, 0, "hi", {.fg = Color::red, .bold = true});
    buffer.text(1, 2, "★ yo");

    const std::string printed = capture_stdout([&] { clige::print(buffer); });
    CHECK_EQ(printed, std::string("hi\n\n ★ yo\n"));
}

TEST(print_of_an_empty_buffer_writes_nothing) {
    Buffer empty(0, 0);
    Buffer moved_from(2, 2);
    Buffer taken = std::move(moved_from);

    const std::string printed = capture_stdout([&] {
        clige::print(empty);
        clige::print(moved_from);
    });
    CHECK_EQ(printed, std::string());
}
