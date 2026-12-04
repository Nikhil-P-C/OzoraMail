// fw/math/Camera.h - 2D camera: smooth follow, world clamp, arena lock, screen shake.
//
//   fw::Camera cam;                       // one per world / scene (it is NOT a singleton)
//   cam.setViewport(1280, 720);           // the logical screen size
//   cam.follow(player.x, player.y, player.w, player.h);   // every frame
//   cam.clamp(worldRect);                 // keep the view inside the world
//   cam.updateShake(realDt);              // every frame, real (not slow-motion) dt
//   SDL_FRect v = cam.view();             // what to draw with: x/y are the world position of the screen's top-left
//   dst.x = std::round(obj.x - v.x);      // world -> screen
//
// follow()/clamp() work on the UNSHAKEN position; view() adds the shake offset. A HUD that ignores the camera
// therefore stays steady while the world shakes.
#pragma once
#include <SDL3/SDL_rect.h>

namespace fw {

class Camera {
public:
    void setViewport(float w, float h) { m_cam.w = w; m_cam.h = h; }
    float viewportW() const;
    float viewportH() const;

    // Ease toward centring the target rect on screen. `ease` 0..1 per call (0.2 = snappy, 0.05 = lazy).
    void follow(float targetX, float targetY, float targetW, float targetH, float ease = 0.2f);
    // Keep the view inside `world` (the whole level rect). If the world is smaller than the view, the view sticks to its top-left.
    void clamp(const SDL_FRect& world);

    SDL_FRect view() const { SDL_FRect c = m_cam; c.x += m_shakeX; c.y += m_shakeY; c.w = viewportW(); c.h = viewportH(); return c; }
    float x() const { return m_cam.x; }
    float y() const { return m_cam.y; }
    void  snapTo(float x, float y) { m_cam.x = x; m_cam.y = y; }

    // ---- arena lock (boss rooms, cutscenes): stop following, glide to a fixed top-left and hold ----
    void lockTo(float x, float y) { m_locked = true; m_lockX = x; m_lockY = y; }
    void unlock() { m_locked = false; }
    bool isLocked() const { return m_locked; }
    void updateLock(float dt);       // call instead of follow()/clamp() while locked

    // ---- screen shake ----
    void addTrauma(float t)  { m_trauma = (m_trauma + t > 1.0f) ? 1.0f : m_trauma + t; }   // 0..1, stacks, decays alone
    void rumble(float level) { if (m_trauma < level) m_trauma = level; }                   // hold at least `level`
    void kick(float px)      { m_kickX = px; }                                              // one-shot horizontal push
    void updateShake(float dt);
    void resetShake() { m_trauma = m_kickX = m_shakeX = m_shakeY = 0.0f; }
    void setShakeScale(float s) { m_shakeScale = s < 0.0f ? 0.0f : s; }                    // 0 = off, 1 = full
    void setShakeMax(float px_x, float px_y) { m_maxShakeX = px_x; m_maxShakeY = px_y; }   // max offset at trauma 1

private:
    SDL_FRect m_cam{0, 0, 0, 0};
    float m_trauma = 0, m_kickX = 0, m_shakeX = 0, m_shakeY = 0, m_shakeScale = 1;
    float m_maxShakeX = 22.0f, m_maxShakeY = 14.0f;
    bool  m_locked = false;
    float m_lockX = 0, m_lockY = 0;
};

} // namespace fw
