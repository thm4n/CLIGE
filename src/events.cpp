#include "events.hpp"

#include <array>

#include "unicode.hpp"

namespace clige::detail {

namespace {

constexpr unsigned char escape_byte = 0x1B;
constexpr unsigned char delete_byte = 0x7F;
constexpr char32_t replacement = 0xFFFD;

// A sequence longer than this is not a key or a mouse report; it is skipped.
constexpr std::size_t longest_sequence = 32;

Event named(Key key) noexcept {
    Event event;
    event.key = key;
    return event;
}

Event typed(char32_t ch) noexcept {
    Event event;
    event.key = Key::character;
    event.ch = ch;
    return event;
}

Event with_ctrl(char32_t ch) noexcept {
    Event event = typed(ch);
    event.ctrl = true;
    return event;
}

// Terminals send the held modifier keys as one number: 1, plus 1 for Shift,
// 2 for Alt and 4 for Ctrl (8 is Meta, which we report as Alt).
void add_modifiers(Event& event, int number) noexcept {
    if (number < 2) return;
    const int held = number - 1;
    event.shift = (held & 1) != 0;
    event.alt = (held & (2 | 8)) != 0;
    event.ctrl = (held & 4) != 0;
}

// The bytes below 0x20, and 0x7F: Enter, Tab, Backspace and Ctrl+letter.
Event control_key(unsigned char byte) noexcept {
    switch (byte) {
        case '\r':
        case '\n':
            return named(Key::enter);
        case '\t':
            return named(Key::tab);
        case '\b':
        case delete_byte:
            return named(Key::backspace);
        case escape_byte:
            return named(Key::escape);
        case 0x00:
            return with_ctrl(U' ');
        default:
            break;
    }
    if (byte <= 0x1A) return with_ctrl(static_cast<char32_t>(U'a' + (byte - 1)));
    return with_ctrl(static_cast<char32_t>(byte + 0x40));  // Ctrl+\ Ctrl+] Ctrl+^ Ctrl+_
}

// A typed character: one to four bytes of UTF-8.
ParsedEvent text_key(std::string_view bytes) noexcept {
    const auto lead = static_cast<unsigned char>(bytes[0]);
    std::size_t expected = 1;
    if (lead >= 0xC2 && lead <= 0xDF) expected = 2;
    if (lead >= 0xE0 && lead <= 0xEF) expected = 3;
    if (lead >= 0xF0 && lead <= 0xF4) expected = 4;

    if (bytes.size() < expected) {
        // Cut off in the middle of a character? Then its rest is still coming.
        bool cut_off = true;
        for (std::size_t i = 1; i < bytes.size(); ++i) {
            const auto byte = static_cast<unsigned char>(bytes[i]);
            if (byte < 0x80 || byte > 0xBF) cut_off = false;
        }
        if (cut_off) return {};
    }

    std::size_t index = 0;
    const char32_t ch = decode_utf8(bytes, index);
    return {index, typed(ch)};
}

Key arrow_or_home_end(char letter) noexcept {
    switch (letter) {
        case 'A':
            return Key::up;
        case 'B':
            return Key::down;
        case 'C':
            return Key::right;
        case 'D':
            return Key::left;
        case 'H':
            return Key::home;
        case 'F':
            return Key::end;
        default:
            return Key::none;
    }
}

Key f1_to_f4(char letter) noexcept {
    switch (letter) {
        case 'P':
            return Key::f1;
        case 'Q':
            return Key::f2;
        case 'R':
            return Key::f3;
        case 'S':
            return Key::f4;
        default:
            return Key::none;
    }
}

// The keys sent as "ESC [ number ~".
Key numbered_key(int number) noexcept {
    switch (number) {
        case 1:
        case 7:
            return Key::home;
        case 2:
            return Key::insert;
        case 3:
            return Key::delete_;
        case 4:
        case 8:
            return Key::end;
        case 5:
            return Key::page_up;
        case 6:
            return Key::page_down;
        case 11:
            return Key::f1;
        case 12:
            return Key::f2;
        case 13:
            return Key::f3;
        case 14:
            return Key::f4;
        case 15:
            return Key::f5;
        case 17:
            return Key::f6;
        case 18:
            return Key::f7;
        case 19:
            return Key::f8;
        case 20:
            return Key::f9;
        case 21:
            return Key::f10;
        case 23:
            return Key::f11;
        case 24:
            return Key::f12;
        default:
            return Key::none;
    }
}

// The numbers between "ESC [" and the last letter: "1;5" is {1, 5, 0}. A
// missing number counts as 0. False when there is anything but digits and ';'.
bool read_numbers(std::string_view text, std::array<int, 3>& numbers) noexcept {
    numbers = {0, 0, 0};
    std::size_t which = 0;
    for (const char c : text) {
        if (c == ';') {
            ++which;
        } else if (c >= '0' && c <= '9') {
            if (which < numbers.size() && numbers[which] < 10000) numbers[which] = numbers[which] * 10 + (c - '0');
        } else {
            return false;
        }
    }
    return true;
}

// "ESC [ < code ; column ; row M": what the mouse did, the way terminals
// report it once they are asked to. The letter is "m" when a button comes up.
ParsedEvent mouse_report(std::string_view text, char letter, std::size_t length) noexcept {
    std::array<int, 3> numbers{};
    if ((letter != 'M' && letter != 'm') || !read_numbers(text, numbers)) return {length, {}};

    const int code = numbers[0];
    const int column = numbers[1];
    const int row = numbers[2];
    // Buttons beyond the usual three, or a report without a position.
    if (code >= 128 || column < 1 || row < 1) return {length, {}};

    Event event;
    event.x = column - 1;  // terminals count from 1
    event.y = row - 1;
    event.shift = (code & 4) != 0;
    event.alt = (code & 8) != 0;
    event.ctrl = (code & 16) != 0;

    const int which = code & 3;
    if ((code & 64) != 0) {
        // The wheel: up, down, and sideways (which we do not report).
        if (which > 1) return {length, {}};
        event.mouse = which == 0 ? Mouse::scroll_up : Mouse::scroll_down;
        return {length, event};
    }

    constexpr std::array buttons{Button::left, Button::middle, Button::right, Button::none};
    event.button = buttons[static_cast<std::size_t>(which)];

    if ((code & 32) != 0) {
        event.mouse = Mouse::move;
    } else if (event.button == Button::none) {
        return {length, {}};
    } else {
        event.mouse = letter == 'M' ? Mouse::press : Mouse::release;
    }
    return {length, event};
}

// "ESC [ ... letter": arrows, Home/End, Insert/Delete, Page Up/Down, F1-F12,
// and the mouse.
ParsedEvent bracket_sequence(std::string_view bytes) noexcept {
    // The Linux console sends F1-F5 as "ESC [ [ A" to "ESC [ [ E".
    if (bytes.size() >= 3 && bytes[2] == '[') {
        if (bytes.size() < 4) return {};
        const char letter = bytes[3];
        if (letter < 'A' || letter > 'E') return {3, {}};
        return {4, named(static_cast<Key>(static_cast<int>(Key::f1) + (letter - 'A')))};
    }

    // Find the letter that ends the sequence.
    std::size_t end = 2;
    for (;; ++end) {
        if (end == bytes.size()) return end > longest_sequence ? ParsedEvent{end, {}} : ParsedEvent{};
        const auto byte = static_cast<unsigned char>(bytes[end]);
        if (byte >= 0x40 && byte <= 0x7E) break;
        // Not part of a sequence at all: drop what came before it.
        if (byte < 0x20 || byte > 0x7E || end > longest_sequence) return {end, {}};
    }

    const std::size_t length = end + 1;
    const char letter = bytes[end];
    if (bytes[2] == '<') return mouse_report(bytes.substr(3, end - 3), letter, length);

    std::array<int, 3> numbers{};
    if (!read_numbers(bytes.substr(2, end - 2), numbers)) return {length, {}};

    Key key = Key::none;
    if (letter == '~') {
        key = numbered_key(numbers[0]);
    } else if (letter == 'Z') {
        Event event = named(Key::tab);
        event.shift = true;
        return {length, event};
    } else if (numbers[0] <= 1) {
        key = arrow_or_home_end(letter);
        if (key == Key::none) key = f1_to_f4(letter);
    }
    if (key == Key::none) return {length, {}};

    Event event = named(key);
    add_modifiers(event, numbers[1]);
    return {length, event};
}

// "ESC O letter": how some terminals send arrows, Home/End and F1-F4.
ParsedEvent letter_sequence(std::string_view bytes) noexcept {
    if (bytes.size() < 3) return {};
    Key key = arrow_or_home_end(bytes[2]);
    if (key == Key::none) key = f1_to_f4(bytes[2]);
    if (key == Key::none) return {3, {}};
    return {3, named(key)};
}

// Everything that starts with an Escape byte.
ParsedEvent escape_sequence(std::string_view bytes) noexcept {
    if (bytes.size() < 2) return {};

    const auto second = static_cast<unsigned char>(bytes[1]);
    if (second == '[') return bracket_sequence(bytes);
    if (second == 'O') return letter_sequence(bytes);
    // Two Escapes in a row: the first one is the Escape key by itself.
    if (second == escape_byte) return {1, named(Key::escape)};

    // Escape and then a key is how terminals send Alt+key.
    ParsedEvent key = parse_event(bytes.substr(1));
    if (key.length == 0) return {};
    if (key.event) key.event->alt = true;
    return {key.length + 1, key.event};
}

}  // namespace

ParsedEvent parse_event(std::string_view bytes) noexcept {
    if (bytes.empty()) return {};

    const auto first = static_cast<unsigned char>(bytes[0]);
    if (first == escape_byte) return escape_sequence(bytes);
    if (first < 0x20 || first == delete_byte) return {1, control_key(first)};
    return text_key(bytes);
}

void EventReader::feed(std::string_view bytes, time_point now) {
    if (bytes.empty()) return;
    this->_pending += bytes;
    this->_fed = now;
}

std::optional<Event> EventReader::next(time_point now) {
    while (!this->_pending.empty()) {
        ParsedEvent key = parse_event(this->_pending);

        if (key.length == 0) {
            // Only the start of a key. Its rest may still be on the way...
            if (now - this->_fed < patience) return std::nullopt;

            // ...but nothing came, so the first byte is all there is: the
            // Escape key, or a character that lost its other bytes.
            const auto first = static_cast<unsigned char>(this->_pending[0]);
            key = {1, first == escape_byte ? named(Key::escape) : typed(replacement)};
        }

        this->_pending.erase(0, key.length);
        if (key.event) return key.event;
    }
    return std::nullopt;
}

}  // namespace clige::detail
