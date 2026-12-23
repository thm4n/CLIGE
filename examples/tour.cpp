// A moving tour of what CLIGE draws: panes, text, cell shapes, half-block
// pixels and braille pixels. Resize the terminal while it runs. Ctrl+C quits.

#include <clige.hpp>

#include <cmath>
#include <format>

using clige::Color;

namespace {

// Goes 0 -> range -> 0 -> range ... as time passes.
float bounce(float time, float range) {
    if (range <= 0) return 0;
    const float phase = std::fmod(time, 2 * range);
    return phase < range ? phase : 2 * range - phase;
}

void draw_cells(clige::Canvas& where, float time) {
    where.box(0, 0, where.width(), where.height(), Color::cyan, clige::Border::rounded);
    where.text(2, 0, " cells ", Color::cyan);

    auto inside = where.pane(1, 1, where.width() - 2, where.height() - 2);
    const int w = inside.width();
    const int h = inside.height();

    inside.fill_rect(1, 1, 14, 3, Color::blue);
    inside.text(3, 2, "text on it", {.fg = Color::white, .bold = true});

    inside.ellipse(w / 2, h / 2 + 1, w / 3, h / 4, U'o', Color::yellow);
    inside.fill_triangle(w - 12, h - 2, w - 2, h - 2, w - 7, h - 7, U'#', Color::green);

    const int x = static_cast<int>(bounce(time * 12, static_cast<float>(w - 3)));
    inside.text(x, h - 1, "~~>", Color::magenta);
}

void draw_pixels(clige::Canvas& where, float time) {
    where.box(0, 0, where.width(), where.height(), Color::orange, clige::Border::double_);
    where.text(2, 0, " pixels ", Color::orange);

    auto inside = where.pane(1, 1, where.width() - 2, where.height() - 2);

    // A sine wave in braille: 2 x 4 dots per cell.
    auto dots = inside.pixels(clige::PixelMode::braille);
    const float middle = static_cast<float>(dots.height()) / 2;
    for (int x = 0; x < dots.width(); ++x) {
        const float y = middle + std::sin(static_cast<float>(x) * 0.12f + time * 3) * middle * 0.8f;
        dots.point(x, static_cast<int>(y), Color::green);
    }

    // A bouncing ball in half-blocks: square pixels, so it stays round.
    auto px = inside.pixels();
    const int radius = 4;
    const int x = radius + static_cast<int>(bounce(time * 25, static_cast<float>(px.width() - 2 * radius - 1)));
    const int y = radius + static_cast<int>(bounce(time * 17, static_cast<float>(px.height() - 2 * radius - 1)));
    px.fill_circle(x, y, radius, Color::red);
    px.circle(x, y, radius, Color::white);
}

}  // namespace

int main() {
    clige::Screen screen;
    float time = 0;

    while (screen.open()) {
        time += screen.dt();
        screen.clear();

        auto [body, status] = screen.split_y(-1);
        auto [left, right] = body.split_x(body.width() / 2);

        draw_cells(left, time);
        draw_pixels(right, time);

        const float fps = screen.dt() > 0 ? 1 / screen.dt() : 0;
        status.fill_rect(0, 0, status.width(), 1, Color::gray);
        status.text(1, 0, std::format("{}x{}  {:.0f} fps  Ctrl+C to quit", screen.width(), screen.height(), fps),
                    Color::black);

        screen.present();
    }
}
