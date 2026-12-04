// fw/ui/VirtualControls.cpp
#include "fw/ui/VirtualControls.h"
#include "fw/input/Pointer.h"
#include "fw/gfx/Draw.h"
#include <algorithm>
#include <cmath>

namespace fw::ui {

PointerId pointerIdOf(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_MOTION:
            return { true, (Uint64)e.tfinger.fingerID };
        case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_MOUSE_MOTION:
            return { true, 0 };            // the mouse is "finger 0"; real finger ids are never 0 in practice
        default: return {};
    }
}

static bool inCircle(float px, float py, SDL_FPoint c, float r) {
    const float dx = px - c.x, dy = py - c.y;
    return dx * dx + dy * dy <= r * r;
}

// ---- joystick ----

bool VirtualJoystick::handleEvent(const SDL_Event& e, SDL_Renderer* renderer) {
    float px = 0, py = 0;
    if (input::IsPointerDown(e)) {
        input::GetPointerPosition(e, renderer, px, py);
        if (m_active || !inCircle(px, py, m_center, m_radius * 1.4f)) return false;
        m_active = true;
        m_finger = pointerIdOf(e).id;
    } else if (input::IsPointerMotion(e)) {
        if (!m_active || pointerIdOf(e).id != m_finger) return false;
        input::GetPointerPosition(e, renderer, px, py);
    } else if (input::IsPointerUp(e)) {
        if (!m_active || pointerIdOf(e).id != m_finger) return false;
        reset();
        sync();
        return true;
    } else {
        return false;
    }
    float dx = (px - m_center.x) / m_radius, dy = (py - m_center.y) / m_radius;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len > 1.0f) { dx /= len; dy /= len; }
    m_x = dx; m_y = dy;
    sync();
    return true;
}

void VirtualJoystick::bindAxes(ActionMap* map, ActionId l, ActionId r, ActionId u, ActionId d, float threshold) {
    m_map = map; m_left = l; m_right = r; m_up = u; m_down = d; m_threshold = threshold;
}

void VirtualJoystick::sync() {
    if (!m_map) return;
    auto put = [&](ActionId a, float v) {
        if (a < 0) return;
        const float over = (v - m_threshold) / (1.0f - m_threshold);
        m_map->setVirtual(a, over > 0.0f, std::clamp(over, 0.0f, 1.0f));
    };
    put(m_left, -m_x); put(m_right, m_x); put(m_up, -m_y); put(m_down, m_y);
}

void VirtualJoystick::render(SDL_Renderer* r) const {
    draw::fillCircle(r, m_center.x, m_center.y, m_radius, {255, 255, 255, 28});
    draw::ring(r, m_center.x, m_center.y, m_radius, 3.0f, {255, 255, 255, 90});
    draw::fillCircle(r, m_center.x + m_x * m_radius * 0.6f, m_center.y + m_y * m_radius * 0.6f, m_radius * 0.38f,
                     m_active ? SDL_Color{255, 255, 255, 190} : SDL_Color{255, 255, 255, 110});
}

// ---- button ----

bool TouchButton::handleEvent(const SDL_Event& e, SDL_Renderer* renderer) {
    float px = 0, py = 0;
    if (input::IsPointerDown(e)) {
        input::GetPointerPosition(e, renderer, px, py);
        if (m_held || !inCircle(px, py, m_center, m_radius)) return false;
        m_held = true;
        m_finger = pointerIdOf(e).id;
        sync();
        return true;
    }
    if (input::IsPointerUp(e)) {
        if (!m_held || pointerIdOf(e).id != m_finger) return false;
        m_held = false;
        sync();
        return true;
    }
    return false;
}

void TouchButton::render(SDL_Renderer* r) const {
    draw::fillCircle(r, m_center.x, m_center.y, m_radius, m_held ? SDL_Color{255, 255, 255, 120} : SDL_Color{255, 255, 255, 40});
    draw::ring(r, m_center.x, m_center.y, m_radius, 3.0f, {255, 255, 255, 110});
    const float s = std::max(1.0f, m_radius / 20.0f);
    draw::textCentered(r, m_center.x, m_center.y - draw::textHeight(s) * 0.5f, m_label, {255, 255, 255, 220}, s);
}

} // namespace fw::ui
