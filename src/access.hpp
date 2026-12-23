// Internal: lets library code and the unit tests see the area behind a canvas.

#pragma once

#include <clige/canvas.hpp>

namespace clige::detail {

struct Access {
    static const Area& area(const Canvas& canvas) noexcept { return canvas._area; }
};

}  // namespace clige::detail
