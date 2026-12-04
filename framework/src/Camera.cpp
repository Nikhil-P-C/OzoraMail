// fw/math/Camera.cpp
#include "fw/math/Camera.h"
#include "fw/math/Collision.h"
#include "fw/core/Settings.h"
#include <cmath>
#include <cstdlib>

namespace fw {

// A camera whose viewport was never set falls back to the App's logical size.
float Camera::viewportW() const { return m_cam.w > 0 ? m_cam.w : (float)Settings::get().logicalW; }
float Camera::viewportH() const { return m_cam.h > 0 ? m_cam.h : (float)Settings::get().logicalH; }

void Camera::follow(float tx, float ty, float tw, float th, float ease) {
    const float cx = tx + tw * 0.5f - viewportW() * 0.5f;
    const float cy = ty + th * 0.5f - viewportH() * 0.5f;
    collide::approach(m_cam.x, m_cam.y, cx, cy, ease);
}

void Camera::clamp(const SDL_FRect& world) {
    const float vw = viewportW(), vh = viewportH();
    if (m_cam.x > world.x + world.w - vw) m_cam.x = world.x + world.w - vw;
    if (m_cam.x < world.x) m_cam.x = world.x;
    if (m_cam.y > world.y + world.h - vh) m_cam.y = world.y + world.h - vh;
    if (m_cam.y < world.y) m_cam.y = world.y;
}

// exponential ease (~0.5 s), then sits exactly on the target: no drift
void Camera::updateLock(float dt) {
    if (!m_locked) return;
    const float k = 1.0f - std::exp(-7.0f * dt);
    m_cam.x += (m_lockX - m_cam.x) * k;
    m_cam.y += (m_lockY - m_cam.y) * k;
    if (std::fabs(m_lockX - m_cam.x) < 0.5f) m_cam.x = m_lockX;
    if (std::fabs(m_lockY - m_cam.y) < 0.5f) m_cam.y = m_lockY;
}

void Camera::updateShake(float dt) {
    m_trauma -= 1.8f * dt;                                // ~0.55 s from full trauma to calm
    if (m_trauma < 0.0f) m_trauma = 0.0f;
    m_kickX *= std::exp(-18.0f * dt);                     // a kick dies out in ~0.15 s
    if (std::fabs(m_kickX) < 0.5f) m_kickX = 0.0f;

    const float s  = m_trauma * m_trauma;                 // offset grows with trauma squared
    const float rx = (std::rand() / (float)RAND_MAX) * 2.0f - 1.0f;
    const float ry = (std::rand() / (float)RAND_MAX) * 2.0f - 1.0f;
    // whole pixels so tiles do not shimmer when the renderer rounds the camera position
    m_shakeX = std::round((rx * s * m_maxShakeX + m_kickX) * m_shakeScale);
    m_shakeY = std::round((ry * s * m_maxShakeY) * m_shakeScale);
}

} // namespace fw
