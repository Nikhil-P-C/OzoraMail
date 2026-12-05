#include "ui/Gui.h"
#include "fw/input/Pointer.h"

namespace om {

// ---- ScrollView ---------------------------------------------------------------------------------------------------
void ScrollView::update(float dt) {
    if (dragging) return;
    const float mx = maxOffset();
    if (animating_) {                                         // wheel / programmatic scrolling
        offset = approach(offset, target_, 16.0f, dt);
        if (std::fabs(offset - target_) < 0.4f) { offset = target_; animating_ = false; }
        return;
    }
    if (std::fabs(vel) > 8.0f) {                              // fling
        offset += vel * dt; vel *= std::exp(-3.4f * dt);
        if (offset < 0 || offset > mx) { offset = clampf(offset, 0, mx); vel = 0; }
    } else vel = 0;
}
void ScrollView::ensureVisible(float y0, float y1, float margin) {
    if (y0 - margin < offset) scrollTo(y0 - margin);
    else if (y1 + margin > offset + view) scrollTo(y1 + margin - view);
}

// ---- Gui ----------------------------------------------------------------------------------------------------------
void Gui::beginFrame() {
    m_prev.swap(m_regs); m_prevScrolls.swap(m_scrolls);
    m_regs.clear(); m_scrolls.clear();
}
void Gui::region(UiId id, Rect r, int flags) {
    const Rect a = intersect(m_p.toAbs(r), m_p.currentClip());                 // hit-test only the visible part
    if (a.w > 0 && a.h > 0) m_regs.push_back({id, a, flags});
}
void Gui::scrollRegion(Rect r, ScrollView& sv) {
    const Rect a = intersect(m_p.toAbs(r), m_p.currentClip());
    m_scrolls.push_back({a, &sv});
}
const Gui::Reg* Gui::topAt(float x, float y) const {
    for (auto it = m_prev.rbegin(); it != m_prev.rend(); ++it) if (hit(it->r, x, y)) return &*it;     // last drawn = on top
    return nullptr;
}
Gui::ScrollReg* Gui::scrollAt(float x, float y) {
    for (auto it = m_prevScrolls.rbegin(); it != m_prevScrolls.rend(); ++it) if (hit(it->r, x, y)) return &*it;
    return nullptr;
}

void Gui::toDp(const SDL_Event& e, float& x, float& y) const {
    float px = 0, py = 0;
    if (e.type == SDL_EVENT_MOUSE_WHEEL) SDL_RenderCoordinatesFromWindow(m_p.renderer(), e.wheel.mouse_x, e.wheel.mouse_y, &px, &py);
    else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) SDL_RenderCoordinatesFromWindow(m_p.renderer(), e.button.x, e.button.y, &px, &py);
    else fw::input::GetPointerPosition(e, m_p.renderer(), px, py);
    x = px / m_p.scale(); y = py / m_p.scale();
}

bool Gui::handle(const SDL_Event& e) {
    float x = 0, y = 0;
    if (e.type == SDL_EVENT_MOUSE_WHEEL) {
        toDp(e, x, y);
        if (ScrollReg* s = scrollAt(x, y)) { s->sv->wheel(-e.wheel.y * 64.0f); return true; }
        return false;
    }
    if (fw::input::IsPointerDown(e)) {
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) m_mouseSeen = true;
        toDp(e, x, y); m_px = x; m_py = y;
        const Reg* r = topAt(x, y);
        ScrollReg* s = scrollAt(x, y);
        m_press = Press{}; m_samples.clear();
        if (!r && !s) return false;
        m_press.active = true; m_press.id = r ? r->id : 0; m_press.flags = r ? r->flags : 0;
        m_press.x0 = x; m_press.y0 = m_press.lastY = y; m_press.t0 = m_time; m_press.sv = s ? s->sv : nullptr;
        if (m_press.sv) { m_press.sv->vel = 0; m_samples.push_back({m_time, y}); }
        return true;
    }
    if (fw::input::IsPointerMotion(e)) {
        if (e.type == SDL_EVENT_MOUSE_MOTION) m_mouseSeen = true;
        toDp(e, x, y); m_px = x; m_py = y;
        if (m_press.active) {
            if (!m_press.captured && std::fabs(y - m_press.y0) + std::fabs(x - m_press.x0) > 10) {
                if (m_press.sv) { m_press.captured = true; m_press.sv->dragging = true; }        // becomes a scroll drag
                else m_press.active = false;                                                     // moved off a button: cancel
            }
            if (m_press.captured && m_press.sv) {
                m_press.sv->dragBy(y - m_press.lastY); m_press.lastY = y;
                m_samples.push_back({m_time, y}); if (m_samples.size() > 12) m_samples.erase(m_samples.begin());
            }
            return true;
        }
        if (e.type == SDL_EVENT_MOUSE_MOTION) { const Reg* r = topAt(x, y); m_hover = r ? r->id : 0; }
        return false;
    }
    if (fw::input::IsPointerUp(e)) {
        toDp(e, x, y); m_px = x; m_py = y;
        if (!m_press.active) return false;
        if (m_press.captured && m_press.sv) {
            float v = 0;
            if (m_samples.size() >= 2) { const Sample& a = m_samples.front(); const Sample& b = m_samples.back(); if (b.t - a.t > 0.005f) v = (b.y - a.y) / (b.t - a.t); }
            m_press.sv->release(v);
        } else if (!m_press.longFired && m_press.id) {
            const Reg* r = topAt(x, y);
            if (r && r->id == m_press.id && (m_press.flags & R_CLICK)) m_events.push_back({r->id, UiEvType::Click, x, y});
        }
        m_press = Press{};
        return true;
    }
    return false;
}

void Gui::update(float dt) {
    m_time += dt;
    if (m_press.active && !m_press.captured && !m_press.longFired && (m_press.flags & R_LONG) && m_time - m_press.t0 > 0.5f) {
        m_press.longFired = true; m_events.push_back({m_press.id, UiEvType::LongPress, m_px, m_py});
    }
}
bool Gui::pop(UiEvent& out) { if (m_events.empty()) return false; out = m_events.front(); m_events.pop_front(); return true; }

} // namespace om
