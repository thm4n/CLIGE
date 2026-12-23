// The example from the top of the README: a border, a greeting and a circle.
// Ctrl+C quits.

#include <clige.hpp>
using clige::Color;

int main() {
    clige::Screen screen;                    // takes over the terminal, gives it back on exit

    while (screen.open()) {                  // false after Ctrl+C
        screen.clear();

        screen.box(0, 0, screen.width(), screen.height(), Color::cyan);
        screen.text(2, 1, "Hello, terminal!", Color::green);
        screen.text(2, 2, "Press Ctrl+C to quit.");

        auto px = screen.pixels();           // finer grid for smooth shapes
        px.fill_circle(px.width() / 2, px.height() / 2, 10, Color::red);

        screen.present();                    // show the frame
    }
}
