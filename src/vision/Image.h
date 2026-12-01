#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace undek {

// Plain 0xRRGGBB pixels, row-major starting from the top.
struct ImageFrame {
    int width = 0;
    int height = 0;
    // Desktop coordinate of pixel (0,0). Non-zero when a capture starts left of
    // or above the primary monitor, which is normal on a multi-monitor desk.
    int origin_x = 0;
    int origin_y = 0;
    std::vector<uint32_t> pixels;

    int desktopX(int x) const { return origin_x + x; }
    int desktopY(int y) const { return origin_y + y; }

    bool valid() const {
        return width > 0 && height > 0 &&
               pixels.size() == static_cast<size_t>(width) * static_cast<size_t>(height);
    }
    uint32_t at(int x, int y) const {
        return pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
    }
};

struct ImageMatch {
    int x = 0; // top-left of the match
    int y = 0;
    int width = 0;
    int height = 0;
    double score = 0.0; // 1.0 means every pixel was inside tolerance and identical

    int centerX() const { return x + width / 2; }
    int centerY() const { return y + height / 2; }
};

// Uncompressed 24/32-bit BMP. Kept separate from loadImage() because it is the
// only decoder that runs on bytes from anywhere: the fuzz target feeds it
// directly, and a BMP has no header tricks to walk through.
bool loadBmp(const std::string& path, ImageFrame& out, std::string& error);
bool decodeBmp(const std::vector<uint8_t>& bytes, ImageFrame& out, std::string& error,
               const std::string& name = {});
bool saveBmp(const std::string& path, const ImageFrame& frame, std::string& error);

// The formats a grab can be saved as. The extension decides: .bmp, .png or
// .jpg/.jpeg, and anything else is refused by name instead of being written as
// something nothing reads back. JPEG is lossy, so it is written at quality 90.
bool saveImage(const std::string& path, const ImageFrame& frame, std::string& error);
// The same bytes without touching the disk, so a caller can look at them first.
bool encodeImage(const ImageFrame& frame, const std::string& extension, int quality,
                 std::vector<uint8_t>& out, std::string& error);

// BMP, PNG or JPEG, decided by the bytes rather than the extension, so a PNG
// saved as shot.bmp still loads. Transparency is flattened: a PNG with an
// alpha channel is compared by its colour channels alone, since a screen has
// nothing to blend it with. `name` only shows up in error messages.
bool loadImage(const std::string& path, ImageFrame& out, std::string& error);
bool decodeImage(const std::vector<uint8_t>& bytes, ImageFrame& out, std::string& error,
                 const std::string& name = {});

// A rectangle of a frame, given in frame coordinates, which is how the editor
// turns a grab into a template. Refused when it isn't inside the frame.
bool cropFrame(const ImageFrame& src, int x, int y, int width, int height, ImageFrame& out,
               std::string& error);

// Largest per-channel difference between two colours, 0-255.
int channelDistance(uint32_t a, uint32_t b);

// Scans the frame and keeps the best spot where every pixel is within
// `tolerance` of the template. Ties go to the first one found.
// `checkpoint` runs once per row so a big scan can be interrupted; whatever it
// throws comes straight back out. `first_match` returns on the first hit
// instead of scanning the rest for a better score, which is all a yes/no check
// like ImageExists needs.
// The part of the desktop to search, in desktop coordinates. A zero width or
// height means the whole capture. The rectangle is clamped to the frame, and one
// that misses it entirely matches nothing.
struct SearchArea {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    bool set() const { return width > 0 && height > 0; }
    // Two checks asking for the same rectangle can share one capture.
    bool operator==(const SearchArea& other) const {
        return x == other.x && y == other.y && width == other.width && height == other.height;
    }
    bool operator!=(const SearchArea& other) const { return !(*this == other); }
};

// How a search treats the template before comparing it.
struct MatchOptions {
    // 100 compares the template as it is. Anything else resamples it first, so
    // a picture cropped at 100% still matches on a 125% display.
    int scale_percent = 100;
    // How far either side of scale_percent to look, in steps of 2. Zero compares
    // the one scale. Counting ignores the span: a copy only has one size.
    int scale_span_percent = 0;
    // A colour in the template that means "whatever is here". Those pixels are
    // not compared and not used as anchor points, so a crop with its background
    // flood filled with this colour matches over an animation or a tooltip.
    bool ignore_set = false;
    uint32_t ignore_color = 0;
};

// Filled in when a search finds nothing, so the log can say where it got
// closest and what tolerance that spot would have needed instead of only
// "not on screen".
struct SearchReport {
    bool has_closest = false;
    int closest_x = 0;
    int closest_y = 0;
    // The tolerance the closest position would need, worked out with one full
    // compare at that spot. 255 means it looks nothing like the template.
    int needed_tolerance = 255;
    // How many matches the whole scan saw, which only differs from 0 or 1 when
    // the caller asked for the second, third and so on.
    int matches = 0;
};

// One pixel that matched a colour search. Coordinates are desktop coordinates,
// the same as an ImageMatch, so it can be clicked without shifting it.
struct ColorHit {
    int x = 0;
    int y = 0;
    uint32_t color = 0;
};

// The first pixel inside the area within `tolerance` of `color`, in reading
// order. This is the whole screen when no area is given, which is the point:
// PixelAt needs a coordinate, and the colour a macro is looking for usually
// isn't at a fixed one.
std::optional<ColorHit> findColor(const ImageFrame& frame, uint32_t color, int tolerance = 0,
                                  const SearchArea& area = {},
                                  const std::function<void()>& checkpoint = nullptr);

// The match closest to (x, y), which is what FindColorSpiral returns. A point
// given in desktop coordinates, and a scan of the whole area rather than a stop
// at the first ring, so the answer doesn't depend on the order pixels happen to
// be visited in.
std::optional<ColorHit> findNearestColor(const ImageFrame& frame, uint32_t color, int x, int y,
                                         int tolerance = 0, const SearchArea& area = {},
                                         const std::function<void()>& checkpoint = nullptr);

// Returns the `index`th match in row-major order, skipping the footprint of
// every match it passes, so a repeated picture counts once per copy. `index`
// past 1 turns `first_match` into a no-op. `report` may be null, and the
// bookkeeping behind it is skipped entirely in that case. `count_only` asks how
// many copies there are instead of where one is, and returns nothing, so a
// search that finds none is an answer rather than a miss.
std::optional<ImageMatch> findImage(const ImageFrame& haystack, const ImageFrame& needle,
                                    int tolerance = 0,
                                    const std::function<void()>& checkpoint = nullptr,
                                    bool first_match = false, const SearchArea& area = {},
                                    int index = 1, const MatchOptions& options = {},
                                    SearchReport* report = nullptr, bool count_only = false);

} // namespace undek
