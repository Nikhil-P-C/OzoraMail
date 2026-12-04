#include "ui/Gui.h"
#include "ui/TextEdit.h"
#include "fw/input/Pointer.h"

namespace om {

// ---- ScrollView ----------------------------------------------------------------------------------------------------
void ScrollView::update(float dt) {
    if (dragging) return;
    const float mx = maxOffset();
    if (animating_) {                                         // wheel / programmatic scrolling
        offset = approach(offset, target_, 16.0f, dt);
        if (std::fabs(offset - target_) < 0.4f) { offset = target_; animating_ = false; }
        return;
    }
    if (offset < 0 || offset > mx) {                          // rubber band back inside
        float to = offset < 0 ? 0 : mx;
        offset = approach(offset, to, 14.0f, dt); vel = 0;
        if (std::fabs(offset - to) < 0.3f) offset = to;
        return;
    }
    if (std::fabs(vel) > 8.0f) {
        offset += vel * dt; vel *= std::exp(-3.4f * dt);      // friction
        if (offset < 0 || offset > mx) { vel *= 0.35f; }      // hit an edge: small overshoot then spring back
    } else vel = 0;
}
void ScrollView::dragBy(float d) {
    animating_ = false; dragging = true; vel = 0;
    float resist = (offset < 0 || offset > maxOffset()) ? 0.4f : 1.0f;
    offset -= d * resist;
    if (maxOffset() <= 0 && offset > 0) offset = 0;
}
void ScrollView::release(float v) { dragging = false; vel = -v; if (maxOffset() <= 0 && offset >= 0) vel = 0; }
void ScrollView::ensureVisible(float y0, float y1, float margin) {
    if (y0 - margin < offset) scrollTo(y0 - margin, true);
    else if (y1 + margin > offset + view) scrollTo(y1 + margin - view, true);
}

// ---- Gui -----------------------------------------------------------------------------------------------------------
void Gui::beginFrame() {
    m_prev.swap(m_regs); m_prevScrolls.swap(m_scrolls);
    m_regs.clear(); m_scrolls.clear();
}

void Gui::region(UiId id, Rect r, int flags, uint32_t key) {
    Rect a = intersect(m_p.toAbs(r), m_p.currentClip());
    if (a.w <= 0 || a.h <= 0) return;
    // keep the full (unclipped) rect for swipe width but hit-test on the visible part
    m_regs.push_back(Reg{id, a, flags, key, nullptr});
    m_regs.back().r = a;
}
void Gui::scrollRegion(UiId id, Rect r, ScrollView& sv) {
    Rect a = intersect(m_p.toAbs(r), m_p.currentClip());
    m_scrolls.push_back(ScrollReg{id, a, &sv});
}
void Gui::dragRegion(UiId id, Rect r, std::function<void(DragPhase, float, float)> cb) {
    Rect a = intersect(m_p.toAbs(r), m_p.currentClip());
    if (a.w <= 0 || a.h <= 0) return;
    m_regs.push_back(Reg{id, a, R_DRAG, 0, std::move(cb)});
}

const Gui::Reg* Gui::topAt(float x, float y, int mask) const {
    for (auto it = m_prev.rbegin(); it != m_prev.rend(); ++it) if ((it->flags & mask) && hit(it->r, x, y)) return &*it;
    return nullptr;
}
Gui::ScrollReg* Gui::scrollAt(float x, float y) {
    for (auto it = m_prevScrolls.rbegin(); it != m_prevScrolls.rend(); ++it) if (hit(it->r, x, y)) return &*it;
    return nullptr;
}

void Gui::toDp(const SDL_Event& e, float& x, float& y) const {
    float px = 0, py = 0;
    if (e.type == SDL_EVENT_MOUSE_WHEEL) { SDL_RenderCoordinatesFromWindow(m_p.renderer(), e.wheel.mouse_x, e.wheel.mouse_y, &px, &py); }
    else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) { SDL_RenderCoordinatesFromWindow(m_p.renderer(), e.button.x, e.button.y, &px, &py); }
    else fw::input::GetPointerPosition(e, m_p.renderer(), px, py);
    x = px / m_p.scale(); y = py / m_p.scale();
}

float Gui::velocityAlong(bool horizontal) const {
    if (m_samples.size() < 2) return 0;
    const Sample& last = m_samples.back();
    const Sample* first = &m_samples.front();
    for (const Sample& s : m_samples) if (last.t - s.t <= 0.1f) { first = &s; break; }
    float dt = last.t - first->t; if (dt < 0.005f) return 0;
    return ((horizontal ? last.x - first->x : last.y - first->y)) / dt;
}

bool Gui::handle(const SDL_Event& e) {
    // keyboard / IME go to the focused text field first
    if (m_focus && (e.type == SDL_EVENT_TEXT_INPUT || e.type == SDL_EVENT_TEXT_EDITING || e.type == SDL_EVENT_KEY_DOWN)) {
        if (m_focus->handleEvent(e)) return true;
    }
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) { cancel(); return false; }
    float x, y;
    if (e.type == SDL_EVENT_MOUSE_WHEEL) {
        m_mouseSeen = true;
        toDp(e, x, y);
        if (ScrollReg* s = scrollAt(x, y)) {
            float amt = (s->sv->horizontal ? -e.wheel.x : -e.wheel.y) * 64.0f;
            if (!s->sv->horizontal && e.wheel.x != 0 && e.wheel.y == 0) amt = 0;
            s->sv->wheel(amt); return true;
        }
        return false;
    }
    if (fw::input::IsPointerDown(e)) {
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) { m_mouseSeen = true; m_clicks = e.button.clicks; } else m_clicks = 1;
        toDp(e, x, y); m_px = x; m_py = y;
        down(x, y, false);
        return true;
    }
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_RIGHT && e.button.which != SDL_TOUCH_MOUSEID) {
        toDp(e, x, y); m_mouseSeen = true;
        if (const Reg* r = topAt(x, y, R_CLICK | R_LONG)) m_events.push_back(UiEvent{r->id, r->key, UiEvType::ContextClick, x, y, 0});
        return true;
    }
    if (fw::input::IsPointerMotion(e)) {
        if (e.type == SDL_EVENT_MOUSE_MOTION) m_mouseSeen = true;
        toDp(e, x, y); m_px = x; m_py = y;
        if (m_press.active) { move(x, y); return true; }
        if (e.type == SDL_EVENT_MOUSE_MOTION) { const Reg* r = topAt(x, y, R_CLICK); m_hover = r ? r->id : 0; return r != nullptr; }
        return false;
    }
    if (fw::input::IsPointerUp(e)) {
        toDp(e, x, y); m_px = x; m_py = y;
        if (m_press.active) { up(x, y); return true; }
        return false;
    }
    if (e.type == SDL_EVENT_FINGER_CANCELED) { cancel(); return true; }
    return false;
}

void Gui::down(float x, float y, bool right) {
    cancel();
    m_press = Press{};
    m_press.active = true; m_press.rightButton = right; m_press.x0 = x; m_press.y0 = y; m_press.t0 = m_time;
    m_samples.clear(); m_samples.push_back({m_time, x, y});
    if (const Reg* r = topAt(x, y, R_CLICK | R_LONG | R_SWIPE_L | R_SWIPE_R | R_DRAG | R_BLOCK)) {
        m_press.id = r->id; m_press.flags = r->flags; m_press.key = r->key; m_press.rect = r->r; m_press.swipeW = r->r.w;
        if (r->flags & R_DRAG) { m_press.cap = Press::Drag; m_press.captured = true; m_press.drag = r->drag; if (m_press.drag) m_press.drag(DragPhase::Begin, x, y); }
    }
    if (ScrollReg* s = scrollAt(x, y)) { m_press.sv = s->sv; s->sv->stop(); }
    // a tap on a field's label area etc. clears keyboard focus unless a drag region (text field) took it
    if (m_press.cap != Press::Drag && m_focus) setFocus(nullptr);
}

void Gui::move(float x, float y) {
    m_samples.push_back({m_time, x, y}); if (m_samples.size() > 12) m_samples.erase(m_samples.begin());
    const float dx = x - m_press.x0, dy = y - m_press.y0;
    switch (m_press.cap) {
        case Press::Drag: if (m_press.drag) m_press.drag(DragPhase::Move, x, y); return;
        case Press::Scroll: {
            const float d = m_press.sv->horizontal ? x - m_samples[m_samples.size() >= 2 ? m_samples.size() - 2 : 0].x : y - m_samples[m_samples.size() >= 2 ? m_samples.size() - 2 : 0].y;
            m_press.sv->dragBy(d); return;
        }
        case Press::Swipe: {
            Swipe& s = m_swipes[m_press.key];
            float off = dx;
            if (!(m_press.flags & R_SWIPE_R)) off = std::min(off, 0.0f);
            if (!(m_press.flags & R_SWIPE_L)) off = std::max(off, 0.0f);
            s.off = off; s.target = off; s.released = false; return;
        }
        default: break;
    }
    if (!m_press.moved && (std::fabs(dx) > 8 || std::fabs(dy) > 8)) {
        m_press.moved = true;
        const bool horiz = std::fabs(dx) > std::fabs(dy) * 1.2f;
        if ((m_press.flags & (R_SWIPE_L | R_SWIPE_R)) && horiz) { m_press.cap = Press::Swipe; m_press.captured = true; m_swipes[m_press.key] = Swipe{}; return; }
        if (m_press.sv && (m_press.sv->horizontal ? std::fabs(dx) >= std::fabs(dy) : std::fabs(dy) >= std::fabs(dx))) {
            m_press.cap = Press::Scroll; m_press.captured = true;
            m_press.sv->dragBy(m_press.sv->horizontal ? dx : dy);
        }
    }
}

void Gui::up(float x, float y) {
    Press p = m_press; m_press.active = false;
    switch (p.cap) {
        case Press::Drag: if (p.drag) p.drag(DragPhase::End, x, y); return;
        case Press::Scroll: p.sv->release(velocityAlong(p.sv->horizontal)); return;
        case Press::Swipe: {
            Swipe& s = m_swipes[p.key];
            const float v = velocityAlong(true);
            const bool commit = std::fabs(s.off) > p.swipeW * 0.4f || (std::fabs(v) > 900 && std::fabs(s.off) > 24 && (v > 0) == (s.off > 0));
            s.released = true;
            if (commit) { int dir = s.off > 0 ? 1 : -1; s.target = dir * p.swipeW; m_events.push_back(UiEvent{p.id, p.key, UiEvType::SwipeCommit, x, y, dir}); }
            else s.target = 0;
            return;
        }
        default: break;
    }
    if (p.id && !p.longFired && !p.moved && (p.flags & R_CLICK) && hit(p.rect, x, y))
        m_events.push_back(UiEvent{p.id, p.key, UiEvType::Click, x, y, 0});
}

void Gui::cancel() {
    if (m_press.active && m_press.cap == Press::Drag && m_press.drag) m_press.drag(DragPhase::End, m_px, m_py);
    if (m_press.active && m_press.cap == Press::Scroll && m_press.sv) m_press.sv->release(0);
    if (m_press.active && m_press.cap == Press::Swipe) m_swipes[m_press.key].target = 0;
    m_press.active = false;
}

void Gui::update(float dt) {
    m_time += dt;
    for (auto& sr : m_prevScrolls) sr.sv->update(dt);
    // long press
    if (m_press.active && !m_press.captured && !m_press.moved && !m_press.longFired && (m_press.flags & R_LONG) && m_time - m_press.t0 > 0.45f) {
        m_press.longFired = true;
        m_events.push_back(UiEvent{m_press.id, m_press.key, UiEvType::LongPress, m_press.x0, m_press.y0, 0});
    }
    // state layers
    for (auto& kv : m_layer) {
        float target = (m_press.active && !m_press.captured && m_press.id == kv.first) ? 1.0f : (m_hover == kv.first ? 0.45f : 0.0f);
        kv.second = approach(kv.second, target, target > kv.second ? 30.0f : 9.0f, dt);
    }
    if (m_press.active && !m_press.captured && m_press.id) m_layer.emplace(m_press.id, 0.0f);
    if (m_hover) m_layer.emplace(m_hover, 0.0f);
    for (auto it = m_layer.begin(); it != m_layer.end();) { if (it->second < 0.01f && it->first != m_hover && !(m_press.active && m_press.id == it->first)) it = m_layer.erase(it); else ++it; }
    // swipe springs
    for (auto it = m_swipes.begin(); it != m_swipes.end();) {
        Swipe& s = it->second;
        if (s.released) s.off = approach(s.off, s.target, 18.0f, dt);
        if (s.released && std::fabs(s.off) < 0.4f && s.target == 0) it = m_swipes.erase(it); else ++it;
    }
}

bool Gui::pop(UiEvent& out) { if (m_events.empty()) return false; out = m_events.front(); m_events.pop_front(); return true; }
float Gui::stateLayer(UiId id) const { auto it = m_layer.find(id); return it == m_layer.end() ? 0.0f : it->second; }
float Gui::swipeOffset(uint32_t key) const { auto it = m_swipes.find(key); return it == m_swipes.end() ? 0.0f : it->second.off; }
void Gui::resetSwipe(uint32_t key) { m_swipes.erase(key); }

void Gui::setFocus(TextEdit* t) {
    if (m_focus == t) return;
    if (m_focus) m_focus->setFocused(false);
    m_focus = t;
    SDL_Window* w = SDL_GetRenderWindow(m_p.renderer());
    if (t) { t->setFocused(true); if (w) SDL_StartTextInput(w); }
    else if (w) SDL_StopTextInput(w);
}

} // namespace om
