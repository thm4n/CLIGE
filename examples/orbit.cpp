// A small solar system. It uses a bit of everything CLIGE draws:
//
//   - a color gradient made of solid cells, behind everything else
//   - braille dots for the fine things: stars, orbits, the comet
//   - half-block pixels for the round things: sun, planets, moon
//   - a buffer drawn once and stamped every frame: the space probe
//   - panes, a box, styled text and lines for the panel on the right
//
// Resize the terminal while it runs. Ctrl+C quits.

#include <clige.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>
#include <string>
#include <string_view>

using clige::Color;

namespace {

constexpr float full_turn = 2 * std::numbers::pi_v<float>;

struct Planet {
    const char* name;
    Color color;
    float distance;  // from the sun, as a part of the widest orbit: 0 .. 1
    float year;      // seconds for one trip around the sun
    int radius;      // in half-block pixels
};

constexpr std::array planets{
    Planet{"Mercury", Color::hex(0xB9AD9E), 0.36f, 4.0f, 1},
    Planet{"Venus", Color::hex(0xE8C070), 0.54f, 7.0f, 2},
    Planet{"Earth", Color::hex(0x4C9BE8), 0.75f, 11.0f, 2},
    Planet{"Mars", Color::hex(0xD8553A), 1.00f, 18.0f, 1},
};

// A place in the space view, measured in braille dots.
struct Spot {
    float x;
    float y;
};

// The sun's place and the size of the widest orbit, in braille dots.
struct Orbits {
    Spot sun;
    float rx;
    float ry;
};

// The system is seen at an angle, so its orbits are ellipses: as wide as the
// view allows, never taller than wide and never flatter than 1:3.
Orbits fit_orbits(int dots_wide, int dots_high) {
    float rx = static_cast<float>(dots_wide) / 2 - 6;
    float ry = static_cast<float>(dots_high) / 2 - 6;
    ry = std::min(ry, rx * 0.8f);
    rx = std::min(rx, ry * 3);

    const Spot middle{static_cast<float>(dots_wide) / 2, static_cast<float>(dots_high) / 2};
    return {middle, std::max(rx, 1.0f), std::max(ry, 1.0f)};
}

Spot on_orbit(const Orbits& orbits, float distance, float angle) {
    const float x = orbits.sun.x + std::cos(angle) * orbits.rx * distance;
    const float y = orbits.sun.y + std::sin(angle) * orbits.ry * distance;
    return {x, y};
}

int whole(float value) {
    return static_cast<int>(std::lround(value));
}

// The color `amount` of the way from one color to another (0 .. 1).
Color mix(Color from, Color to, float amount) {
    const auto channel = [amount](float a, float b) {
        return static_cast<std::uint8_t>(std::lround(a + (b - a) * amount));
    };
    return Color::rgb(channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b));
}

// A number from 0 to 1 that looks random but is always the same for the
// same `n`, so the stars stay where they are from frame to frame.
float scatter(unsigned n) {
    n = n * 747796405u + 2891336453u;
    n = ((n >> ((n >> 28) + 4)) ^ n) * 277803737u;
    n ^= n >> 22;
    return static_cast<float>(n & 0xFFFFFF) / static_cast<float>(0x1000000);
}

// The space probe: drawn once, stamped wherever it flies. The cells around
// its antenna were never drawn, so the sky shows through them.
clige::Buffer make_probe() {
    clige::Buffer probe(7, 2);
    probe.put(3, 0, U'┬', Color::gray);
    probe.text(0, 1, "[]", Color::blue);
    probe.text(2, 1, "-o-", {.fg = Color::white, .bold = true});
    probe.text(5, 1, "[]", Color::blue);
    return probe;
}

// Night sky: one solid row of cells per shade. Everything drawn on top keeps
// this background.
void draw_sky(clige::Canvas& where) {
    const Color top = Color::hex(0x04050D);
    const Color bottom = Color::hex(0x1B1036);
    for (int y = 0; y < where.height(); ++y) {
        const float down = static_cast<float>(y) / static_cast<float>(std::max(where.height() - 1, 1));
        where.fill_rect(0, y, where.width(), 1, {.bg = mix(top, bottom, down)});
    }
}

void draw_stars(clige::Pixels& dots, float time) {
    const unsigned count = static_cast<unsigned>(dots.width() * dots.height() / 220);
    for (unsigned i = 0; i < count; ++i) {
        const int x = static_cast<int>(scatter(3 * i) * static_cast<float>(dots.width()));
        const int y = static_cast<int>(scatter(3 * i + 1) * static_cast<float>(dots.height()));
        const float own = scatter(3 * i + 2);
        const float twinkle = 0.5f + 0.5f * std::sin(time * (0.6f + 2 * own) + own * full_turn);
        dots.point(x, y, mix(Color::hex(0x3B3F58), Color::hex(0xE6ECFF), twinkle));
    }
}

// The comet swings through the system on its own path; its tail always
// points away from the sun and fades out.
void draw_comet(clige::Pixels& dots, const Orbits& orbits, float time) {
    const float angle = time * 0.4f;
    const float head_x = orbits.sun.x + std::cos(angle) * orbits.rx * 1.25f;
    const float head_y = orbits.sun.y + std::sin(angle + 0.9f) * orbits.ry * 0.6f;

    // One step along the tail: 3 dots, straight away from the sun.
    const float from_sun = std::max(std::hypot(head_x - orbits.sun.x, head_y - orbits.sun.y), 1.0f);
    const float step_x = (head_x - orbits.sun.x) / from_sun * 3;
    const float step_y = (head_y - orbits.sun.y) / from_sun * 3;

    const int pieces = 6;
    for (int i = pieces - 1; i >= 0; --i) {
        const float near = static_cast<float>(i);
        const float far = static_cast<float>(i + 1);
        const Color color = mix(Color::hex(0xC8F4FF), Color::hex(0x223A66), near / pieces);
        dots.line(whole(head_x + step_x * near), whole(head_y + step_y * near), whole(head_x + step_x * far),
                  whole(head_y + step_y * far), color);
    }
    dots.fill_circle(whole(head_x), whole(head_y), 1, Color::white);
}

void draw_space(clige::Canvas& where, const clige::Buffer& probe, float time) {
    draw_sky(where);

    // Two grids over the same cells. Braille has 2 x 4 dots per cell, half
    // blocks have 1 x 2 pixels, so a half-block pixel is two dots wide and
    // two dots high.
    auto dots = where.pixels(clige::PixelMode::braille);
    auto blocks = where.pixels(clige::PixelMode::half);
    const Orbits orbits = fit_orbits(dots.width(), dots.height());

    draw_stars(dots, time);
    for (const Planet& planet : planets) {
        dots.ellipse(whole(orbits.sun.x), whole(orbits.sun.y), whole(orbits.rx * planet.distance),
                     whole(orbits.ry * planet.distance), Color::hex(0x444A6B));
    }
    draw_comet(dots, orbits, time);

    // The sun, with a glow that breathes.
    const int sun_x = whole(orbits.sun.x / 2);
    const int sun_y = whole(orbits.sun.y / 2);
    const int sun_radius = std::clamp(whole(orbits.ry * 0.07f), 2, 6);
    const int glow = 2 * sun_radius + 2 + whole(0.5f + 0.5f * std::sin(time * 2));
    dots.circle(whole(orbits.sun.x), whole(orbits.sun.y), glow, Color::hex(0xB3541E));
    blocks.fill_circle(sun_x, sun_y, sun_radius, Color::orange);
    blocks.fill_circle(sun_x, sun_y, sun_radius - 1, Color::yellow);

    for (const Planet& planet : planets) {
        const float angle = time / planet.year * full_turn;
        const Spot at = on_orbit(orbits, planet.distance, angle);
        blocks.fill_circle(whole(at.x / 2), whole(at.y / 2), planet.radius, planet.color);

        if (std::string_view(planet.name) == "Earth") {
            const float moon = time * 2.2f;
            const int moon_x = whole(at.x / 2 + std::cos(moon) * 5);
            const int moon_y = whole(at.y / 2 + std::sin(moon) * 4);
            blocks.point(moon_x, moon_y, Color::hex(0xD0D0D0));
        }
    }

    // The probe drifts across the top and comes back in on the other side.
    const float lap = static_cast<float>(where.width() + 2 * probe.width());
    const int probe_x = whole(std::fmod(time * 5, lap)) - probe.width();
    const int probe_y = 3 + whole(std::sin(time * 0.7f));
    where.draw(probe_x, probe_y, probe);

    where.text(2, 1, "CLIGE", {.fg = Color::white, .bold = true});
    where.text(8, 1, "a small solar system", {.fg = Color::gray, .italic = true});
}

void draw_panel(clige::Canvas& where, float time) {
    where.fill_rect(0, 0, where.width(), where.height(), {.bg = Color::hex(0x14141C)});
    where.box(0, 0, where.width(), where.height(), Color::gray, clige::Border::rounded);
    where.text(2, 0, " planets ", {.fg = Color::white, .bold = true});

    auto inside = where.pane(2, 2, where.width() - 4, where.height() - 3);
    int row = 0;
    for (const Planet& planet : planets) {
        const float years = time / planet.year;
        const std::string label = std::format("year {}", static_cast<int>(years) + 1);

        inside.point(0, row, planet.color);  // one solid cell in the planet's color
        inside.text(2, row, planet.name, {.bold = true});
        inside.text(inside.width() - clige::text_width(label), row, label, Color::gray);

        // How far through its year the planet is.
        const int done = static_cast<int>((years - std::floor(years)) * static_cast<float>(inside.width()));
        inside.hline(0, row + 1, inside.width(), Color::hex(0x4A4A58));
        if (done > 0) inside.line(0, row + 1, done - 1, row + 1, U'━', planet.color);

        row += 3;
    }

    // What is drawn with what, when there is room left for it.
    const clige::Style note{.fg = Color::gray, .italic = true};
    if (inside.height() - row >= 5) {
        const int y = inside.height() - 5;
        inside.text(0, y, "▀ half-block pixels", Color::white);
        inside.text(2, y + 1, "sun, planets, moon", note);
        inside.text(0, y + 3, "⠿ braille dots", Color::white);
        inside.text(2, y + 4, "stars, orbits, comet", note);
    }
}

void draw_status(clige::Canvas& where, const clige::Screen& screen) {
    const float fps = screen.dt() > 0 ? 1 / screen.dt() : 0;
    where.fill_rect(0, 0, where.width(), 1, Color::gray);
    where.text(1, 0, std::format("orbit  {}x{}  {:.0f} fps  Ctrl+C to quit", screen.width(), screen.height(), fps),
               Color::black);
}

}  // namespace

int main() {
    clige::Screen screen;
    const clige::Buffer probe = make_probe();
    float time = 0;

    while (screen.open()) {
        time += screen.dt();
        screen.clear();

        // The layout is rebuilt every frame, so it follows the terminal size.
        auto [body, status] = screen.split_y(-1);
        const int panel_width = body.width() >= 70 ? 28 : 0;  // too narrow: leave the panel out
        auto [space, panel] = body.split_x(body.width() - panel_width);

        draw_space(space, probe, time);
        if (panel_width > 0) draw_panel(panel, time);
        draw_status(status, screen);

        screen.present();
    }
}
