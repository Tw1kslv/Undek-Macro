#include "vision/ScreenGrab.h"

#include <algorithm>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace undek {

#ifdef _WIN32
namespace {

// The blit itself, for a rectangle that is already known to be on screen.
bool captureRect(int x, int y, int w, int h, ImageFrame& out, std::string& error) {
    HDC screen = GetDC(nullptr);
    if (!screen) {
        error = "can't get a screen device context";
        return false;
    }
    HDC mem = CreateCompatibleDC(screen);

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h; // top-down, so rows already match ImageFrame
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP bitmap =
        mem ? CreateDIBSection(mem, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (!mem || !bitmap || !bits) {
        if (bitmap) DeleteObject(bitmap);
        if (mem) DeleteDC(mem);
        ReleaseDC(nullptr, screen);
        error = "can't create the capture bitmap";
        return false;
    }

    const HGDIOBJ old = SelectObject(mem, bitmap);
    const BOOL copied = BitBlt(mem, 0, 0, w, h, screen, x, y, SRCCOPY | CAPTUREBLT);

    if (copied) {
        out.width = w;
        out.height = h;
        out.origin_x = x;
        out.origin_y = y;
        out.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
        // A 32-bit BI_RGB section holds B, G, R and an unused byte, so on a
        // little endian machine the word already reads 0x00RRGGBB and only the
        // unused byte is dropped. Swapping red and blue here is what turned
        // every blue and purple window red in a grabbed picture.
        const auto* src = static_cast<const uint32_t*>(bits);
        for (size_t i = 0; i < out.pixels.size(); ++i) {
            out.pixels[i] = src[i] & 0x00FFFFFFu;
        }
    } else {
        error = "the screen copy failed";
    }

    SelectObject(mem, old);
    DeleteObject(bitmap);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    if (copied) error.clear();
    return copied == TRUE;
}

struct VirtualDesktop {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

bool virtualDesktop(VirtualDesktop& out, std::string& error) {
    out.x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    out.y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    out.width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    out.height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (out.width <= 0 || out.height <= 0) {
        error = "the virtual desktop has no size";
        return false;
    }
    return true;
}

} // namespace

bool ScreenGrab::capture(ImageFrame& out, std::string& error) {
    VirtualDesktop desk;
    if (!virtualDesktop(desk, error)) return false;
    return captureRect(desk.x, desk.y, desk.width, desk.height, out, error);
}

bool ScreenGrab::capture(const SearchArea& area, ImageFrame& out, std::string& error) {
    if (!area.set()) return capture(out, error);

    VirtualDesktop desk;
    if (!virtualDesktop(desk, error)) return false;

    // A region can hang off the desktop when it was written on another monitor
    // setup, so only the part that exists is copied and the origin follows it.
    const int left = (std::max)(area.x, desk.x);
    const int top = (std::max)(area.y, desk.y);
    const int right = (std::min)(area.x + area.width, desk.x + desk.width);
    const int bottom = (std::min)(area.y + area.height, desk.y + desk.height);
    if (right <= left || bottom <= top) {
        error = "the search area is off screen";
        return false;
    }
    return captureRect(left, top, right - left, bottom - top, out, error);
}

#else

bool ScreenGrab::capture(ImageFrame& out, std::string& error) {
    (void)out;
    error = "screen capture is only available on Windows";
    return false;
}

bool ScreenGrab::capture(const SearchArea& area, ImageFrame& out, std::string& error) {
    (void)area;
    return capture(out, error);
}

#endif

} // namespace undek
