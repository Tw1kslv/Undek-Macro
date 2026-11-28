#include "editor/GrabOverlay.h"

#include <algorithm>
#include <cstring>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace undek::editor {

#ifndef _WIN32

// The grab itself only exists in the Windows editor, so there is nothing to
// freeze anywhere else and every call is a no-op.
GrabOverlay::~GrabOverlay() = default;
bool GrabOverlay::freeze(const ImageFrame&) {
    return false;
}
void GrabOverlay::show(int, int, int, int, const std::string&) {}
void GrabOverlay::clearSelection() {}
void GrabOverlay::hide() {}
void GrabOverlay::ensureWindow() {}

#else

namespace {

constexpr wchar_t kOverlayClass[] = L"UndekGrabOverlay";
// Windows 10 2004 and later keep a window with this affinity out of every screen
// capture while it stays on the display. Older SDKs have no name for it.
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
// How much black the dim lays over the frozen desktop. 255 would hide it.
constexpr BYTE kDimAlpha = 110;

// Everything the frozen desktop needs, kept out of the header so it stays free
// of windows.h.
struct FrozenScreen {
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    // Every repaint is composed here and copied over in one blit.
    HDC compose_dc = nullptr;
    HBITMAP compose_bitmap = nullptr;
    int origin_x = 0;
    int origin_y = 0;
    int width = 0;
    int height = 0;
    bool selecting = false;
    int ax = 0;
    int ay = 0;
    int bx = 0;
    int by = 0;
    std::string label;
};

std::wstring widen(const std::string& text) {
    if (text.empty()) return {};
    const int len = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (len <= 1) return {};
    std::wstring wide(static_cast<size_t>(len), L'\0');
    const int wrote = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide.data(), len);
    if (wrote <= 1) return {};
    wide.resize(static_cast<size_t>(wrote - 1));
    return wide;
}

// A one pixel black bitmap stretched over the window with a constant alpha, which
// is how GDI fades the whole desktop in one call.
void dimRect(HDC target, int width, int height) {
    HDC dim = CreateCompatibleDC(target);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = 1;
    info.bmiHeader.biHeight = -1;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP black =
        dim ? CreateDIBSection(target, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (dim != nullptr && black != nullptr && bits != nullptr) {
        *static_cast<uint32_t*>(bits) = 0;
        GdiFlush();
        const HGDIOBJ old = SelectObject(dim, black);
        const BLENDFUNCTION blend{AC_SRC_OVER, 0, kDimAlpha, 0};
        AlphaBlend(target, 0, 0, width, height, dim, 0, 0, 1, 1, blend);
        SelectObject(dim, old);
    }
    if (black != nullptr) DeleteObject(black);
    if (dim != nullptr) DeleteDC(dim);
}

void paintCanvas(const FrozenScreen& screen, HDC target) {
    if (screen.dc == nullptr) {
        RECT all{0, 0, screen.width, screen.height};
        FillRect(target, &all, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        return;
    }

    BitBlt(target, 0, 0, screen.width, screen.height, screen.dc, 0, 0, SRCCOPY);
    dimRect(target, screen.width, screen.height);
    if (!screen.selecting) return;

    const int left = (std::min)(screen.ax, screen.bx) - screen.origin_x;
    const int top = (std::min)(screen.ay, screen.by) - screen.origin_y;
    const int right = (std::max)(screen.ax, screen.bx) - screen.origin_x;
    const int bottom = (std::max)(screen.ay, screen.by) - screen.origin_y;
    const int width = right - left;
    const int height = bottom - top;
    if (width <= 0 || height <= 0) return;

    // The box is put back at full brightness, so the part of the frozen desktop
    // that will become the picture is the part that looks untouched.
    BitBlt(target, left, top, width, height, screen.dc, left, top, SRCCOPY);

    // A white line inside a dark one reads on both a bright window and a dark
    // one without hiding what is under it.
    RECT box{left, top, right, bottom};
    FrameRect(target, &box, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    RECT inner{box.left + 1, box.top + 1, box.right - 1, box.bottom - 1};
    if (inner.right > inner.left && inner.bottom > inner.top) {
        FrameRect(target, &inner, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    }

    const std::wstring text =
        widen(screen.label + "   " + std::to_string(width) + " x " + std::to_string(height));
    if (text.empty()) return;

    const HGDIOBJ old_font = SelectObject(target, GetStockObject(DEFAULT_GUI_FONT));
    SIZE extent{};
    GetTextExtentPoint32W(target, text.c_str(), static_cast<int>(text.size()), &extent);

    const int pad = 4;
    const int label_height = extent.cy + pad;
    int label_width = extent.cx + pad * 2;
    const int limit = width - 6;
    if (label_width > limit) label_width = (std::max)(limit, 0);
    if (label_width > 0 && label_height > 0) {
        RECT label_box{left + 3, top + 3, left + 3 + label_width, top + 3 + label_height};
        HBRUSH background = CreateSolidBrush(RGB(24, 24, 28));
        FillRect(target, &label_box, background);
        DeleteObject(background);
        SetBkMode(target, TRANSPARENT);
        SetTextColor(target, RGB(235, 235, 240));
        TextOutW(target, label_box.left + pad, label_box.top + pad / 2, text.c_str(),
                 static_cast<int>(text.size()));
    }
    SelectObject(target, old_font);
}

void paintFrozen(const FrozenScreen& screen, HDC target) {
    if (screen.width <= 0 || screen.height <= 0) return;
    // The frame is composed into its own bitmap and copied over in one blit, so a
    // rectangle drawn for an earlier pointer position can never survive into the
    // next paint.
    HDC canvas = screen.compose_dc != nullptr ? screen.compose_dc : target;
    paintCanvas(screen, canvas);
    if (canvas != target) {
        BitBlt(target, 0, 0, screen.width, screen.height, canvas, 0, 0, SRCCOPY);
    }
}

LRESULT CALLBACK overlayProc(HWND hwnd, UINT msg, WPARAM, LPARAM lparam) {
    auto* screen = reinterpret_cast<FrozenScreen*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        const HDC target = BeginPaint(hwnd, &ps);
        if (screen != nullptr) paintFrozen(*screen, target);
        EndPaint(hwnd, &ps);
        return 0;
    }
    // Nothing is ever left unpainted, and a flash of the class brush before the
    // first paint would be worse than the wait.
    if (msg == WM_ERASEBKGND) return 1;
    return DefWindowProcW(hwnd, msg, 0, lparam);
}

void releaseScreen(FrozenScreen* screen) {
    if (screen == nullptr) return;
    // Each DC goes before its bitmap so nothing is selected while it is deleted.
    if (screen->compose_dc != nullptr) DeleteDC(screen->compose_dc);
    if (screen->compose_bitmap != nullptr) DeleteObject(screen->compose_bitmap);
    if (screen->dc != nullptr) DeleteDC(screen->dc);
    if (screen->bitmap != nullptr) DeleteObject(screen->bitmap);
    delete screen;
}

} // namespace

GrabOverlay::~GrabOverlay() {
    hide();
    if (hwnd_ != nullptr) {
        DestroyWindow(static_cast<HWND>(hwnd_));
        hwnd_ = nullptr;
    }
}

void GrabOverlay::ensureWindow() {
    if (hwnd_ != nullptr) return;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = overlayProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kOverlayClass;
    // Registering twice is what a second app start in the same session does.
    if (RegisterClassExW(&wc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;

    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kOverlayClass,
                                L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr);
    if (hwnd == nullptr) return;
    // A background macro can still be searching the screen while the grab is
    // open, and the frozen desktop belongs to nobody but the person dragging.
    SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE);
    hwnd_ = hwnd;
}

bool GrabOverlay::freeze(const ImageFrame& screen) {
    hide();
    if (!screen.valid()) return false;
    ensureWindow();
    if (hwnd_ == nullptr) return false;

    HDC desk = GetDC(nullptr);
    if (desk == nullptr) return false;
    HDC dc = CreateCompatibleDC(desk);
    ReleaseDC(nullptr, desk);

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = screen.width;
    info.bmiHeader.biHeight = -screen.height; // top down, the same as ImageFrame
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP bitmap = dc ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    HDC compose = dc ? CreateCompatibleDC(dc) : nullptr;
    void* compose_bits = nullptr;
    HBITMAP compose_bitmap =
        compose ? CreateDIBSection(compose, &info, DIB_RGB_COLORS, &compose_bits, nullptr, 0)
                : nullptr;
    if (dc == nullptr || bitmap == nullptr || bits == nullptr || compose == nullptr ||
        compose_bitmap == nullptr || compose_bits == nullptr) {
        if (compose_bitmap != nullptr) DeleteObject(compose_bitmap);
        if (compose != nullptr) DeleteDC(compose);
        if (bitmap != nullptr) DeleteObject(bitmap);
        if (dc != nullptr) DeleteDC(dc);
        return false;
    }

    // A bitmap only becomes what its DC copies from once it is selected into it.
    // Without these two calls the blits below read the one pixel bitmap a fresh
    // DC is born with, so only the frame and its label reached the window and
    // each pointer position left its rectangle behind on the last one.
    SelectObject(dc, bitmap);
    SelectObject(compose, compose_bitmap);

    // A 0xRRGGBB pixel sits in a 32-bit DIB as bytes B, G, R and an unused one,
    // so the word is already right and only that byte needs a value.
    auto* dst = static_cast<uint32_t*>(bits);
    for (size_t i = 0; i < screen.pixels.size(); ++i)
        dst[i] = screen.pixels[i] | 0xFF000000u;
    GdiFlush();

    auto* state = new FrozenScreen();
    state->dc = dc;
    state->bitmap = bitmap;
    state->compose_dc = compose;
    state->compose_bitmap = compose_bitmap;
    state->origin_x = screen.origin_x;
    state->origin_y = screen.origin_y;
    state->width = screen.width;
    state->height = screen.height;
    state_ = state;

    SetWindowLongPtrW(static_cast<HWND>(hwnd_), GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    SetWindowPos(static_cast<HWND>(hwnd_), HWND_TOPMOST, screen.origin_x, screen.origin_y,
                 screen.width, screen.height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(static_cast<HWND>(hwnd_), nullptr, FALSE);
    UpdateWindow(static_cast<HWND>(hwnd_));
    return true;
}

void GrabOverlay::show(int ax, int ay, int x, int y, const std::string& label) {
    auto* state = static_cast<FrozenScreen*>(state_);
    if (state == nullptr || hwnd_ == nullptr) return;
    state->selecting = true;
    state->ax = ax;
    state->ay = ay;
    state->bx = x;
    state->by = y;
    state->label = label;
    InvalidateRect(static_cast<HWND>(hwnd_), nullptr, FALSE);
    UpdateWindow(static_cast<HWND>(hwnd_));
}

void GrabOverlay::clearSelection() {
    auto* state = static_cast<FrozenScreen*>(state_);
    if (state == nullptr || !state->selecting) return;
    state->selecting = false;
    InvalidateRect(static_cast<HWND>(hwnd_), nullptr, FALSE);
    UpdateWindow(static_cast<HWND>(hwnd_));
}

void GrabOverlay::hide() {
    if (hwnd_ != nullptr) {
        // The user data goes before the window is hidden so a paint that was
        // already queued can't read the bitmap that is about to be freed.
        SetWindowLongPtrW(static_cast<HWND>(hwnd_), GWLP_USERDATA, 0);
        ShowWindow(static_cast<HWND>(hwnd_), SW_HIDE);
    }
    if (state_ != nullptr) {
        releaseScreen(static_cast<FrozenScreen*>(state_));
        state_ = nullptr;
    }
}

#endif

} // namespace undek::editor
