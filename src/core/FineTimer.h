#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif

namespace undek {

// Sleep rounds up to the system timer tick, which Windows leaves at 15.6 ms
// unless someone asks for finer. Held for a move and for a whole run, so a
// Sleep(10) is not anywhere from 10 to 26 ms.
class FineTimer {
public:
    FineTimer() {
#ifdef _WIN32
        timeBeginPeriod(1);
#endif
    }
    ~FineTimer() {
#ifdef _WIN32
        timeEndPeriod(1);
#endif
    }
    FineTimer(const FineTimer&) = delete;
    FineTimer& operator=(const FineTimer&) = delete;
};

} // namespace undek
