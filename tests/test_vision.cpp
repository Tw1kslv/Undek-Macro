#include "vision/Image.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) {
        std::cerr << "FAIL: " << what << "\n";
        ++g_failures;
    }
}

undek::ImageFrame makeFrame(int w, int h, uint32_t fill) {
    undek::ImageFrame f;
    f.width = w;
    f.height = h;
    f.pixels.assign(static_cast<size_t>(w) * h, fill);
    return f;
}

// Writes a BMP with whatever header fields the caller wants, so malformed files
// can be tested without shipping fixtures.
void writeRawBmp(const std::string& path, int32_t w, int32_t h, uint16_t bpp, uint32_t data_offset,
                 size_t payload_bytes) {
    std::vector<uint8_t> b;
    auto u16 = [&](uint16_t v) {
        b.push_back(static_cast<uint8_t>(v & 0xFF));
        b.push_back(static_cast<uint8_t>(v >> 8));
    };
    auto u32 = [&](uint32_t v) {
        for (int s = 0; s < 32; s += 8)
            b.push_back(static_cast<uint8_t>((v >> s) & 0xFF));
    };
    b.push_back('B');
    b.push_back('M');
    u32(static_cast<uint32_t>(data_offset + payload_bytes));
    u16(0);
    u16(0);
    u32(data_offset);
    u32(40);
    u32(static_cast<uint32_t>(w));
    u32(static_cast<uint32_t>(h));
    u16(1);
    u16(bpp);
    u32(0);
    u32(static_cast<uint32_t>(payload_bytes));
    u32(2835);
    u32(2835);
    u32(0);
    u32(0);
    if (b.size() < data_offset) b.resize(data_offset, 0);
    for (size_t i = 0; i < payload_bytes; ++i)
        b.push_back(0);

    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

// A 32-bit, top-down BMP - the other layout a real screenshot tool hands us.
void writeTopDown32(const std::string& path, int w, int h, const std::vector<uint32_t>& pixels) {
    std::vector<uint8_t> b;
    auto u16 = [&](uint16_t v) {
        b.push_back(static_cast<uint8_t>(v & 0xFF));
        b.push_back(static_cast<uint8_t>(v >> 8));
    };
    auto u32 = [&](uint32_t v) {
        for (int s = 0; s < 32; s += 8)
            b.push_back(static_cast<uint8_t>((v >> s) & 0xFF));
    };
    const uint32_t image_size = static_cast<uint32_t>(w) * h * 4;
    b.push_back('B');
    b.push_back('M');
    u32(54 + image_size);
    u16(0);
    u16(0);
    u32(54);
    u32(40);
    u32(static_cast<uint32_t>(w));
    u32(static_cast<uint32_t>(-h)); // negative height = rows stored top-down
    u16(1);
    u16(32);
    u32(0);
    u32(image_size);
    u32(2835);
    u32(2835);
    u32(0);
    u32(0);
    for (uint32_t c : pixels) {
        b.push_back(static_cast<uint8_t>(c & 0xFF));
        b.push_back(static_cast<uint8_t>((c >> 8) & 0xFF));
        b.push_back(static_cast<uint8_t>((c >> 16) & 0xFF));
        b.push_back(0xFF);
    }
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

} // namespace

int main() {
    const std::string bmp = "test_vision_frame.bmp";

    // Round-trip through the writer and reader, including rows that need padding
    {
        undek::ImageFrame f = makeFrame(13, 7, 0x102030);
        f.pixels[0] = 0xFFFFFF;
        f.pixels[f.pixels.size() - 1] = 0x010203;
        std::string err;
        check(undek::saveBmp(bmp, f, err), "bmp saves: " + err);

        undek::ImageFrame loaded;
        check(undek::loadBmp(bmp, loaded, err), "bmp loads back: " + err);
        check(loaded.width == 13 && loaded.height == 7, "size survives the round-trip");
        check(loaded.at(0, 0) == 0xFFFFFF, "top-left pixel survives (row order is right)");
        check(loaded.at(12, 6) == 0x010203, "bottom-right pixel survives");
        check(loaded.at(5, 3) == 0x102030, "padding does not shift the rows");
        std::remove(bmp.c_str());
    }

    // 32-bit top-down files decode the same way
    {
        const std::vector<uint32_t> px = {0x112233, 0x445566, 0x778899, 0xAABBCC,
                                          0x010101, 0x020202, 0x030303, 0x040404};
        writeTopDown32(bmp, 2, 4, px);
        std::string err;
        undek::ImageFrame loaded;
        check(undek::loadBmp(bmp, loaded, err), "32-bit top-down bmp loads: " + err);
        check(loaded.width == 2 && loaded.height == 4, "32-bit size is right");
        check(loaded.at(0, 0) == 0x112233 && loaded.at(1, 0) == 0x445566,
              "top-down rows are not flipped");
        check(loaded.at(1, 3) == 0x040404, "bottom row of a top-down image is right");
        std::remove(bmp.c_str());
    }

    // A bad file is an error, not an empty frame
    {
        {
            std::ofstream out(bmp, std::ios::binary);
            out << "not a bmp at all";
        }
        std::string err;
        undek::ImageFrame loaded;
        check(!undek::loadBmp(bmp, loaded, err) && !err.empty(), "junk file is rejected");
        std::remove(bmp.c_str());
    }

    // Find a patch in a bigger frame
    {
        undek::ImageFrame screen = makeFrame(64, 48, 0x203040);
        undek::ImageFrame patch = makeFrame(5, 4, 0);
        for (int y = 0; y < patch.height; ++y) {
            for (int x = 0; x < patch.width; ++x) {
                patch.pixels[static_cast<size_t>(y) * patch.width + x] =
                    (x == y) ? 0xFFFFFF : 0x778899;
            }
        }
        for (int y = 0; y < patch.height; ++y) {
            for (int x = 0; x < patch.width; ++x) {
                screen.pixels[static_cast<size_t>(13 + y) * screen.width + (21 + x)] =
                    patch.pixels[static_cast<size_t>(y) * patch.width + x];
            }
        }

        const auto hit = undek::findImage(screen, patch);
        check(hit.has_value(), "exact patch is found");
        check(hit && hit->x == 21 && hit->y == 13, "patch is found at the right offset");
        check(hit && hit->score == 1.0, "exact patch scores 1.0");

        check(!undek::findImage(makeFrame(64, 48, 0x203040), patch).has_value(),
              "patch that isn't there is reported as missing");

        undek::ImageFrame tiny = makeFrame(3, 3, 0);
        check(!undek::findImage(tiny, patch).has_value(),
              "a template bigger than the frame never matches");

        // Nudge one patch pixel just outside and then inside the tolerance
        undek::ImageFrame noisy = screen;
        noisy.pixels[static_cast<size_t>(14) * noisy.width + 22] = 0xFCFDF9; // 6 off in blue
        check(!undek::findImage(noisy, patch, 5).has_value(),
              "a pixel outside the tolerance rejects the position");
        const auto loose = undek::findImage(noisy, patch, 8);
        check(loose && loose->x == 21 && loose->y == 13, "a looser tolerance accepts it");
        check(loose && loose->score < 1.0, "an imperfect match scores below 1.0");
    }

    // A region narrows the search to part of the screen
    {
        undek::ImageFrame screen = makeFrame(64, 48, 0x203040);
        undek::ImageFrame patch = makeFrame(5, 4, 0x112233);
        for (int y = 0; y < patch.height; ++y) {
            for (int x = 0; x < patch.width; ++x) {
                screen.pixels[static_cast<size_t>(13 + y) * screen.width + (21 + x)] =
                    patch.pixels[static_cast<size_t>(y) * patch.width + x];
            }
        }

        const undek::SearchArea around{20, 10, 10, 10};
        const auto hit = undek::findImage(screen, patch, 0, nullptr, true, around);
        check(hit && hit->x == 21 && hit->y == 13, "a region holding the patch finds it");

        const undek::SearchArea elsewhere{0, 0, 10, 10};
        check(!undek::findImage(screen, patch, 0, nullptr, true, elsewhere).has_value(),
              "a region that misses the patch finds nothing");

        const undek::SearchArea hanging{16, 8, 400, 400};
        check(undek::findImage(screen, patch, 0, nullptr, true, hanging).has_value(),
              "a region hanging off the edge searches the part still inside");

        const undek::SearchArea off_screen{200, 200, 10, 10};
        check(!undek::findImage(screen, patch, 0, nullptr, true, off_screen).has_value(),
              "a region entirely off the frame matches nothing");

        // Region coordinates are desktop coordinates, and a capture can start
        // left of or above the primary monitor.
        undek::ImageFrame shifted = screen;
        shifted.origin_x = 1920;
        shifted.origin_y = -100;
        const undek::SearchArea on_desktop{1920 + 20, -100 + 10, 10, 10};
        const auto shifted_hit = undek::findImage(shifted, patch, 0, nullptr, true, on_desktop);
        check(shifted_hit && shifted_hit->x == 21 && shifted_hit->y == 13,
              "a desktop-coordinate region lines up with the capture");

        const undek::SearchArea unset{};
        check(undek::findImage(screen, patch, 0, nullptr, true, unset).has_value(),
              "an unset region searches the whole screen");
    }

    // A corner the colour of the background everywhere is a weak test, so the
    // search leans on the pixels inside the template. It still has to agree
    // with the whole template either way.
    {
        undek::ImageFrame screen = makeFrame(70, 50, 0x203040);
        undek::ImageFrame patch = makeFrame(4, 4, 0x203040);
        patch.pixels[1 * 4 + 2] = 0xFFFF00;
        patch.pixels[2 * 4 + 1] = 0x00FF00;

        // Only the bright pixel is on screen, and the green one the template
        // also asks for is nowhere, so this is not the picture.
        screen.pixels[static_cast<size_t>(20 + 1) * screen.width + (30 + 2)] = 0xFFFF00;
        check(!undek::findImage(screen, patch).has_value(),
              "a template with a flat corner is not found where one pixel lines up");

        for (int y = 0; y < patch.height; ++y) {
            for (int x = 0; x < patch.width; ++x) {
                screen.pixels[static_cast<size_t>(20 + y) * screen.width + (30 + x)] =
                    patch.pixels[static_cast<size_t>(y) * patch.width + x];
            }
        }
        const auto hit = undek::findImage(screen, patch);
        check(hit && hit->x == 30 && hit->y == 20,
              "a template with a flat corner is found where it actually sits");
        check(hit && hit->score == 1.0, "the whole template still scores 1.0");
    }

    // A crop is the piece of a frame inside a rectangle the editor picked
    {
        undek::ImageFrame screen = makeFrame(10, 8, 0x000000);
        screen.origin_x = -100;
        screen.origin_y = -50;
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 10; ++x) {
                screen.pixels[static_cast<size_t>(y) * 10 + x] =
                    0x100000u + static_cast<uint32_t>(y * 10 + x);
            }
        }

        undek::ImageFrame cut;
        std::string err;
        check(undek::cropFrame(screen, 2, 3, 4, 2, cut, err),
              "a rectangle inside the frame crops: " + err);
        check(cut.width == 4 && cut.height == 2, "the crop has the size that was asked for");
        check(cut.at(0, 0) == screen.at(2, 3) && cut.at(3, 1) == screen.at(5, 4),
              "the crop holds the pixels under the rectangle");
        check(cut.origin_x == -98 && cut.origin_y == -47,
              "the crop knows which desktop point it came from");

        check(!undek::cropFrame(screen, 8, 0, 4, 2, cut, err),
              "a rectangle past the edge is refused (" + err + ")");
        check(!undek::cropFrame(screen, 0, 0, 0, 4, cut, err),
              "an empty rectangle is refused (" + err + ")");
    }

    // The template can be resampled before it is compared, which is what a
    // picture cropped at 100% needs on a display that draws the game larger
    {
        undek::ImageFrame screen = makeFrame(60, 40, 0x203040);
        undek::ImageFrame small = makeFrame(4, 3, 0);
        for (int y = 0; y < small.height; ++y) {
            for (int x = 0; x < small.width; ++x) {
                small.pixels[static_cast<size_t>(y) * small.width + x] =
                    ((x + y * 2) % 3 == 0) ? 0xFF0000u : 0x00AAFFu;
            }
        }
        // The screen shows it at twice the size.
        for (int y = 0; y < 6; ++y) {
            for (int x = 0; x < 8; ++x) {
                screen.pixels[static_cast<size_t>(20 + y) * 60 + (30 + x)] = small.at(x / 2, y / 2);
            }
        }

        check(!undek::findImage(screen, small).has_value(),
              "a picture at the wrong size doesn't match as it is");

        undek::MatchOptions twice;
        twice.scale_percent = 200;
        const auto hit = undek::findImage(screen, small, 0, nullptr, true, {}, 1, twice);
        check(hit && hit->x == 30 && hit->y == 20, "scale=200 finds the doubled picture");
        check(hit && hit->width == 8 && hit->height == 6,
              "the match is the size that was found, not the file's size");

        // A span walks outwards from the requested scale, which is the 125% case.
        undek::MatchOptions guessed;
        guessed.scale_percent = 150;
        guessed.scale_span_percent = 100;
        const auto walked = undek::findImage(screen, small, 0, nullptr, true, {}, 1, guessed);
        check(walked && walked->x == 30 && walked->y == 20,
              "scale_span walks out to the scale the picture is actually at");

        undek::MatchOptions exact_first;
        exact_first.scale_percent = 200;
        exact_first.scale_span_percent = 100;
        const auto exact = undek::findImage(screen, small, 0, nullptr, true, {}, 1, exact_first);
        check(exact && exact->x == 30 && exact->y == 20,
              "the requested scale is tried before the span is walked");
    }

    // The ignore colour makes the pixels it covers holes in the template, so an
    // animation behind the crop doesn't have to match
    {
        undek::ImageFrame screen = makeFrame(50, 30, 0x101820);
        undek::ImageFrame patch = makeFrame(4, 4, 0x00CC66);
        patch.pixels[1 * 4 + 1] = 0xFF00FF;
        patch.pixels[2 * 4 + 2] = 0xFF00FF;

        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                if ((x == 1 && y == 1) || (x == 2 && y == 2)) continue;
                screen.pixels[static_cast<size_t>(10 + y) * 50 + (20 + x)] = patch.at(x, y);
            }
        }
        // What is actually behind the two holes is different every frame.
        screen.pixels[static_cast<size_t>(11) * 50 + 21] = 0x123456;
        screen.pixels[static_cast<size_t>(12) * 50 + 22] = 0x654321;

        check(!undek::findImage(screen, patch).has_value(), "the hole pixels stop an exact match");

        undek::MatchOptions holes;
        holes.ignore_set = true;
        holes.ignore_color = 0xFF00FF;
        const auto hit = undek::findImage(screen, patch, 0, nullptr, true, {}, 1, holes);
        check(hit && hit->x == 20 && hit->y == 10, "ignore= makes those pixels a hole");
        check(hit && hit->score == 1.0, "a match through the holes still scores 1.0");
    }

    // Copies are counted by where they start, so the second one can be asked for
    {
        undek::ImageFrame screen = makeFrame(80, 40, 0x203040);
        undek::ImageFrame patch = makeFrame(3, 3, 0xEEEEEE);
        patch.pixels[4] = 0x000000;
        const int spots[3][2] = {{5, 5}, {40, 8}, {20, 25}};
        for (const auto& spot : spots) {
            for (int y = 0; y < 3; ++y) {
                for (int x = 0; x < 3; ++x) {
                    screen.pixels[static_cast<size_t>(spot[1] + y) * 80 + (spot[0] + x)] =
                        patch.at(x, y);
                }
            }
        }

        const auto first = undek::findImage(screen, patch, 0, nullptr, true);
        check(first && first->x == 5 && first->y == 5, "the first copy is the top one");
        const auto second = undek::findImage(screen, patch, 0, nullptr, true, {}, 2);
        check(second && second->x == 40 && second->y == 8,
              "index=2 is the next copy in scan order");
        const auto third = undek::findImage(screen, patch, 0, nullptr, true, {}, 3);
        check(third && third->x == 20 && third->y == 25, "index=3 is the last copy");

        undek::SearchReport report;
        check(!undek::findImage(screen, patch, 0, nullptr, true, {}, 4, {}, &report).has_value(),
              "asking for a fourth copy finds nothing");
        check(report.matches == 3, "the report says how many copies there were (got " +
                                       std::to_string(report.matches) + ")");
    }

    // A copy is a rectangle, so a region whose rows repeat is one copy and two
    // copies that only touch stay two.
    {
        const auto fillRect = [](undek::ImageFrame& frame, int x, int y, int w, int h,
                                 uint32_t color) {
            for (int ry = 0; ry < h; ++ry) {
                for (int rx = 0; rx < w; ++rx) {
                    frame.pixels[static_cast<size_t>(y + ry) * static_cast<size_t>(frame.width) +
                                 static_cast<size_t>(x + rx)] = color;
                }
            }
        };
        const auto countCopies = [](const undek::ImageFrame& screen,
                                    const undek::ImageFrame& patch) {
            undek::SearchReport report;
            undek::findImage(screen, patch, 0, nullptr, false, {}, 1, {}, &report, true);
            return report.matches;
        };

        // One row more than a copy: the region matches at two overlapping
        // origins, and that is one copy.
        undek::ImageFrame repeated = makeFrame(24, 24, 0x203040);
        undek::ImageFrame patch = makeFrame(2, 2, 0xEEEEEE);
        fillRect(repeated, 5, 5, 2, 3, 0xEEEEEE);
        check(countCopies(repeated, patch) == 1, "a region with repeated rows counts once (got " +
                                                     std::to_string(countCopies(repeated, patch)) +
                                                     ")");
        check(!undek::findImage(repeated, patch, 0, nullptr, true, {}, 2).has_value(),
              "the overlapping origin one row lower is not a second copy");

        undek::ImageFrame touching = makeFrame(24, 24, 0x203040);
        fillRect(touching, 4, 4, 4, 4, 0xEEEEEE);
        check(countCopies(touching, patch) == 4, "four copies that touch are four (got " +
                                                     std::to_string(countCopies(touching, patch)) +
                                                     ")");

        undek::ImageFrame solid = makeFrame(20, 20, 0x203040);
        undek::ImageFrame block = makeFrame(3, 3, 0xEEEEEE);
        fillRect(solid, 2, 2, 9, 9, 0xEEEEEE);
        check(countCopies(solid, block) == 9,
              "a solid block tiles once per copy rather than once per row (got " +
                  std::to_string(countCopies(solid, block)) + ")");
    }

    // A miss says where it got closest and the tolerance that spot would need
    {
        undek::ImageFrame screen = makeFrame(60, 40, 0x203040);
        undek::ImageFrame patch = makeFrame(4, 4, 0x8090A0);
        patch.pixels[5] = 0xC00000;
        const auto fade = [](uint32_t c) {
            const auto down = [](int channel) {
                return (std::max)(0, channel - 10);
            };
            return (static_cast<uint32_t>(down(static_cast<int>((c >> 16) & 0xFF))) << 16) |
                   (static_cast<uint32_t>(down(static_cast<int>((c >> 8) & 0xFF))) << 8) |
                   static_cast<uint32_t>(down(static_cast<int>(c & 0xFF)));
        };
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                screen.pixels[static_cast<size_t>(12 + y) * 60 + (22 + x)] = fade(patch.at(x, y));
            }
        }

        undek::SearchReport report;
        check(!undek::findImage(screen, patch, 4, nullptr, true, {}, 1, {}, &report).has_value(),
              "a picture ten off every channel is not a match at tolerance 4");
        check(report.has_closest && report.closest_x == 22 && report.closest_y == 12,
              "the report names the position it got closest at");
        check(report.needed_tolerance == 10, "and the tolerance that position would need (got " +
                                                 std::to_string(report.needed_tolerance) + ")");
    }

    // Broken headers are refused with a reason, not an empty frame
    {
        std::string err;
        undek::ImageFrame loaded;

        writeRawBmp(bmp, 0, 4, 24, 54, 0);
        check(!undek::loadBmp(bmp, loaded, err) && err.find("empty image") != std::string::npos,
              "a zero-width BMP is rejected (" + err + ")");

        writeRawBmp(bmp, 200000, 4, 24, 54, 0);
        check(!undek::loadBmp(bmp, loaded, err) && err.find("too large") != std::string::npos,
              "an absurd width is rejected before allocating (" + err + ")");

        writeRawBmp(bmp, 4, 4, 24, 54, 0);
        check(!undek::loadBmp(bmp, loaded, err) && err.find("truncated") != std::string::npos,
              "a header with no pixel data is rejected (" + err + ")");

        writeRawBmp(bmp, 4, 4, 8, 54, 64);
        check(!undek::loadBmp(bmp, loaded, err) && err.find("24-bit") != std::string::npos,
              "an 8-bit BMP is rejected with the supported depths (" + err + ")");

        writeRawBmp(bmp, 4, 4, 16, 54, 64);
        check(!undek::loadBmp(bmp, loaded, err) && err.find("24-bit") != std::string::npos,
              "a 16-bit BMP is rejected with the supported depths (" + err + ")");

        writeRawBmp(bmp, 4, 0, 24, 54, 0);
        check(!undek::loadBmp(bmp, loaded, err) && err.find("empty image") != std::string::npos,
              "a zero-height BMP is rejected (" + err + ")");

        // Both sides are legal on their own, so this has to be caught on the
        // pixel count rather than the per-side limit.
        writeRawBmp(bmp, 20000, 20000, 24, 54, 0);
        check(!undek::loadBmp(bmp, loaded, err) && err.find("too large") != std::string::npos,
              "a BMP with too many pixels is rejected before allocating (" + err + ")");

        writeRawBmp(bmp, 4, 4, 24, 10, 48);
        check(!undek::loadBmp(bmp, loaded, err),
              "a pixel offset pointing into the header is rejected (" + err + ")");

        // A valid file with header fields edited afterwards
        auto rewrite = [&](const std::vector<uint8_t>& bytes) {
            std::ofstream out(bmp, std::ios::binary);
            out.write(reinterpret_cast<const char*>(bytes.data()),
                      static_cast<std::streamsize>(bytes.size()));
        };
        auto readAll = [&]() {
            std::ifstream in(bmp, std::ios::binary);
            return std::vector<uint8_t>(std::istreambuf_iterator<char>(in),
                                        std::istreambuf_iterator<char>());
        };

        {
            undek::saveBmp(bmp, makeFrame(4, 4, 0x112233), err);
            std::vector<uint8_t> bytes = readAll();

            // The same bytes decode without going near the disk, which is what
            // the fuzzer feeds the reader
            undek::ImageFrame decoded;
            check(undek::decodeBmp(bytes, decoded, err) && decoded.at(0, 0) == 0x112233,
                  "bytes decode in memory (" + err + ")");

            // The DIB header says it is far bigger than the file
            std::vector<uint8_t> claiming = bytes;
            claiming[14] = 0xFF;
            claiming[15] = 0xFF;
            claiming[16] = 0xFF;
            claiming[17] = 0x7F;
            rewrite(claiming);
            check(!undek::loadBmp(bmp, loaded, err) &&
                      err.find("claims more data") != std::string::npos,
                  "a DIB header past the end of the file is rejected (" + err + ")");

            // An extended header means the pixels can't start at 54
            undek::saveBmp(bmp, makeFrame(8, 8, 0x445566), err);
            std::vector<uint8_t> extended = readAll();
            extended[14] = 124;
            extended.resize(extended.size() + 200, 0);
            rewrite(extended);
            check(!undek::loadBmp(bmp, loaded, err) &&
                      err.find("inside its header") != std::string::npos,
                  "a pixel offset that overlaps an extended header is rejected (" + err + ")");

            // Planes has to be 1
            undek::saveBmp(bmp, makeFrame(4, 4, 0x112233), err);
            std::vector<uint8_t> planes = bytes;
            planes[26] = 2;
            rewrite(planes);
            check(!undek::loadBmp(bmp, loaded, err) && err.find("planes") != std::string::npos,
                  "a BMP claiming more than one plane is rejected (" + err + ")");

            // Extra bytes after the pixels are ignored, not read as pixels
            std::vector<uint8_t> padded = bytes;
            padded.resize(padded.size() + 1024, 0x5A);
            rewrite(padded);
            check(undek::loadBmp(bmp, loaded, err) && loaded.at(0, 0) == 0x112233,
                  "trailing data after the last row is ignored (" + err + ")");

            // A pixel offset past the end of the file, but still a plausible
            // number rather than something obviously broken
            std::vector<uint8_t> far = bytes;
            far[10] = 0xFF;
            far[11] = 0xFF;
            far[12] = 0;
            far[13] = 0;
            rewrite(far);
            check(!undek::loadBmp(bmp, loaded, err) && err.find("truncated") != std::string::npos,
                  "a pixel offset past the end of the file is rejected (" + err + ")");

            // Compression is refused rather than guessed at
            std::vector<uint8_t> compressed = bytes;
            compressed[30] = 1;
            rewrite(compressed);
            check(!undek::loadBmp(bmp, loaded, err) && err.find("compressed") != std::string::npos,
                  "a compressed BMP is rejected (" + err + ")");
        }

        // Rows are padded out to four bytes, and an odd width is exactly where
        // that padding could be read as pixels.
        {
            undek::ImageFrame odd;
            odd.width = 5;
            odd.height = 3;
            odd.pixels.resize(15);
            for (size_t i = 0; i < odd.pixels.size(); ++i) {
                odd.pixels[i] = (0x010203u * static_cast<uint32_t>(i + 1)) & 0xFFFFFFu;
            }
            check(undek::saveBmp(bmp, odd, err), "an odd-width frame saves: " + err);
            undek::ImageFrame back;
            check(undek::loadBmp(bmp, back, err) && back.width == 5 && back.height == 3 &&
                      back.pixels == odd.pixels,
                  "an odd-width frame round-trips pixel for pixel: " + err);
            std::remove(bmp.c_str());
        }

        // A file too big to be a template is refused on its size alone
        {
            std::ofstream big(bmp, std::ios::binary);
            big.seekp(300ll * 1024 * 1024);
            big.put('B');
            big.close();
            check(!undek::loadBmp(bmp, loaded, err) && err.find("too large") != std::string::npos,
                  "a huge file is refused before it is read into memory (" + err + ")");
        }

        std::remove(bmp.c_str());
    }

    // A template with no detail has no anchor to reject a candidate with, so the
    // scan falls back to the full compare and still lands where the picture is
    {
        undek::ImageFrame uniform_screen = makeFrame(20, 16, 0x101010);
        undek::ImageFrame uniform = makeFrame(4, 4, 0x808080);
        for (int y = 5; y < 9; ++y) {
            for (int x = 7; x < 11; ++x) {
                uniform_screen.pixels[static_cast<size_t>(y) * 20 + x] = 0x808080;
            }
        }

        const auto one = undek::findImage(uniform_screen, uniform, 0, nullptr, true);
        check(one && one->x == 7 && one->y == 5, "a uniform template is found where it fits");

        undek::ImageFrame elsewhere = makeFrame(20, 16, 0x101010);
        check(!undek::findImage(elsewhere, uniform, 0).has_value(),
              "a uniform template isn't found on a screen that doesn't hold it");

        undek::SearchReport report;
        check(!undek::findImage(elsewhere, uniform, 0, nullptr, false, {}, 1, {}, &report)
                   .has_value(),
              "the nearest spot is only a report");
        check(report.has_closest && report.needed_tolerance > 0,
              "a uniform miss still says what tolerance it would have needed");
    }

    // A checkpoint gets to interrupt a long scan
    {
        undek::ImageFrame screen = makeFrame(60, 40, 0x203040);
        undek::ImageFrame patch = makeFrame(3, 3, 0xFFFFFF);
        int rows_seen = 0;
        bool threw = false;
        try {
            undek::findImage(screen, patch, 0, [&] {
                if (++rows_seen == 2) throw std::runtime_error("stop");
            });
        } catch (const std::exception&) {
            threw = true;
        }
        check(threw && rows_seen == 2, "the checkpoint can abort the scan part-way");
        check(rows_seen > 0, "the checkpoint runs");
    }

    check(undek::channelDistance(0x102030, 0x132333) == 3, "channel distance is the worst channel");
    check(undek::channelDistance(0xFFFFFF, 0x000000) == 255, "channel distance spans 0-255");

    // A PNG has to arrive as the same pixels a BMP would. The encoder here
    // writes zlib "stored" blocks, so the test doesn't need a picture on disk
    // and can't drift from what the decoder expects.
    {
        const auto be32 = [](std::vector<uint8_t>& out, uint32_t v) {
            out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
            out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
            out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
            out.push_back(static_cast<uint8_t>(v & 0xFF));
        };
        const auto crc32 = [](const std::vector<uint8_t>& data) {
            static uint32_t table[256];
            static bool built = false;
            if (!built) {
                for (uint32_t n = 0; n < 256; ++n) {
                    uint32_t c = n;
                    for (int k = 0; k < 8; ++k)
                        c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                    table[n] = c;
                }
                built = true;
            }
            uint32_t c = 0xFFFFFFFFu;
            for (uint8_t byte : data)
                c = table[(c ^ byte) & 0xFF] ^ (c >> 8);
            return c ^ 0xFFFFFFFFu;
        };
        const auto adler32 = [](const std::vector<uint8_t>& data) {
            uint32_t a = 1;
            uint32_t b = 0;
            for (uint8_t byte : data) {
                a = (a + byte) % 65521;
                b = (b + a) % 65521;
            }
            return (b << 16) | a;
        };
        const auto chunk = [&](std::vector<uint8_t>& png, const char* type,
                               const std::vector<uint8_t>& body) {
            be32(png, static_cast<uint32_t>(body.size()));
            const size_t start = png.size();
            for (int i = 0; i < 4; ++i)
                png.push_back(static_cast<uint8_t>(type[i]));
            png.insert(png.end(), body.begin(), body.end());
            be32(png, crc32(std::vector<uint8_t>(png.begin() + start, png.end())));
        };
        const auto makePng = [&](int w, int h, const std::vector<uint32_t>& px) {
            std::vector<uint8_t> raw;
            raw.reserve(static_cast<size_t>(h) * (1 + 3 * w));
            for (int y = 0; y < h; ++y) {
                raw.push_back(0);
                for (int x = 0; x < w; ++x) {
                    const uint32_t p = px[static_cast<size_t>(y) * w + x];
                    raw.push_back(static_cast<uint8_t>((p >> 16) & 0xFF));
                    raw.push_back(static_cast<uint8_t>((p >> 8) & 0xFF));
                    raw.push_back(static_cast<uint8_t>(p & 0xFF));
                }
            }
            std::vector<uint8_t> zlib{0x78, 0x01};
            for (size_t off = 0; off < raw.size();) {
                const size_t n = (std::min)(static_cast<size_t>(65535), raw.size() - off);
                const uint32_t inverse = static_cast<uint32_t>(~n);
                zlib.push_back(off + n == raw.size() ? 1 : 0);
                zlib.push_back(static_cast<uint8_t>(n & 0xFF));
                zlib.push_back(static_cast<uint8_t>((n >> 8) & 0xFF));
                zlib.push_back(static_cast<uint8_t>(inverse & 0xFF));
                zlib.push_back(static_cast<uint8_t>((inverse >> 8) & 0xFF));
                zlib.insert(zlib.end(), raw.begin() + off, raw.begin() + off + n);
                off += n;
            }
            be32(zlib, adler32(raw));

            std::vector<uint8_t> png{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
            std::vector<uint8_t> ihdr;
            be32(ihdr, static_cast<uint32_t>(w));
            be32(ihdr, static_cast<uint32_t>(h));
            ihdr.push_back(8);
            ihdr.push_back(2);
            ihdr.push_back(0);
            ihdr.push_back(0);
            ihdr.push_back(0);
            chunk(png, "IHDR", ihdr);
            chunk(png, "IDAT", zlib);
            chunk(png, "IEND", {});
            return png;
        };

        const std::vector<uint32_t> pixels{0xFF0000, 0x00FF00, 0x0000FF,
                                           0x112233, 0x445566, 0x778899};
        const std::vector<uint8_t> png = makePng(3, 2, pixels);
        undek::ImageFrame decoded;
        std::string png_error;
        check(undek::decodeImage(png, decoded, png_error), "a PNG decodes: " + png_error);
        check(decoded.width == 3 && decoded.height == 2, "a PNG keeps its size");
        check(decoded.valid() && decoded.pixels == pixels,
              "a PNG's pixels arrive in the same order a BMP's do");

        const std::string png_path = "test_decoded.png";
        {
            std::ofstream file(png_path, std::ios::binary);
            file.write(reinterpret_cast<const char*>(png.data()),
                       static_cast<std::streamsize>(png.size()));
        }
        undek::ImageFrame loaded;
        std::string load_error;
        check(undek::loadImage(png_path, loaded, load_error),
              "loadImage reads a PNG from disk: " + load_error);
        std::remove(png_path.c_str());

        undek::ImageFrame junk;
        std::string truncated_error;
        check(!undek::decodeImage(std::vector<uint8_t>(png.begin(), png.begin() + 20), junk,
                                  truncated_error),
              "a cut off PNG is refused");
        // The size limit holds from the header, before the decoder asks for a
        // buffer big enough to hold the picture.
        {
            std::vector<uint8_t> huge{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
            std::vector<uint8_t> ihdr;
            // Under stb's own ceiling, over the app's 64 million pixels.
            be32(ihdr, 20000u);
            be32(ihdr, 15000u);
            ihdr.push_back(8);
            ihdr.push_back(2);
            ihdr.push_back(0);
            ihdr.push_back(0);
            ihdr.push_back(0);
            chunk(huge, "IHDR", ihdr);
            // stb returns from a header scan at the first IDAT, so one has to be
            // there for the size it declared to be the thing that is refused.
            chunk(huge, "IDAT", {0x78, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01});
            std::string huge_error;
            check(!undek::decodeImage(huge, junk, huge_error),
                  "a PNG whose header declares too many pixels is refused");
            check(huge_error.find("out of range") != std::string::npos,
                  "the refusal names the size limit: " + huge_error);
        }

        std::string nonsense_error;
        check(!undek::decodeImage(std::vector<uint8_t>{1, 2, 3, 4, 5, 6}, junk, nonsense_error),
              "bytes that aren't a picture are refused");
        check(nonsense_error.find("BMP, PNG or JPG") != std::string::npos,
              "the refusal names the formats it takes");

        // The grab saves what it cut in whichever of the three formats the user
        // picked, so each one has to come back through the same reader a
        // template load goes through.
        undek::ImageFrame cut = makeFrame(6, 4, 0x000000);
        for (int y = 0; y < cut.height; ++y) {
            for (int x = 0; x < cut.width; ++x) {
                cut.pixels[static_cast<size_t>(y) * cut.width + x] =
                    (static_cast<uint32_t>(x * 40) << 16) | (static_cast<uint32_t>(y * 60) << 8) |
                    0x40u;
            }
        }

        std::string save_error;
        check(undek::saveImage("test_grab.bmp", cut, save_error),
              "a BMP saves by extension: " + save_error);
        undek::ImageFrame bmp_back;
        check(undek::loadImage("test_grab.bmp", bmp_back, load_error) &&
                  bmp_back.pixels == cut.pixels,
              "the BMP a grab writes reads back pixel for pixel: " + load_error);

        check(undek::saveImage("test_grab.png", cut, save_error),
              "a PNG saves by extension: " + save_error);
        undek::ImageFrame png_back;
        check(undek::loadImage("test_grab.png", png_back, load_error) &&
                  png_back.width == cut.width && png_back.height == cut.height &&
                  png_back.pixels == cut.pixels,
              "a PNG comes back pixel for pixel, which is why it is lossless: " + load_error);

        check(undek::saveImage("test_grab.JPG", cut, save_error),
              "the extension is matched without its case: " + save_error);
        undek::ImageFrame jpg_back;
        check(undek::loadImage("test_grab.JPG", jpg_back, load_error) &&
                  jpg_back.width == cut.width && jpg_back.height == cut.height,
              "a JPEG keeps the size of the crop: " + load_error);
        int worst = 0;
        for (size_t i = 0; i < cut.pixels.size() && i < jpg_back.pixels.size(); ++i) {
            worst = (std::max)(worst, undek::channelDistance(cut.pixels[i], jpg_back.pixels[i]));
        }
        check(worst <= 40,
              "a JPEG at quality 90 is near enough that a template still matches: worst "
              "channel " +
                  std::to_string(worst));

        std::string refusal;
        check(!undek::saveImage("test_grab.gif", cut, refusal),
              "an extension nothing reads back is refused");
        check(refusal.find(".bmp") != std::string::npos,
              "the refusal names the formats a grab can write: " + refusal);

        std::remove("test_grab.bmp");
        std::remove("test_grab.png");
        std::remove("test_grab.JPG");
    }

    // Colour searches run over a whole frame, which is what makes them useful
    // when the pixel that matters isn't at a known coordinate.
    {
        undek::ImageFrame screen = makeFrame(20, 10, 0x101010);
        screen.pixels[static_cast<size_t>(2) * 20 + 15] = 0xFF0000;
        screen.pixels[static_cast<size_t>(7) * 20 + 3] = 0xFF0000;

        const auto first = undek::findColor(screen, 0xFF0000, 0);
        check(first && first->x == 15 && first->y == 2,
              "FindColor takes the first match in reading order");

        const auto nearest = undek::findNearestColor(screen, 0xFF0000, 2, 8);
        check(nearest && nearest->x == 3 && nearest->y == 7,
              "the spiral takes the match nearest its centre");

        check(!undek::findColor(screen, 0x00FF00).has_value(),
              "a colour that isn't there isn't found");
        check(undek::findColor(screen, 0xFE0101, 4).has_value(), "tolerance covers a near match");
        check(!undek::findColor(screen, 0xFE0101, 0).has_value(),
              "without tolerance the pixel has to be exact");

        undek::SearchArea corner;
        corner.width = 10;
        corner.height = 10;
        const auto inside = undek::findColor(screen, 0xFF0000, 0, corner);
        check(inside && inside->x == 3 && inside->y == 7, "a region limits the colour search");
        undek::SearchArea elsewhere;
        elsewhere.x = 10;
        elsewhere.width = 10;
        elsewhere.height = 2;
        check(!undek::findColor(screen, 0xFF0000, 0, elsewhere).has_value(),
              "a region that misses finds nothing");

        // A capture that starts left of the primary monitor still has to report
        // a coordinate a click can use.
        undek::ImageFrame shifted = makeFrame(5, 5, 0x000000);
        shifted.origin_x = -1920;
        shifted.origin_y = -100;
        shifted.pixels[static_cast<size_t>(2) * 5 + 1] = 0x00FF00;
        const auto shifted_hit = undek::findColor(shifted, 0x00FF00);
        check(shifted_hit && shifted_hit->x == -1919 && shifted_hit->y == -98,
              "a colour hit is in desktop coordinates");

        int rows = 0;
        undek::findColor(screen, 0x123456, 0, {}, [&] { ++rows; });
        check(rows == 10, "the colour scan checks in once per row, so it can be stopped");
    }

    if (g_failures) {
        std::cerr << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "PASS\n";
    return 0;
}
