// A tiny unit-test harness, so the tests need nothing but a C++ compiler.
//
//     #include "test.hpp"
//
//     TEST(adds_numbers) {
//         CHECK_EQ(1 + 1, 2);
//     }
//
// Every test file is its own program; `main` lives in this header.

#pragma once

#include <cstdio>
#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <clige.hpp>

#include "access.hpp"
#include "grid.hpp"
#include "unicode.hpp"

namespace test {

struct Case {
    const char* name;
    void (*run)();
};

inline std::vector<Case>& cases() {
    static std::vector<Case> all;
    return all;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Register {
    Register(const char* name, void (*run)()) { cases().push_back({name, run}); }
};

inline void fail(const char* file, int line, const std::string& message) {
    ++failures();
    std::printf("    %s:%d: %s\n", file, line, message.c_str());
}

// ---- turning values into text for failure messages --------------------------

inline std::string show(const std::string& value) {
    std::string out = "\"";
    for (const char c : value) {
        if (c == '\x1b') {
            out += "\\e";
        } else if (c == '\n') {
            out += "\\n";
        } else {
            out += c;
        }
    }
    return out + "\"";
}
inline std::string show(std::string_view value) { return show(std::string(value)); }
inline std::string show(const char* value) { return show(std::string(value)); }
inline std::string show(bool value) { return value ? "true" : "false"; }

inline std::string show(char32_t ch) {
    char code[16];
    std::snprintf(code, sizeof(code), "U+%04X", static_cast<unsigned>(ch));
    std::string out = code;
    if (clige::detail::char_width(ch) > 0) {
        out += " '";
        clige::detail::append_utf8(out, ch);
        out += "'";
    }
    return out;
}

inline std::string show(clige::Color color) {
    return "rgb(" + std::to_string(color.r) + ", " + std::to_string(color.g) + ", " + std::to_string(color.b) + ")";
}

inline std::string show(clige::Key key) {
    static const char* const names[] = {"none", "character", "enter", "escape", "tab",       "backspace", "insert",
                                        "delete", "home",    "end",   "page_up", "page_down", "up",        "down",
                                        "left", "right",     "f1",    "f2",      "f3",        "f4",        "f5",
                                        "f6",   "f7",        "f8",    "f9",      "f10",       "f11",       "f12"};
    const auto index = static_cast<std::size_t>(key);
    return index < sizeof(names) / sizeof(names[0]) ? names[index] : "?";
}

inline std::string show(clige::Point point) {
    return "(" + std::to_string(point.x) + ", " + std::to_string(point.y) + ")";
}

// An event as text. Keys: left, ctrl+shift+left, 'a', ctrl+'s', U+00E9.
// Mouse: press-left@3,4  move@3,4  move-left@3,4  scroll_up@3,4  ctrl+press-right@0,0
inline std::string show(const clige::Event& event) {
    std::string out;
    if (event.ctrl) out += "ctrl+";
    if (event.alt) out += "alt+";
    if (event.shift) out += "shift+";

    if (event.mouse != clige::Mouse::none) {
        static const char* const actions[] = {"none", "press", "release", "move", "scroll_up", "scroll_down"};
        static const char* const buttons[] = {"", "-left", "-middle", "-right"};
        out += actions[static_cast<std::size_t>(event.mouse)];
        out += buttons[static_cast<std::size_t>(event.button)];
        out += "@" + std::to_string(event.x) + "," + std::to_string(event.y);
        // Where inside the cell, when it is not the middle: press-left@3,4+0.25,0.75
        if (event.sub_x != 0.5f || event.sub_y != 0.5f) {
            char inside[32];
            std::snprintf(inside, sizeof(inside), "+%.2f,%.2f", static_cast<double>(event.sub_x),
                          static_cast<double>(event.sub_y));
            out += inside;
        }
        if (event.key != clige::Key::none) out += " and a key";
        return out;
    }

    const bool printable = event.ch >= 0x20 && event.ch < 0x7F;
    char code[16];
    std::snprintf(code, sizeof(code), "U+%04X", static_cast<unsigned>(event.ch));

    if (event.key == clige::Key::character) {
        out += printable ? std::string("'") + static_cast<char>(event.ch) + "'" : std::string(code);
    } else {
        out += show(event.key);
        if (event.ch != 0) out += std::string(" with ch ") + code;
    }
    return out;
}

inline std::string show(const std::vector<clige::Event>& events) {
    std::string out;
    for (const clige::Event& event : events) out += (out.empty() ? "" : " ") + show(event);
    return "[" + out + "]";
}

inline std::string show(const std::vector<std::string>& rows) {
    std::string out;
    for (const std::string& row : rows) out += "\n        |" + row + "|";
    return out;
}

template <class T>
std::string show(const T& value) {
    if constexpr (std::is_arithmetic_v<T>) {
        return std::to_string(value);
    } else if constexpr (std::is_enum_v<T>) {
        return std::to_string(static_cast<long long>(value));
    } else {
        return "<value>";
    }
}

template <class T>
std::string show(const std::optional<T>& value) {
    return value ? show(*value) : std::string("none");
}

// ---- looking inside a canvas ---------------------------------------------------

// The cell at (x, y) of a canvas. Outside the canvas you get a '?'.
inline clige::detail::Cell cell(const clige::Canvas& canvas, int x, int y) {
    const clige::detail::Cell* found = clige::detail::peek(clige::detail::Access::area(canvas), x, y);
    return found != nullptr ? *found : clige::detail::Cell{U'?', {}};
}

inline char32_t ch(const clige::Canvas& canvas, int x, int y) {
    return cell(canvas, x, y).ch;
}

inline clige::Style style(const clige::Canvas& canvas, int x, int y) {
    return cell(canvas, x, y).style;
}

// The characters of a canvas, one string per row.
inline std::vector<std::string> rows(const clige::Canvas& canvas) {
    std::vector<std::string> result;
    for (int y = 0; y < canvas.height(); ++y) {
        std::string row;
        for (int x = 0; x < canvas.width(); ++x) {
            const char32_t c = ch(canvas, x, y);
            if (c != clige::detail::wide_tail) clige::detail::append_utf8(row, c);
        }
        result.push_back(row);
    }
    return result;
}

// The half-block pixels of a canvas: '#' where a pixel is set, '.' elsewhere.
inline std::vector<std::string> half_pixels(const clige::Canvas& canvas) {
    std::vector<std::string> result;
    for (int y = 0; y < canvas.height(); ++y) {
        std::string top;
        std::string bottom;
        for (int x = 0; x < canvas.width(); ++x) {
            const clige::detail::Cell c = cell(canvas, x, y);
            bool upper = false;
            bool lower = false;
            if (c.ch == U'▀') {
                upper = true;
                lower = c.style.bg.has_value();
            } else if (c.ch == U'▄') {
                upper = c.style.bg.has_value();
                lower = true;
            } else if (c.ch == U'█') {
                upper = lower = true;
            }
            top += upper ? '#' : '.';
            bottom += lower ? '#' : '.';
        }
        result.push_back(top);
        result.push_back(bottom);
    }
    return result;
}

// The braille dots of a canvas: '#' where a dot is set, '.' elsewhere.
inline std::vector<std::string> braille_pixels(const clige::Canvas& canvas) {
    static const unsigned char dot[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
    std::vector<std::string> result;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int dy = 0; dy < 4; ++dy) {
            std::string row;
            for (int x = 0; x < canvas.width(); ++x) {
                const char32_t c = ch(canvas, x, y);
                const unsigned bits = (c >= 0x2800 && c <= 0x28FF) ? static_cast<unsigned>(c - 0x2800) : 0U;
                for (int dx = 0; dx < 2; ++dx) row += (bits & dot[dy][dx]) != 0 ? '#' : '.';
            }
            result.push_back(row);
        }
    }
    return result;
}

}  // namespace test

// ---- the macros ----------------------------------------------------------------

#define TEST(name)                                           \
    static void name();                                      \
    static const ::test::Register register_##name{#name, name}; \
    static void name()

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) ::test::fail(__FILE__, __LINE__, "CHECK(" #condition ")"); \
    } while (0)

#define CHECK_EQ(actual, expected)                                                               \
    do {                                                                                         \
        const auto& actual_ = (actual);                                                          \
        const auto& expected_ = (expected);                                                      \
        if (!(actual_ == expected_)) {                                                           \
            ::test::fail(__FILE__, __LINE__,                                                     \
                         std::string("CHECK_EQ(" #actual ", " #expected ")") + "\n      actual:   " + \
                             ::test::show(actual_) + "\n      expected: " + ::test::show(expected_)); \
        }                                                                                        \
    } while (0)

// Compare the characters of a canvas with a picture, one string per row.
#define CHECK_ROWS(canvas, ...) CHECK_EQ(::test::rows(canvas), (std::vector<std::string>{__VA_ARGS__}))

#define CHECK_THROWS(expression, exception_type)                                        \
    do {                                                                                \
        bool thrown_ = false;                                                           \
        try {                                                                           \
            expression;                                                                 \
        } catch (const exception_type&) {                                               \
            thrown_ = true;                                                             \
        }                                                                               \
        if (!thrown_) {                                                                 \
            ::test::fail(__FILE__, __LINE__, "CHECK_THROWS(" #expression ", " #exception_type ")"); \
        }                                                                               \
    } while (0)

int main() {
    for (const ::test::Case& test_case : ::test::cases()) {
        const int before = ::test::failures();
        std::printf("  %s\n", test_case.name);
        std::fflush(stdout);
        try {
            test_case.run();
        } catch (const std::exception& error) {
            ::test::fail(__FILE__, __LINE__, std::string("unexpected exception: ") + error.what());
        }
        if (::test::failures() != before) std::printf("  FAILED: %s\n", test_case.name);
    }

    const int failed = ::test::failures();
    std::printf("%zu tests, %d failed checks\n", ::test::cases().size(), failed);
    return failed == 0 ? 0 : 1;
}
