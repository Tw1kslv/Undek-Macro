#include "vision/Image.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <fstream>

// PNG and JPEG are the formats people actually have a picture in, so the
// decoder is vendored rather than asking for a screenshot tool that saves BMP.
// Only those two are compiled in, which is why the binary doesn't grow by the
// whole of stb.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 32768
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include "stb_image.h"
#pragma GCC diagnostic pop
#else
#include "stb_image.h"
#endif

// Writing is only for what the editor's grab cuts, and only two of the three
// formats need a compressor, so this one is vendored next to the decoder.
#define STB_IMAGE_WRITE_IMPLEMENTATION
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wtype-limits"
#include "stb_image_write.h"
#pragma GCC diagnostic pop
#else
#include "stb_image_write.h"
#endif

namespace undek {

namespace {

uint16_t readU16(const std::vector<uint8_t>& b, size_t at) {
    return static_cast<uint16_t>(b[at] | (b[at + 1] << 8));
}

uint32_t readU32(const std::vector<uint8_t>& b, size_t at) {
    return static_cast<uint32_t>(b[at]) | (static_cast<uint32_t>(b[at + 1]) << 8) |
           (static_cast<uint32_t>(b[at + 2]) << 16) | (static_cast<uint32_t>(b[at + 3]) << 24);
}

void writeU16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(static_cast<uint8_t>(v & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void writeU32(std::vector<uint8_t>& b, uint32_t v) {
    b.push_back(static_cast<uint8_t>(v & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

uint32_t rgb(int r, int g, int b) {
    return (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) |
           static_cast<uint32_t>(b);
}

} // namespace

int channelDistance(uint32_t a, uint32_t b) {
    int worst = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const int da = static_cast<int>((a >> shift) & 0xFF);
        const int db = static_cast<int>((b >> shift) & 0xFF);
        worst = (std::max)(worst, da > db ? da - db : db - da);
    }
    return worst;
}

namespace {

// The whole file is read into memory, so its size is checked first: a stray
// shortcut to a video shouldn't become a multi-gigabyte allocation before the
// header has had a chance to say it isn't a picture.
constexpr uint64_t kMaxFileBytes = 64ull * 1024ull * 1024ull * 4ull + 4096ull;
constexpr long long kMaxPixels = 64ll * 1024ll * 1024ll;

bool readBytes(const std::string& path, std::vector<uint8_t>& out, std::string& error,
               const char* what) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "can't open " + path;
        return false;
    }
    file.seekg(0, std::ios::end);
    const std::streamoff file_size = file.tellg();
    if (file_size < 0) {
        error = "can't read " + path;
        return false;
    }
    if (static_cast<uint64_t>(file_size) > kMaxFileBytes) {
        error =
            std::string(what) + " is too large to load: " + std::to_string(file_size) + " bytes";
        return false;
    }
    file.seekg(0, std::ios::beg);
    out.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return true;
}

bool looksPng(const std::vector<uint8_t>& b) {
    return b.size() >= 8 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G' &&
           b[4] == 0x0D && b[5] == 0x0A && b[6] == 0x1A && b[7] == 0x0A;
}

bool looksJpeg(const std::vector<uint8_t>& b) {
    return b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF;
}

bool looksBmp(const std::vector<uint8_t>& b) {
    return b.size() >= 2 && b[0] == 'B' && b[1] == 'M';
}

} // namespace

bool loadBmp(const std::string& path, ImageFrame& out, std::string& error) {
    std::vector<uint8_t> bytes;
    if (!readBytes(path, bytes, error, "BMP")) return false;
    return decodeBmp(bytes, out, error, path);
}

bool loadImage(const std::string& path, ImageFrame& out, std::string& error) {
    std::vector<uint8_t> bytes;
    if (!readBytes(path, bytes, error, "picture")) return false;
    return decodeImage(bytes, out, error, path);
}

bool decodeImage(const std::vector<uint8_t>& bytes, ImageFrame& out, std::string& error,
                 const std::string& name) {
    // A BMP goes through this project's own reader so its header checks, and the
    // fuzz corpus built on them, stay the ones in use.
    if (looksBmp(bytes)) return decodeBmp(bytes, out, error, name);
    if (!looksPng(bytes) && !looksJpeg(bytes)) {
        error = "not a BMP, PNG or JPG";
        return false;
    }
    if (bytes.size() > static_cast<size_t>(INT_MAX)) {
        error = "picture is too large to decode";
        return false;
    }

    int w = 0;
    int h = 0;
    int channels = 0;
    // stbi_info reads the header and nothing else, so a picture that declares a
    // size this app won't take is refused before the decoder allocates a pixel
    // buffer for it. The same checks run again after the load, since the header
    // and the pixel data are two different claims.
    if (!stbi_info_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &channels)) {
        const char* why = stbi_failure_reason();
        error = why && *why ? std::string("can't decode: ") + why : "can't decode the picture";
        return false;
    }
    if (w <= 0 || h <= 0 || w > 32768 || h > 32768 || static_cast<long long>(w) * h > kMaxPixels) {
        error = "picture dimensions are out of range";
        return false;
    }

    stbi_uc* data =
        stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &channels, 4);
    if (!data) {
        const char* why = stbi_failure_reason();
        error = why && *why ? std::string("can't decode: ") + why : "can't decode the picture";
        return false;
    }
    if (w <= 0 || h <= 0 || w > 32768 || h > 32768 || static_cast<long long>(w) * h > kMaxPixels) {
        stbi_image_free(data);
        error = "picture dimensions are out of range";
        return false;
    }

    out.width = w;
    out.height = h;
    out.origin_x = 0;
    out.origin_y = 0;
    out.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h), 0u);
    for (size_t i = 0; i < out.pixels.size(); ++i) {
        const stbi_uc* p = data + i * 4;
        out.pixels[i] = rgb(p[0], p[1], p[2]);
    }
    stbi_image_free(data);
    return true;
}

bool decodeBmp(const std::vector<uint8_t>& bytes, ImageFrame& out, std::string& error,
               const std::string& name) {
    if (bytes.size() < 54 || bytes[0] != 'B' || bytes[1] != 'M') {
        error = "not a BMP file" + (name.empty() ? std::string() : ": " + name);
        return false;
    }

    const uint32_t data_offset = readU32(bytes, 10);
    const uint32_t dib_size = readU32(bytes, 14);
    if (dib_size < 40) {
        error = "unsupported BMP header";
        return false;
    }
    if (dib_size > bytes.size() - 14) {
        error = "BMP header claims more data than the buffer holds";
        return false;
    }
    const int32_t width = static_cast<int32_t>(readU32(bytes, 18));
    const int32_t height = static_cast<int32_t>(readU32(bytes, 22));
    const uint16_t planes = readU16(bytes, 26);
    const uint16_t bpp = readU16(bytes, 28);
    const uint32_t compression = readU32(bytes, 30);

    if (compression != 0) {
        error = "compressed BMP is not supported";
        return false;
    }
    if (planes != 1) {
        error = "BMP header is malformed: image planes is " + std::to_string(planes) + ", not 1";
        return false;
    }
    if (bpp != 24 && bpp != 32) {
        error = "only 24-bit and 32-bit BMP is supported";
        return false;
    }
    if (width <= 0 || height == 0) {
        error = "BMP has an empty image";
        return false;
    }

    // A template is a small crop, and every scan compares the whole thing, so a
    // ridiculous header gets refused before it can ask for gigabytes.
    constexpr int kMaxSide = 32768;
    constexpr uint64_t kMaxPixels = 64ull * 1024ull * 1024ull;
    const int64_t rows64 = height < 0 ? -static_cast<int64_t>(height) : height;
    if (width > kMaxSide || rows64 > kMaxSide ||
        static_cast<uint64_t>(width) * static_cast<uint64_t>(rows64) > kMaxPixels) {
        error = "BMP is too large (limit is 32768 px per side and 64M pixels)";
        return false;
    }
    const int rows = static_cast<int>(rows64);

    const bool top_down = height < 0;
    const int channels = bpp / 8;
    const uint64_t stride =
        ((static_cast<uint64_t>(width) * static_cast<uint64_t>(channels)) + 3ull) & ~3ull;
    // Pixels start after the header that describes them, whatever its size. An
    // offset of 54 only holds for the 40-byte header this writer produces.
    const uint64_t header_end = 14ull + static_cast<uint64_t>(dib_size);
    if (static_cast<uint64_t>(data_offset) < header_end) {
        error = "BMP pixel data starts inside its header";
        return false;
    }
    if (data_offset > bytes.size() ||
        stride * static_cast<uint64_t>(rows) > static_cast<uint64_t>(bytes.size() - data_offset)) {
        error = "BMP is truncated";
        return false;
    }

    ImageFrame frame;
    frame.width = width;
    frame.height = rows;
    frame.pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(rows), 0u);

    for (int y = 0; y < rows; ++y) {
        const int src_row = top_down ? y : (rows - 1 - y);
        const size_t row_start = data_offset + static_cast<size_t>(src_row) * stride;
        for (int x = 0; x < width; ++x) {
            const size_t p = row_start + static_cast<size_t>(x) * channels;
            frame.pixels[static_cast<size_t>(y) * width + x] =
                rgb(bytes[p + 2], bytes[p + 1], bytes[p]);
        }
    }

    out = std::move(frame);
    error.clear();
    return true;
}

namespace {

bool writeBytes(const std::string& path, const std::vector<uint8_t>& bytes, std::string& error) {
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        error = "can't write " + path;
        return false;
    }
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    if (!file) {
        error = "write failed for " + path;
        return false;
    }
    error.clear();
    return true;
}

// The BMP writer stays hand written: it is the format the fuzz corpus and the
// reader tests were built on, and it needs no compressor.
bool encodeBmpBytes(const ImageFrame& frame, std::vector<uint8_t>& bytes, std::string& error) {
    if (!frame.valid()) {
        error = "nothing to save: the frame is empty";
        return false;
    }

    const size_t stride = ((static_cast<size_t>(frame.width) * 3) + 3) & ~static_cast<size_t>(3);
    const size_t image_size = stride * static_cast<size_t>(frame.height);
    // BMP sizes live in 32-bit fields, so a frame this big can't be written.
    if (image_size + 54ull > 0xFFFFFFFFull) {
        error = "image is too large to save as BMP";
        return false;
    }
    const uint32_t data_offset = 54;

    bytes.clear();
    bytes.reserve(data_offset + image_size);
    bytes.push_back('B');
    bytes.push_back('M');
    writeU32(bytes, static_cast<uint32_t>(data_offset + image_size));
    writeU16(bytes, 0);
    writeU16(bytes, 0);
    writeU32(bytes, data_offset);
    writeU32(bytes, 40);
    writeU32(bytes, static_cast<uint32_t>(frame.width));
    writeU32(bytes, static_cast<uint32_t>(frame.height));
    writeU16(bytes, 1);
    writeU16(bytes, 24);
    writeU32(bytes, 0);
    writeU32(bytes, static_cast<uint32_t>(image_size));
    writeU32(bytes, 2835);
    writeU32(bytes, 2835);
    writeU32(bytes, 0);
    writeU32(bytes, 0);

    for (int y = frame.height - 1; y >= 0; --y) {
        for (int x = 0; x < frame.width; ++x) {
            const uint32_t c = frame.at(x, y);
            bytes.push_back(static_cast<uint8_t>(c & 0xFF));
            bytes.push_back(static_cast<uint8_t>((c >> 8) & 0xFF));
            bytes.push_back(static_cast<uint8_t>((c >> 16) & 0xFF));
        }
        for (size_t pad = static_cast<size_t>(frame.width) * 3; pad < stride; ++pad) {
            bytes.push_back(0);
        }
    }
    return true;
}

void collectBytes(void* context, void* data, int size) {
    if (size <= 0 || data == nullptr) return;
    auto* out = static_cast<std::vector<uint8_t>*>(context);
    const auto* first = static_cast<const uint8_t*>(data);
    out->insert(out->end(), first, first + size);
}

std::string extensionOf(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
    return path.substr(dot + 1);
}

void lowerAscii(std::string& text) {
    for (char& c : text)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

} // namespace

bool saveBmp(const std::string& path, const ImageFrame& frame, std::string& error) {
    std::vector<uint8_t> bytes;
    if (!encodeBmpBytes(frame, bytes, error)) return false;
    return writeBytes(path, bytes, error);
}

bool encodeImage(const ImageFrame& frame, const std::string& extension, int quality,
                 std::vector<uint8_t>& out, std::string& error) {
    std::string ext = extension;
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    lowerAscii(ext);

    out.clear();
    if (ext == "bmp") return encodeBmpBytes(frame, out, error);
    if (!frame.valid()) {
        error = "nothing to save: the frame is empty";
        return false;
    }
    if (ext != "png" && ext != "jpg" && ext != "jpeg") {
        error = "can't save a ." + (ext.empty() ? std::string("?") : ext) +
                " picture: the grab writes .bmp, .png or .jpg";
        return false;
    }
    // Every size the encoders take is an int, and a frame that big wouldn't fit
    // in memory anyway.
    const int w = frame.width;
    const int h = frame.height;
    if (w > 32768 || h > 32768 || static_cast<long long>(w) * h > 64ll * 1024ll * 1024ll) {
        error = "the picture is too large to save";
        return false;
    }

    std::vector<uint8_t> rgb(static_cast<size_t>(w) * static_cast<size_t>(h) * 3);
    for (size_t i = 0; i < frame.pixels.size(); ++i) {
        const uint32_t c = frame.pixels[i];
        rgb[i * 3 + 0] = static_cast<uint8_t>((c >> 16) & 0xFF);
        rgb[i * 3 + 1] = static_cast<uint8_t>((c >> 8) & 0xFF);
        rgb[i * 3 + 2] = static_cast<uint8_t>(c & 0xFF);
    }

    const int written =
        ext == "png" ? stbi_write_png_to_func(collectBytes, &out, w, h, 3, rgb.data(), w * 3)
                     : stbi_write_jpg_to_func(collectBytes, &out, w, h, 3, rgb.data(), quality);
    if (written == 0 || out.empty()) {
        out.clear();
        error = "the " + ext + " encoder refused the picture";
        return false;
    }
    error.clear();
    return true;
}

bool saveImage(const std::string& path, const ImageFrame& frame, std::string& error) {
    // 90 is the JPEG quality a template survives: close enough that a match on
    // a clean desktop still lands, small enough that a folder of crops stays a
    // folder.
    std::vector<uint8_t> bytes;
    if (!encodeImage(frame, extensionOf(path), 90, bytes, error)) return false;
    return writeBytes(path, bytes, error);
}

bool cropFrame(const ImageFrame& src, int x, int y, int width, int height, ImageFrame& out,
               std::string& error) {
    if (!src.valid()) {
        error = "nothing to crop: the frame is empty";
        return false;
    }
    if (width <= 0 || height <= 0) {
        error = "the picture is empty";
        return false;
    }
    if (x < 0 || y < 0 || x + width > src.width || y + height > src.height) {
        error = "the picture runs off the screen capture";
        return false;
    }

    ImageFrame cut;
    cut.width = width;
    cut.height = height;
    // A template's own origin means nothing, but keeping it makes the crop of a
    // crop land where the first one did.
    cut.origin_x = src.origin_x + x;
    cut.origin_y = src.origin_y + y;
    cut.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
    for (int row = 0; row < height; ++row) {
        const size_t from = static_cast<size_t>(y + row) * src.width + x;
        const size_t to = static_cast<size_t>(row) * width;
        std::copy(src.pixels.begin() + from, src.pixels.begin() + from + width,
                  cut.pixels.begin() + to);
    }

    out = std::move(cut);
    error.clear();
    return true;
}

namespace {

struct Anchor {
    int x = 0;
    int y = 0;
};

// How many template pixels a candidate position has to get right before the
// whole template is compared.
constexpr int kMaxAnchors = 3;

struct AnchorSet {
    Anchor items[kMaxAnchors];
    int count = 0;
};

// An empty mask compares every pixel, which is the ordinary case and has to
// cost nothing.
bool skippedPixel(const std::vector<uint8_t>& keep, size_t at) {
    return !keep.empty() && keep[at] == 0;
}

// Shrinking averages the pixels that fall in each cell, because nearest
// neighbour drops whole rows of an icon and the result matches nothing. Growing
// falls back to the nearest pixel, since a cell covers less than one.
ImageFrame resampleFrame(const ImageFrame& src, int percent) {
    const int w =
        (std::max)(1, static_cast<int>((static_cast<long long>(src.width) * percent + 50) / 100));
    const int h =
        (std::max)(1, static_cast<int>((static_cast<long long>(src.height) * percent + 50) / 100));

    ImageFrame out;
    out.width = w;
    out.height = h;
    out.pixels.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0u);

    for (int y = 0; y < h; ++y) {
        const int y0 = static_cast<int>(static_cast<long long>(y) * src.height / h);
        int y1 = static_cast<int>(static_cast<long long>(y + 1) * src.height / h);
        if (y1 <= y0) y1 = y0 + 1;
        for (int x = 0; x < w; ++x) {
            const int x0 = static_cast<int>(static_cast<long long>(x) * src.width / w);
            int x1 = static_cast<int>(static_cast<long long>(x + 1) * src.width / w);
            if (x1 <= x0) x1 = x0 + 1;

            long long r = 0;
            long long g = 0;
            long long b = 0;
            int n = 0;
            for (int sy = y0; sy < y1 && sy < src.height; ++sy) {
                for (int sx = x0; sx < x1 && sx < src.width; ++sx) {
                    const uint32_t c = src.at(sx, sy);
                    r += static_cast<long long>((c >> 16) & 0xFF);
                    g += static_cast<long long>((c >> 8) & 0xFF);
                    b += static_cast<long long>(c & 0xFF);
                    ++n;
                }
            }
            if (n == 0) continue;
            out.pixels[static_cast<size_t>(y) * w + x] =
                rgb(static_cast<int>(r / n), static_cast<int>(g / n), static_cast<int>(b / n));
        }
    }
    return out;
}

// Worst channel difference against the four pixels around one, which is the
// closest this gets to "how much does this pixel stand out". Zero means it
// matches everything beside it and is no use as a test.
int localContrast(const ImageFrame& needle, const std::vector<uint8_t>& keep, int x, int y) {
    const uint32_t c = needle.at(x, y);
    int worst = 0;
    const auto consider = [&](int nx, int ny) {
        if (skippedPixel(keep, static_cast<size_t>(ny) * needle.width + nx)) return;
        worst = (std::max)(worst, channelDistance(c, needle.at(nx, ny)));
    };
    if (x > 0) consider(x - 1, y);
    if (x + 1 < needle.width) consider(x + 1, y);
    if (y > 0) consider(x, y - 1);
    if (y + 1 < needle.height) consider(x, y + 1);
    return worst;
}

// The template pixels tested before the whole comparison. The top left corner
// used to be that test, and on a crop whose corner is the same flat colour as
// the window behind it, almost every position on a 4K desktop passed it and
// then paid for a row or two of pixels before being rejected. A pixel that
// differs from its neighbours is the one least likely to sit there by chance,
// so a candidate that fails it dies after one comparison instead. A coarse grid
// is enough to find them, since this runs once per search rather than per
// position.
AnchorSet pickAnchors(const ImageFrame& needle, const std::vector<uint8_t>& keep) {
    constexpr int kGrid = 8;
    struct Sample {
        int score = -1;
        int x = 0;
        int y = 0;
    };
    Sample samples[kGrid * kGrid];
    int sample_count = 0;

    const int step_x = (std::max)(1, needle.width / kGrid);
    const int step_y = (std::max)(1, needle.height / kGrid);
    for (int y = 0; y < needle.height && sample_count < kGrid * kGrid; y += step_y) {
        for (int x = 0; x < needle.width && sample_count < kGrid * kGrid; x += step_x) {
            // A hole says nothing about what is on screen, so it can't be a test.
            if (skippedPixel(keep, static_cast<size_t>(y) * needle.width + x)) continue;
            samples[sample_count].score = localContrast(needle, keep, x, y);
            samples[sample_count].x = x;
            samples[sample_count].y = y;
            ++sample_count;
        }
    }

    AnchorSet out;
    while (out.count < kMaxAnchors) {
        int best = -1;
        for (int i = 0; i < sample_count; ++i) {
            if (samples[i].score <= 0) continue;
            if (best < 0 || samples[i].score > samples[best].score) best = i;
        }
        if (best < 0) break;

        const Sample pick = samples[best];
        samples[best].score = -1;
        // Two anchors side by side fail for the same reason, so the second one
        // would cost a comparison and reject nothing new.
        bool too_close = false;
        for (int i = 0; i < out.count; ++i) {
            if (std::abs(out.items[i].x - pick.x) < 2 && std::abs(out.items[i].y - pick.y) < 2)
                too_close = true;
        }
        if (too_close) continue;

        out.items[out.count].x = pick.x;
        out.items[out.count].y = pick.y;
        ++out.count;
    }
    return out;
}

} // namespace

namespace {

// The same clamping findImage() does, in one place for the colour searches.
bool areaToFrame(const ImageFrame& frame, const SearchArea& area, int& x0, int& y0, int& x1,
                 int& y1) {
    if (!frame.valid()) return false;
    x0 = 0;
    y0 = 0;
    x1 = frame.width;
    y1 = frame.height;
    if (area.set()) {
        const long long ax0 = static_cast<long long>(area.x) - frame.origin_x;
        const long long ay0 = static_cast<long long>(area.y) - frame.origin_y;
        const long long ax1 = ax0 + area.width;
        const long long ay1 = ay0 + area.height;
        x0 = static_cast<int>((std::max)(static_cast<long long>(x0), ax0));
        y0 = static_cast<int>((std::max)(static_cast<long long>(y0), ay0));
        x1 = static_cast<int>((std::min)(static_cast<long long>(x1), ax1));
        y1 = static_cast<int>((std::min)(static_cast<long long>(y1), ay1));
    }
    return x1 > x0 && y1 > y0;
}

} // namespace

std::optional<ColorHit> findColor(const ImageFrame& frame, uint32_t color, int tolerance,
                                  const SearchArea& area, const std::function<void()>& checkpoint) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!areaToFrame(frame, area, x0, y0, x1, y1)) return std::nullopt;

    for (int y = y0; y < y1; ++y) {
        if (checkpoint) checkpoint();
        for (int x = x0; x < x1; ++x) {
            const uint32_t pixel = frame.at(x, y);
            if (channelDistance(pixel, color) <= tolerance) {
                return ColorHit{frame.desktopX(x), frame.desktopY(y), pixel};
            }
        }
    }
    return std::nullopt;
}

std::optional<ColorHit> findNearestColor(const ImageFrame& frame, uint32_t color, int x, int y,
                                         int tolerance, const SearchArea& area,
                                         const std::function<void()>& checkpoint) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!areaToFrame(frame, area, x0, y0, x1, y1)) return std::nullopt;

    std::optional<ColorHit> best;
    long long best_dist = 0;
    for (int sy = y0; sy < y1; ++sy) {
        if (checkpoint) checkpoint();
        for (int sx = x0; sx < x1; ++sx) {
            const uint32_t pixel = frame.at(sx, sy);
            if (channelDistance(pixel, color) > tolerance) continue;
            const long long dx = static_cast<long long>(frame.desktopX(sx)) - x;
            const long long dy = static_cast<long long>(frame.desktopY(sy)) - y;
            const long long dist = dx * dx + dy * dy;
            // Ties stay with the earlier pixel, so the answer is the same for
            // the same screen instead of depending on how the frame is walked.
            if (!best || dist < best_dist) {
                best = ColorHit{frame.desktopX(sx), frame.desktopY(sy), pixel};
                best_dist = dist;
            }
        }
    }
    return best;
}

std::optional<ImageMatch> findImage(const ImageFrame& haystack, const ImageFrame& needle,
                                    int tolerance, const std::function<void()>& checkpoint,
                                    bool first_match, const SearchArea& area, int index,
                                    const MatchOptions& options, SearchReport* report,
                                    bool count_only) {
    if (!haystack.valid() || !needle.valid()) return std::nullopt;

    // The requested scale is tried first, then the span is walked outwards, so a
    // display at 125% doesn't need the percentage guessed exactly.
    if (!count_only && options.scale_span_percent > 0) {
        const int span = (std::min)(options.scale_span_percent, 100);
        for (int offset = 0; offset <= span; offset += 2) {
            for (int sign = (offset == 0 ? 1 : -1); sign <= 1; sign += 2) {
                const int scale = options.scale_percent + sign * offset;
                if (scale < 25 || scale > 400) continue;
                MatchOptions one = options;
                one.scale_percent = scale;
                one.scale_span_percent = 0;
                auto hit = findImage(haystack, needle, tolerance, checkpoint, first_match, area,
                                     index, one, offset == 0 ? report : nullptr, false);
                if (hit) return hit;
            }
        }
        return std::nullopt;
    }

    // A scaled template is made here, from the picture the caller loaded, so the
    // file is still read once per run whatever scale the script asks for.
    const ImageFrame scaled =
        options.scale_percent != 100 ? resampleFrame(needle, options.scale_percent) : ImageFrame{};
    const ImageFrame& target = options.scale_percent != 100 ? scaled : needle;
    if (!target.valid()) return std::nullopt;
    if (target.width > haystack.width || target.height > haystack.height) return std::nullopt;

    // A pixel that is exactly the ignore colour is a hole in the template: not
    // compared, and not usable as an anchor, because it says nothing about what
    // is on screen at that spot.
    std::vector<uint8_t> keep;
    if (options.ignore_set) {
        keep.assign(target.pixels.size(), 1);
        for (size_t i = 0; i < target.pixels.size(); ++i) {
            if (target.pixels[i] == options.ignore_color) keep[i] = 0;
        }
    }
    size_t compared = target.pixels.size();
    if (!keep.empty()) {
        compared = 0;
        for (uint8_t k : keep)
            compared += k != 0 ? 1 : 0;
        // Every pixel is a hole, so there is nothing here to recognise. Saying
        // no match is better than reporting one anywhere on the desktop.
        if (compared == 0) return std::nullopt;
    }

    const int tol = std::clamp(tolerance, 0, 255);
    const int max_x = haystack.width - target.width;
    const int max_y = haystack.height - target.height;

    // Top-left corners to try, in frame coordinates.
    int first_x = 0;
    int first_y = 0;
    int last_x = max_x;
    int last_y = max_y;
    if (area.set()) {
        // A capture that starts left of the primary monitor puts frame (0,0) at a
        // negative desktop coordinate, so the shift is subtracted, not added.
        const int from_x = area.x - haystack.origin_x;
        const int from_y = area.y - haystack.origin_y;
        // Corners where the whole template still fits inside the region...
        const int region_last_x = from_x + area.width - target.width;
        const int region_last_y = from_y + area.height - target.height;
        // ...intersected with the corners that exist in this capture.
        first_x = (std::max)(0, from_x);
        first_y = (std::max)(0, from_y);
        last_x = (std::min)(max_x, region_last_x);
        last_y = (std::min)(max_y, region_last_y);
        if (last_x < first_x || last_y < first_y) return std::nullopt;
    }

    bool found = false;
    ImageMatch best;
    int seen = 0;

    // The corner stays first because it costs one read, and the anchors catch
    // the positions that slip past it.
    const AnchorSet anchors = pickAnchors(target, keep);
    const uint32_t corner = target.at(0, 0);
    const bool corner_masked = skippedPixel(keep, 0);

    // "How close did it get" bookkeeping, only touched when the caller asked for
    // it so an ordinary scan pays nothing for it.
    bool have_close = false;
    int close_x = 0;
    int close_y = 0;
    int close_prefix = -1;
    int close_probe = 0;
    const auto noteClose = [&](int px, int py, int probe_error, int prefix) {
        if (!report) return;
        const bool deeper = !have_close || prefix > close_prefix ||
                            (prefix == close_prefix && probe_error < close_probe);
        if (!deeper) return;
        have_close = true;
        close_x = px;
        close_y = py;
        close_prefix = prefix;
        close_probe = probe_error;
    };

    // A copy is a rectangle, not a corner. A template whose rows repeat matches
    // again one row lower over the region it already covered, and counting those
    // reported one object once per row. `claimed_until[x]` is the row a copy
    // starting at x already covers, so a candidate under it is the same copy. A
    // search that only wants one match counts nothing, so it skips the array.
    const bool counts_copies = count_only || index > 1;
    std::vector<int> claimed_until(counts_copies ? static_cast<size_t>(max_x) + 1 : 0, first_y);
    const auto claimCopy = [&](int x, int y) {
        const int until = y + target.height;
        const int last = (std::min)(x + target.width - 1, last_x);
        for (int cx = x; cx <= last; ++cx)
            claimed_until[static_cast<size_t>(cx)] = until;
    };

    for (int oy = first_y; oy <= last_y; ++oy) {
        if (checkpoint) checkpoint();
        for (int ox = first_x; ox <= last_x; ++ox) {
            if (counts_copies && oy < claimed_until[static_cast<size_t>(ox)]) continue;
            // Cheap rejects first; most positions die here rather than paying
            // for a row of the template.
            int probe_error = 0;
            if (!corner_masked) {
                probe_error = channelDistance(haystack.at(ox, oy), corner);
                if (probe_error > tol) {
                    noteClose(ox, oy, probe_error, -1);
                    continue;
                }
            }
            bool plausible = true;
            for (int a = 0; a < anchors.count && plausible; ++a) {
                const Anchor& p = anchors.items[a];
                const int e = channelDistance(haystack.at(ox + p.x, oy + p.y), target.at(p.x, p.y));
                probe_error = (std::max)(probe_error, e);
                if (e > tol) plausible = false;
            }
            if (!plausible) {
                noteClose(ox, oy, probe_error, -1);
                continue;
            }

            bool ok = true;
            long long diff_sum = 0;
            int prefix = 0;
            for (int ty = 0; ty < target.height && ok; ++ty) {
                for (int tx = 0; tx < target.width; ++tx) {
                    if (skippedPixel(keep, static_cast<size_t>(ty) * target.width + tx)) continue;
                    const uint32_t a = haystack.at(ox + tx, oy + ty);
                    const uint32_t b = target.at(tx, ty);
                    if (channelDistance(a, b) > tol) {
                        ok = false;
                        break;
                    }
                    ++prefix;
                    for (int shift = 0; shift <= 16; shift += 8) {
                        const int da = static_cast<int>((a >> shift) & 0xFF);
                        const int db = static_cast<int>((b >> shift) & 0xFF);
                        diff_sum += da > db ? da - db : db - da;
                    }
                }
            }
            if (!ok) {
                noteClose(ox, oy, probe_error, prefix);
                continue;
            }

            const double score =
                1.0 - static_cast<double>(diff_sum) / (255.0 * 3.0 * static_cast<double>(compared));

            if (count_only) {
                ++seen;
                // One copy counts once, not once per pixel along it and not once
                // per row of it either.
                claimCopy(ox, oy);
                ox += target.width - 1;
                continue;
            }

            if (index > 1) {
                ++seen;
                if (seen < index) {
                    // Copies are counted by where they start, so the rest of this
                    // one is stepped over instead of the same picture counting
                    // again at every pixel along it or one row under it.
                    claimCopy(ox, oy);
                    ox += target.width - 1;
                    continue;
                }
                ImageMatch hit;
                hit.x = ox;
                hit.y = oy;
                hit.width = target.width;
                hit.height = target.height;
                hit.score = score;
                return hit;
            }

            if (first_match) {
                ImageMatch hit;
                hit.x = ox;
                hit.y = oy;
                hit.width = target.width;
                hit.height = target.height;
                hit.score = score;
                return hit;
            }
            if (!found || score > best.score) {
                best.x = ox;
                best.y = oy;
                best.width = target.width;
                best.height = target.height;
                best.score = score;
                found = true;
                if (score >= 1.0) return best;
            }
        }
    }

    if (found) return best;

    if (report) {
        report->matches = seen;
        if (have_close) {
            report->has_closest = true;
            report->closest_x = close_x;
            report->closest_y = close_y;
            // The shortcut tests picked the spot, but the number a user needs is
            // what the whole template would take there, so one full compare is
            // done on that position.
            int worst = 0;
            for (int ty = 0; ty < target.height; ++ty) {
                for (int tx = 0; tx < target.width; ++tx) {
                    if (skippedPixel(keep, static_cast<size_t>(ty) * target.width + tx)) continue;
                    worst =
                        (std::max)(worst, channelDistance(haystack.at(close_x + tx, close_y + ty),
                                                          target.at(tx, ty)));
                }
            }
            report->needed_tolerance = (std::min)(worst, 255);
        }
    }
    return std::nullopt;
}

} // namespace undek
