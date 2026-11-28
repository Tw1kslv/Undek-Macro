#pragma once

#include "vision/Image.h"

#include <string>

namespace undek::editor {

// The grab freezes the desktop. The screen is copied once when the grab starts
// and that copy is put back on screen over every monitor, dimmed, with the box
// being dragged left at full brightness. The picture is cut from the same copy,
// so a grab cannot disagree with what was on screen while the box was chosen and
// nothing drawn by the grab can end up inside the shot.
class GrabOverlay {
public:
    GrabOverlay() = default;
    ~GrabOverlay();
    GrabOverlay(const GrabOverlay&) = delete;
    GrabOverlay& operator=(const GrabOverlay&) = delete;

    // Puts the capture on screen as the frozen desktop. False when the window or
    // the bitmap could not be made, so the caller knows nothing is frozen.
    bool freeze(const ImageFrame& screen);
    // The box between (ax, ay) and (x, y), in desktop coordinates, labelled with
    // the name the picture will be saved as.
    void show(int ax, int ay, int x, int y, const std::string& label);
    // Keeps the frozen desktop up and drops the box, for a grab that stays armed
    // because the last press never became one.
    void clearSelection();
    void hide();

private:
    void ensureWindow();

    void* hwnd_ = nullptr;
    // The frozen screen and the box being drawn over it, or null when nothing is
    // frozen. Defined in the .cpp so this header stays free of windows.h.
    void* state_ = nullptr;
};

} // namespace undek::editor
