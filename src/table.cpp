// Table: rows and columns, with a title row that stays in place. The rows
// behave like those of a List (src/rows.cpp); what is here is the columns.

#include <clige/widgets.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include "rows.hpp"
#include "text_fit.hpp"

namespace clige {

namespace {

// Between two columns.
constexpr int gap = 1;

// The cells a column has on every row.
struct Span {
    int x = 0;
    int width = 0;
};

int count(const std::vector<std::vector<std::string>>& rows) noexcept {
    const std::size_t most = static_cast<std::size_t>(std::numeric_limits<int>::max());
    return static_cast<int>(std::min(rows.size(), most));
}

// A table whose columns have no titles has no title row.
int title_rows(const std::vector<Column>& columns) noexcept {
    const auto has_title = [](const Column& column) { return !column.title.empty(); };
    return std::any_of(columns.begin(), columns.end(), has_title) ? 1 : 0;
}

// Where each column goes in `width` cells. A column with a width gets it;
// the others share what is left, and the first of them get the cells that
// cannot be shared out evenly. What sticks out on the right is cut off.
std::vector<Span> layout(const std::vector<Column>& columns, int width) {
    long long taken = 0;
    long long sharing = 0;
    for (const Column& column : columns) {
        if (column.width > 0) {
            taken += column.width;
        } else {
            sharing += 1;
        }
    }
    if (!columns.empty()) taken += static_cast<long long>(columns.size() - 1) * gap;

    const long long left_over = std::max(0LL, width - taken);
    const int share = sharing > 0 ? static_cast<int>(left_over / sharing) : 0;
    long long one_more = sharing > 0 ? left_over % sharing : 0;

    std::vector<Span> spans;
    spans.reserve(columns.size());
    long long x = 0;
    for (const Column& column : columns) {
        long long wanted = column.width;
        if (column.width <= 0) {
            wanted = share;
            if (one_more > 0) {
                wanted += 1;
                one_more -= 1;
            }
        }
        const long long room = std::max(0LL, width - x);
        spans.push_back({static_cast<int>(std::min<long long>(x, width)), static_cast<int>(std::min(wanted, room))});
        x += wanted + gap;
    }
    return spans;
}

}  // namespace

bool Table::handle(const Event& event) {
    const detail::Rows shared{count(this->rows), title_rows(this->columns), this->selected, this->top,
                              this->drawn,       this->focused,             this->style,    this->highlight};
    return detail::handle_rows(shared, event, false);
}

void Table::draw(Canvas& canvas) {
    const int width = canvas.width();
    const int titles = title_rows(this->columns);
    const detail::Rows shared{count(this->rows), titles,        this->selected, this->top,
                              this->drawn,       this->focused, this->style,    this->highlight};

    // The columns are as wide in the title row as in the rows, where a
    // scroll bar may take the last cell.
    const int rows_in_view = std::max(0, canvas.height() - titles);
    const bool scroll_bar = detail::needs_scroll_bar(shared.count, width, rows_in_view);
    const std::vector<Span> spans = layout(this->columns, scroll_bar ? width - 1 : width);

    if (titles > 0) {
        // The whole row, so that an underline in `header` runs from edge to edge.
        canvas.fill_rect(0, 0, width, 1, U' ', this->header);
        for (std::size_t index = 0; index < this->columns.size(); ++index) {
            const Column& column = this->columns[index];
            detail::put_fitted(canvas, spans[index].x, 0, column.title, spans[index].width, this->header, column.align);
        }
    }

    detail::draw_rows(shared, canvas, true, [&](Canvas& body, int row, int y, int, const Style& look) {
        // A row with fewer texts than there are columns leaves the rest empty.
        const std::vector<std::string>& texts = this->rows[static_cast<std::size_t>(row)];
        const std::size_t cells = std::min(texts.size(), this->columns.size());
        for (std::size_t index = 0; index < cells; ++index) {
            const Span& span = spans[index];
            detail::put_fitted(body, span.x, y, texts[index], span.width, look, this->columns[index].align);
        }
    });
}

}  // namespace clige
