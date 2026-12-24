// Keys: turning the bytes a terminal sends into key presses.

#include <chrono>

#include "keys.hpp"
#include "test.hpp"

using clige::Event;
using clige::Key;
using clige::detail::KeyReader;
using clige::detail::parse_key;
using namespace std::string_view_literals;

// The Escape byte, kept apart so a letter after it is not read as part of the number.
#define ESC "\x1b"

namespace {

const KeyReader::time_point start{};
const KeyReader::time_point after_waiting = start + KeyReader::patience;

Event key(Key which) {
    Event event;
    event.key = which;
    return event;
}

Event ch(char32_t character) {
    Event event;
    event.key = Key::character;
    event.ch = character;
    return event;
}

Event ctrl(Event event) {
    event.ctrl = true;
    return event;
}

Event alt(Event event) {
    event.alt = true;
    return event;
}

Event shift(Event event) {
    event.shift = true;
    return event;
}

std::vector<Event> all(KeyReader& reader, KeyReader::time_point now) {
    std::vector<Event> events;
    while (const auto event = reader.next(now)) events.push_back(*event);
    return events;
}

// The keys that are there the moment the bytes arrive.
std::vector<Event> keys(std::string_view bytes) {
    KeyReader reader;
    reader.feed(bytes, start);
    return all(reader, start);
}

// The keys once nothing more has arrived for a while.
std::vector<Event> keys_after_waiting(std::string_view bytes) {
    KeyReader reader;
    reader.feed(bytes, start);
    return all(reader, after_waiting);
}

using Events = std::vector<Event>;

}  // namespace

// ---- typed characters ------------------------------------------------------------------

TEST(letters_digits_and_punctuation_are_characters) {
    CHECK_EQ(keys("a"), (Events{ch(U'a')}));
    CHECK_EQ(keys("A"), (Events{ch(U'A')}));
    CHECK_EQ(keys("7"), (Events{ch(U'7')}));
    CHECK_EQ(keys(" "), (Events{ch(U' ')}));
    CHECK_EQ(keys("~"), (Events{ch(U'~')}));
}

TEST(keys_come_out_in_the_order_they_were_typed) {
    CHECK_EQ(keys("hi!"), (Events{ch(U'h'), ch(U'i'), ch(U'!')}));
}

TEST(characters_outside_ascii_are_one_key_each) {
    CHECK_EQ(keys("é"), (Events{ch(U'é')}));
    CHECK_EQ(keys("日"), (Events{ch(U'日')}));
    CHECK_EQ(keys("😀"), (Events{ch(U'😀')}));
    CHECK_EQ(keys("aé日"), (Events{ch(U'a'), ch(U'é'), ch(U'日')}));
}

TEST(a_character_split_over_two_reads_is_put_together) {
    KeyReader reader;
    reader.feed("\xE6\x97", start);  // the first two bytes of 日
    CHECK_EQ(all(reader, start), Events{});
    reader.feed("\xA5", start);
    CHECK_EQ(all(reader, start), (Events{ch(U'日')}));
}

TEST(a_character_that_never_gets_its_rest_becomes_a_replacement) {
    CHECK_EQ(keys("\xC3"), Events{});
    CHECK_EQ(keys_after_waiting("\xC3"), (Events{ch(0xFFFD)}));
}

TEST(bytes_that_are_not_text_become_replacements) {
    CHECK_EQ(keys("\xFF" "a"), (Events{ch(0xFFFD), ch(U'a')}));
    CHECK_EQ(keys("\xC3" "a"), (Events{ch(0xFFFD), ch(U'a')}));
}

TEST(pasted_text_arrives_as_characters_and_enters) {
    CHECK_EQ(keys("ab\rcd"), (Events{ch(U'a'), ch(U'b'), key(Key::enter), ch(U'c'), ch(U'd')}));
}

// ---- enter, tab, backspace and ctrl ------------------------------------------------------

TEST(enter_tab_and_backspace) {
    CHECK_EQ(keys("\r"), (Events{key(Key::enter)}));
    CHECK_EQ(keys("\n"), (Events{key(Key::enter)}));
    CHECK_EQ(keys("\t"), (Events{key(Key::tab)}));
    CHECK_EQ(keys("\x7f"), (Events{key(Key::backspace)}));
    CHECK_EQ(keys("\b"), (Events{key(Key::backspace)}));
}

TEST(ctrl_with_a_letter_is_that_letter_with_ctrl) {
    CHECK_EQ(keys("\x01"), (Events{ctrl(ch(U'a'))}));
    CHECK_EQ(keys("\x13"), (Events{ctrl(ch(U's'))}));
    CHECK_EQ(keys("\x1a"), (Events{ctrl(ch(U'z'))}));
    CHECK_EQ(keys("\x03"), (Events{ctrl(ch(U'c'))}));
}

TEST(ctrl_with_space_and_punctuation) {
    CHECK_EQ(keys("\0"sv), (Events{ctrl(ch(U' '))}));
    CHECK_EQ(keys("\x1d"), (Events{ctrl(ch(U']'))}));
    CHECK_EQ(keys("\x1f"), (Events{ctrl(ch(U'_'))}));
}

// ---- named keys ---------------------------------------------------------------------------

TEST(arrow_keys) {
    CHECK_EQ(keys(ESC "[A"), (Events{key(Key::up)}));
    CHECK_EQ(keys(ESC "[B"), (Events{key(Key::down)}));
    CHECK_EQ(keys(ESC "[C"), (Events{key(Key::right)}));
    CHECK_EQ(keys(ESC "[D"), (Events{key(Key::left)}));
}

TEST(arrow_keys_the_other_way_terminals_send_them) {
    CHECK_EQ(keys(ESC "OA"), (Events{key(Key::up)}));
    CHECK_EQ(keys(ESC "OB"), (Events{key(Key::down)}));
    CHECK_EQ(keys(ESC "OC"), (Events{key(Key::right)}));
    CHECK_EQ(keys(ESC "OD"), (Events{key(Key::left)}));
}

TEST(home_and_end_in_every_form) {
    for (const char* home : {ESC "[H", ESC "OH", ESC "[1~", ESC "[7~"}) CHECK_EQ(keys(home), (Events{key(Key::home)}));
    for (const char* end : {ESC "[F", ESC "OF", ESC "[4~", ESC "[8~"}) CHECK_EQ(keys(end), (Events{key(Key::end)}));
}

TEST(insert_delete_and_page_keys) {
    CHECK_EQ(keys(ESC "[2~"), (Events{key(Key::insert)}));
    CHECK_EQ(keys(ESC "[3~"), (Events{key(Key::delete_)}));
    CHECK_EQ(keys(ESC "[5~"), (Events{key(Key::page_up)}));
    CHECK_EQ(keys(ESC "[6~"), (Events{key(Key::page_down)}));
}

TEST(function_keys) {
    const Events f1_to_f12{key(Key::f1), key(Key::f2), key(Key::f3), key(Key::f4),  key(Key::f5),  key(Key::f6),
                           key(Key::f7), key(Key::f8), key(Key::f9), key(Key::f10), key(Key::f11), key(Key::f12)};
    const char* typed = ESC "OP" ESC "OQ" ESC "OR" ESC "OS"            // F1 - F4
                        ESC "[15~" ESC "[17~" ESC "[18~" ESC "[19~"    // F5 - F8
                        ESC "[20~" ESC "[21~" ESC "[23~" ESC "[24~";   // F9 - F12
    CHECK_EQ(keys(typed), f1_to_f12);
}

TEST(function_keys_the_other_ways_terminals_send_them) {
    const Events f1_to_f4{key(Key::f1), key(Key::f2), key(Key::f3), key(Key::f4)};
    CHECK_EQ(keys(ESC "[11~" ESC "[12~" ESC "[13~" ESC "[14~"), f1_to_f4);
    CHECK_EQ(keys(ESC "[P" ESC "[Q" ESC "[R" ESC "[S"), f1_to_f4);

    // The Linux console.
    CHECK_EQ(keys(ESC "[[A" ESC "[[B" ESC "[[C" ESC "[[D" ESC "[[E"),
             (Events{key(Key::f1), key(Key::f2), key(Key::f3), key(Key::f4), key(Key::f5)}));
}

// ---- shift, alt and ctrl with named keys -----------------------------------------------------

TEST(shift_tab) {
    CHECK_EQ(keys(ESC "[Z"), (Events{shift(key(Key::tab))}));
}

TEST(shift_alt_and_ctrl_with_an_arrow) {
    CHECK_EQ(keys(ESC "[1;2A"), (Events{shift(key(Key::up))}));
    CHECK_EQ(keys(ESC "[1;3A"), (Events{alt(key(Key::up))}));
    CHECK_EQ(keys(ESC "[1;5C"), (Events{ctrl(key(Key::right))}));
    CHECK_EQ(keys(ESC "[1;6D"), (Events{ctrl(shift(key(Key::left)))}));
    CHECK_EQ(keys(ESC "[1;7D"), (Events{ctrl(alt(key(Key::left)))}));
    CHECK_EQ(keys(ESC "[1;8D"), (Events{ctrl(alt(shift(key(Key::left))))}));
}

TEST(shift_alt_and_ctrl_with_other_named_keys) {
    CHECK_EQ(keys(ESC "[3;5~"), (Events{ctrl(key(Key::delete_))}));
    CHECK_EQ(keys(ESC "[5;2~"), (Events{shift(key(Key::page_up))}));
    CHECK_EQ(keys(ESC "[1;5H"), (Events{ctrl(key(Key::home))}));
    CHECK_EQ(keys(ESC "[1;2P"), (Events{shift(key(Key::f1))}));
    CHECK_EQ(keys(ESC "[15;5~"), (Events{ctrl(key(Key::f5))}));
}

TEST(alt_with_a_key_is_escape_and_then_the_key) {
    CHECK_EQ(keys(ESC "a"), (Events{alt(ch(U'a'))}));
    CHECK_EQ(keys(ESC "é"), (Events{alt(ch(U'é'))}));
    CHECK_EQ(keys(ESC "\r"), (Events{alt(key(Key::enter))}));
    CHECK_EQ(keys(ESC "\x7f"), (Events{alt(key(Key::backspace))}));
    CHECK_EQ(keys(ESC "\x13"), (Events{ctrl(alt(ch(U's')))}));
}

// ---- the escape key ---------------------------------------------------------------------------

TEST(the_escape_key_is_an_escape_byte_with_nothing_after_it) {
    CHECK_EQ(keys(ESC), Events{});  // it could still be the start of an arrow key
    CHECK_EQ(keys_after_waiting(ESC), (Events{key(Key::escape)}));
}

TEST(escape_waits_exactly_as_long_as_it_has_to) {
    KeyReader reader;
    reader.feed(ESC, start);
    CHECK_EQ(all(reader, after_waiting - std::chrono::milliseconds(1)), Events{});
    CHECK_EQ(all(reader, after_waiting), (Events{key(Key::escape)}));
}

TEST(escape_twice_is_two_escape_keys) {
    CHECK_EQ(keys(ESC ESC), (Events{key(Key::escape)}));  // the second one is still waiting
    CHECK_EQ(keys_after_waiting(ESC ESC), (Events{key(Key::escape), key(Key::escape)}));
}

TEST(escape_and_a_letter_typed_later_are_two_keys) {
    KeyReader reader;
    reader.feed(ESC, start);
    CHECK_EQ(all(reader, after_waiting), (Events{key(Key::escape)}));
    reader.feed("a", after_waiting);
    CHECK_EQ(all(reader, after_waiting), (Events{ch(U'a')}));
}

TEST(keys_after_an_escape_key_are_not_lost) {
    CHECK_EQ(keys_after_waiting(ESC ESC "[A" "x"), (Events{key(Key::escape), key(Key::up), ch(U'x')}));
}

// ---- keys that arrive in pieces, and things that are not keys ------------------------------------

TEST(a_named_key_split_over_reads_is_put_together) {
    KeyReader reader;
    reader.feed(ESC, start);
    CHECK_EQ(all(reader, start), Events{});
    reader.feed("[1;", start);
    CHECK_EQ(all(reader, start), Events{});
    reader.feed("5C", start);
    CHECK_EQ(all(reader, start), (Events{ctrl(key(Key::right))}));
}

TEST(waiting_starts_again_when_more_bytes_arrive) {
    KeyReader reader;
    reader.feed(ESC, start);
    reader.feed("[", after_waiting - std::chrono::milliseconds(1));
    CHECK_EQ(all(reader, after_waiting), Events{});  // the rest only just started to arrive
    reader.feed("A", after_waiting);
    CHECK_EQ(all(reader, after_waiting), (Events{key(Key::up)}));
}

TEST(a_started_key_that_never_ends_falls_apart_into_its_bytes) {
    CHECK_EQ(keys(ESC "["), Events{});
    CHECK_EQ(keys_after_waiting(ESC "["), (Events{key(Key::escape), ch(U'[')}));
}

TEST(things_that_are_not_keys_are_skipped) {
    CHECK_EQ(keys(ESC "[?1;2c" "a"), (Events{ch(U'a')}));     // the terminal describing itself
    CHECK_EQ(keys(ESC "[I" "a"), (Events{ch(U'a')}));         // the window got the focus
    CHECK_EQ(keys(ESC "[<0;10;5M" "a"), (Events{ch(U'a')}));  // a mouse click
    CHECK_EQ(keys(ESC "[200~" "a"), (Events{ch(U'a')}));      // the start of a paste
    CHECK_EQ(keys(ESC "[99~" "a"), (Events{ch(U'a')}));
    CHECK_EQ(keys(ESC "[5;7R" "a"), (Events{ch(U'a')}));      // a cursor position, not F3
    CHECK_EQ(keys(ESC "Ox" "a"), (Events{ch(U'a')}));
}

TEST(a_broken_key_does_not_swallow_the_next_one) {
    CHECK_EQ(keys(ESC "[1" "\r"), (Events{key(Key::enter)}));
    CHECK_EQ(keys(ESC "[1" ESC "[A"), (Events{key(Key::up)}));
}

TEST(endless_junk_is_not_kept_waiting) {
    const std::string junk = ESC "[" + std::string(200, '1');
    const Events events = keys(junk);
    CHECK(!events.empty());
    CHECK(events.size() < 200);
    for (const Event& event : events) CHECK_EQ(event, ch(U'1'));
}

TEST(a_mix_of_everything) {
    CHECK_EQ(keys("a" ESC "[A" "é" "\x13" ESC "[1;5D" "\t" ESC "x"),
             (Events{ch(U'a'), key(Key::up), ch(U'é'), ctrl(ch(U's')), ctrl(key(Key::left)), key(Key::tab),
                     alt(ch(U'x'))}));
}

// ---- the reader itself ---------------------------------------------------------------------------

TEST(nothing_typed_means_no_key) {
    KeyReader reader;
    CHECK(!reader.next(start).has_value());
    reader.feed("", start);
    CHECK(!reader.next(after_waiting).has_value());
}

TEST(a_key_is_handed_out_once) {
    KeyReader reader;
    reader.feed("a", start);
    CHECK_EQ(reader.next(start), std::optional<Event>(ch(U'a')));
    CHECK(!reader.next(start).has_value());
    CHECK(!reader.next(after_waiting).has_value());
}

TEST(parse_key_says_how_many_bytes_the_key_took) {
    CHECK_EQ(parse_key("ab").length, std::size_t{1});
    CHECK_EQ(parse_key("日x").length, std::size_t{3});
    CHECK_EQ(parse_key(ESC "[1;5C" "x").length, std::size_t{6});
    CHECK_EQ(parse_key(ESC "a" "x").length, std::size_t{2});
}

TEST(parse_key_takes_no_bytes_when_the_key_is_not_whole) {
    CHECK_EQ(parse_key("").length, std::size_t{0});
    CHECK_EQ(parse_key(ESC).length, std::size_t{0});
    CHECK_EQ(parse_key(ESC "[1;").length, std::size_t{0});
    CHECK_EQ(parse_key(ESC "O").length, std::size_t{0});
    CHECK_EQ(parse_key("\xE6\x97").length, std::size_t{0});
}
