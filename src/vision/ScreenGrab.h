#pragma once

#include "vision/Image.h"

#include <string>

namespace undek {

// Captures the desktop into an ImageFrame. On Windows the frame's (0,0) is the
// top-left of whatever was captured, so coordinates match what a screenshot
// would show.
class ScreenGrab {
public:
    // Every monitor, which is what a one-off grab and a whole desktop search
    // both want.
    static bool capture(ImageFrame& out, std::string& error);
    // Just the given rectangle, clamped to the desktop. A search that names a
    // region only needs that part of the screen, and the copy is the expensive
    // half of a check on a large desktop.
    static bool capture(const SearchArea& area, ImageFrame& out, std::string& error);
};

} // namespace undek
