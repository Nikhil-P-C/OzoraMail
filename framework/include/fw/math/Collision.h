// fw/math/Collision.h - axis-aligned rectangle overlap and push-out helpers. Header-only, no state.
//
// All rects are SDL_FRect {x, y, w, h}, y grows DOWN (screen space).
//
//   fw::collide::overlaps(a, b)          true when the rects intersect
//   fw::collide::overlapsX(a, b)         true when only their X ranges intersect (ignores Y)
//   fw::collide::resolve(mover, solid)   if they overlap, pushes `mover` out along the axis of least penetration
//                                        and returns which side of `mover` was hit
//   fw::collide::sideOf(a, b)            same side test as resolve() but moves nothing
//   fw::collide::pushOut(mover, solid)   resolve() that only reports "were they overlapping"
//
// Side naming: the returned side is where the OBSTACLE is relative to the mover - except that resolve() reports
// TOP when the mover was pushed UP (it landed on top of the solid), BOTTOM when pushed down (it hit its underside),
// LEFT when pushed left and RIGHT when pushed right.
#pragma once
#include <SDL3/SDL.h>
#include <cmath>

namespace fw::collide {

enum class Side { TOP, BOTTOM, LEFT, RIGHT, NONE };

inline bool overlaps(const SDL_FRect& a, const SDL_FRect& b) {
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}

inline bool overlapsX(const SDL_FRect& a, const SDL_FRect& b) {
    return a.x < b.x + b.w && a.x + a.w > b.x;
}

inline bool contains(const SDL_FRect& r, float px, float py) {
    return px >= r.x && px <= r.x + r.w && py >= r.y && py <= r.y + r.h;
}

// Which side would be corrected, without moving anything.
inline Side sideOf(const SDL_FRect& a, const SDL_FRect& b) {
    if (!overlaps(a, b)) return Side::NONE;
    const float dx = (a.x + a.w * 0.5f) - (b.x + b.w * 0.5f);
    const float dy = (a.y + a.h * 0.5f) - (b.y + b.h * 0.5f);
    const float ox = (a.w * 0.5f + b.w * 0.5f) - std::fabs(dx);
    const float oy = (a.h * 0.5f + b.h * 0.5f) - std::fabs(dy);
    if (ox <= 0.0f || oy <= 0.0f) return Side::NONE;
    if (ox < oy) return dx > 0.0f ? Side::RIGHT : Side::LEFT;
    return dy > 0.0f ? Side::BOTTOM : Side::TOP;
}

// Push `mover` out of `solid` along the shallower axis. Returns the side (NONE when they did not overlap).
inline Side resolve(SDL_FRect& mover, const SDL_FRect& solid) {
    if (!overlaps(mover, solid)) return Side::NONE;
    const float dx = (mover.x + mover.w * 0.5f) - (solid.x + solid.w * 0.5f);
    const float dy = (mover.y + mover.h * 0.5f) - (solid.y + solid.h * 0.5f);
    const float ox = (mover.w * 0.5f + solid.w * 0.5f) - std::fabs(dx);
    const float oy = (mover.h * 0.5f + solid.h * 0.5f) - std::fabs(dy);
    if (ox <= 0.0f || oy <= 0.0f) return Side::NONE;
    if (ox < oy) {
        if (dx > 0.0f) { mover.x += ox; return Side::RIGHT; }
        mover.x -= ox; return Side::LEFT;
    }
    if (dy > 0.0f) { mover.y += oy; return Side::BOTTOM; }
    mover.y -= oy; return Side::TOP;
}

inline bool pushOut(SDL_FRect& mover, const SDL_FRect& solid) {
    const SDL_FRect before = mover;
    const bool hit = overlaps(before, solid);
    resolve(mover, solid);
    return hit;
}

// Which edge of `box` the rect `r` is closest to penetrating through. Used for hazards (spikes: only hurt from above).
// Unlike sideOf() the answer is the edge of the BOX: TOP = r is sinking into the box's top edge.
inline Side hazardSide(const SDL_FRect& r, const SDL_FRect& box) {
    if (!overlaps(r, box)) return Side::NONE;
    const float overlapT = (r.y + r.h) - box.y;
    const float overlapB = (box.y + box.h) - r.y;
    const float overlapR = (box.x + box.w) - r.x;
    const float overlapL = (r.x + r.w) - box.x;
    const float m = SDL_min(SDL_min(overlapL, overlapR), SDL_min(overlapT, overlapB));
    if (m == overlapT) return Side::TOP;
    if (m == overlapB) return Side::BOTTOM;
    if (m == overlapL) return Side::LEFT;
    return Side::RIGHT;
}

// Move (vx,vy) a fraction `factor` of the way to (tx,ty). factor 0.05..0.2 gives a soft follow.
inline void approach(float& vx, float& vy, float tx, float ty, float factor) {
    vx += (tx - vx) * factor;
    vy += (ty - vy) * factor;
}

} // namespace fw::collide
