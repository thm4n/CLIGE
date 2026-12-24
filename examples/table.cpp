// A table you can filter: the planets and some of their moons. Type to
// filter, Up and Down to move, Enter (or a click on the selected row) to
// pick. Esc or Ctrl+C quits.

#include <clige.hpp>

#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace {

struct Body {
    const char* name;
    const char* orbits;
    const char* diameter;  // in km
};

const Body bodies[] = {
    {"Mercury", "the Sun", "4,879"},   {"Venus", "the Sun", "12,104"},   {"Earth", "the Sun", "12,756"},
    {"Moon", "Earth", "3,475"},        {"Mars", "the Sun", "6,792"},     {"Phobos", "Mars", "22"},
    {"Deimos", "Mars", "12"},          {"Jupiter", "the Sun", "142,984"}, {"Io", "Jupiter", "3,643"},
    {"Europa", "Jupiter", "3,122"},    {"Ganymede", "Jupiter", "5,268"}, {"Callisto", "Jupiter", "4,821"},
    {"Saturn", "the Sun", "120,536"},  {"Enceladus", "Saturn", "504"},   {"Rhea", "Saturn", "1,527"},
    {"Titan", "Saturn", "5,150"},      {"Uranus", "the Sun", "51,118"},  {"Titania", "Uranus", "1,577"},
    {"Oberon", "Uranus", "1,523"},     {"Neptune", "the Sun", "49,528"}, {"Triton", "Neptune", "2,707"},
    {"Pluto", "the Sun", "2,377"},     {"Charon", "Pluto", "1,212"},
};

std::string lower(std::string text) {
    for (char& ch : text) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return text;
}

// The rows whose name, or what they orbit, has the filter in it.
std::vector<std::vector<std::string>> rows_for(const std::string& filter) {
    const std::string wanted = lower(filter);
    std::vector<std::vector<std::string>> rows;
    for (const Body& body : bodies) {
        const bool matches = lower(body.name).find(wanted) != std::string::npos ||
                             lower(body.orbits).find(wanted) != std::string::npos;
        if (matches) rows.push_back({body.name, body.orbits, body.diameter});
    }
    return rows;
}

}  // namespace

int main() {
    clige::Screen screen;
    screen.mouse(true);

    clige::Input filter{.placeholder = "type to filter"};
    clige::Table table{
        .columns = {{"Name"}, {"Orbits"}, {"Diameter (km)", 14, clige::Align::right}},
        .rows = rows_for(""),
    };
    std::string picked = "Enter, or a click on the selected row, picks it";

    while (screen.open()) {
        while (auto event = screen.poll()) {
            if (event->key == clige::Key::escape) screen.close();

            // Both have the keyboard at once. The field leaves Up, Down and the page keys alone, and
            // the table has no use for letters. Home and End would move both: they go to the table.
            const bool for_the_table_only = event->key == clige::Key::home || event->key == clige::Key::end;
            const std::string before = filter.text;
            if (!for_the_table_only) filter.handle(*event);
            if (filter.text != before) {
                table.rows = rows_for(filter.text);
                table.selected = 0;
            }

            if (table.handle(*event)) {
                const std::vector<std::string>& row = table.rows[static_cast<std::size_t>(table.selected)];
                picked = row[0] + " orbits " + row[1] + " and is " + row[2] + " km across";
            }
        }

        screen.clear();

        auto [search, rest] = screen.split_y(1);
        auto [content, footer] = rest.split_y(-1);

        search.text(0, 0, "Filter:", {.bold = true});
        filter.draw(search.pane(8, 0, 30, 1));

        // An empty row above the table and one below it.
        table.draw(content.pane(0, 1, content.width(), content.height() - 2));

        clige::Label{.text = picked, .wrap = false, .style = clige::Color::yellow}.draw(footer);

        screen.present();
    }
}
