// fw/math/Cull.h - "is this on screen?" tests for world-space draw calls.
//
//   const fw::cull::View view = fw::cull::world(camera);          // exact screen, in world px
//   if(!fw::cull::hit(view, obj.x, obj.y, obj.w, obj.h)) continue;  // skip the draw call
//   const auto wide = fw::cull::world(camera, 128.0f);            // margin for glows / rotated sprites
//
// world() uses the same rounded camera position renderers subtract, so what is culled never disagrees with what
// would have been drawn. hit() feeds the cull counters shown by a PerfStats-based debug overlay.
#pragma once
#include <cmath>
#include "fw/math/Camera.h"
#include "fw/core/PerfStats.h"

namespace fw::cull {

struct View { float x, y, w, h; };

inline View world(const Camera& cam, float margin = 0.0f) {
    const SDL_FRect c = cam.view();
    return { std::round(c.x) - margin, std::round(c.y) - margin, cam.viewportW() + margin * 2.0f, cam.viewportH() + margin * 2.0f };
}

// the screen rectangle (0,0,w,h) grown by margin: for things already in screen space (parallax layers, UI particles)
inline View screen(const Camera& cam, float margin = 0.0f) {
    return { -margin, -margin, cam.viewportW() + margin * 2.0f, cam.viewportH() + margin * 2.0f };
}

// touching edges count as visible so nothing pops at the border
inline bool hit(const View& v, float x, float y, float w, float h) {
    const bool visible = x <= v.x + v.w && x + w >= v.x && y <= v.y + v.h && y + h >= v.y;
    ++PerfCounters::cullTested;
    if (!visible) ++PerfCounters::cullRejected;
    return visible;
}
inline bool hit(const View& v, const SDL_FRect& r) { return hit(v, r.x, r.y, r.w, r.h); }
// a square centred on (cx,cy) with half-size r: particles, glows, anything radial
inline bool hitCircle(const View& v, float cx, float cy, float r) { return hit(v, cx - r, cy - r, r * 2.0f, r * 2.0f); }

} // namespace fw::cull
