// fw/core/FrameClock.h - the clock RENDER code should read.
//
// Normally identical to SDL_GetTicks(). While frozen (hit-stop, freeze-frame, screenshot pause...) it stops, so every
// wall-clock driven visual (flashes, pulses, blinking) holds its pose instead of animating behind the freeze.
// Gameplay timers keep using SDL_GetTicks().
#pragma once
#include <SDL3/SDL.h>
#include <cstdint>

namespace fw::FrameClock {
    inline bool&     frozenFlag() { static bool f = false; return f; }
    inline uint32_t& frozenAt()   { static uint32_t t = 0;  return t; }

    inline uint32_t now()      { return frozenFlag() ? frozenAt() : (uint32_t)SDL_GetTicks(); }
    inline bool     isFrozen() { return frozenFlag(); }
    inline void     freeze()   { if(!frozenFlag()){ frozenAt() = (uint32_t)SDL_GetTicks(); frozenFlag() = true; } }
    inline void     thaw()     { frozenFlag() = false; }
}
