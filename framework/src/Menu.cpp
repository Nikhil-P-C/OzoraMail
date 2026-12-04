// fw/ui/Menu.cpp
#include "fw/ui/Menu.h"
#include "fw/gfx/Draw.h"
#include <algorithm>

namespace fw::ui {

Menu& Menu::addButton(const std::string& label, std::function<void()> cb) {
    Item it; it.kind = Kind::Button; it.label = label; it.onActivate = std::move(cb);
    m_items.push_back(std::move(it));
    ensureFocus();
    return *this;
}
Menu& Menu::addSlider(const std::string& label, float min, float max, float value, std::function<void(float)> cb) {
    Item it; it.kind = Kind::Slider; it.label = label; it.min = min; it.max = max;
    it.value = std::clamp(value, min, max); it.onSlide = std::move(cb);
    m_items.push_back(std::move(it));
    ensureFocus();
    return *this;
}
Menu& Menu::addToggle(const std::string& label, bool on, std::function<void(bool)> cb) {
    Item it; it.kind = Kind::Toggle; it.label = label; it.on = on; it.onToggle = std::move(cb);
    m_items.push_back(std::move(it));
    ensureFocus();
    return *this;
}
Menu& Menu::addLabel(const std::string& text) {
    Item it; it.kind = Kind::Label; it.label = text;
    m_items.push_back(std::move(it));
    return *this;
}

// The focus must never rest on a label / disabled row: if it does (e.g. a caption was added first), move it forward.
void Menu::ensureFocus() {
    if (!m_items.empty() && !focusable(m_focus)) moveFocus(+1);
}

void Menu::setFocus(int i) {
    if (i >= 0 && i < (int)m_items.size() && focusable(i)) m_focus = i;
}

SDL_FRect Menu::rowRect(int i) const {
    const float top = m_area.y + (m_title.empty() ? 0.0f : m_theme.rowHeight + m_theme.rowGap);
    return { m_area.x, top + (float)i * (m_theme.rowHeight + m_theme.rowGap), m_area.w, m_theme.rowHeight };
}

SDL_FRect Menu::sliderTrack(int i) const {
    const SDL_FRect r = rowRect(i);
    const float w = r.w * 0.42f;
    return { r.x + r.w - w - 20.0f, r.y + r.h * 0.5f - 4.0f, w, 8.0f };
}

int Menu::rowAt(float px, float py) const {
    for (int i = 0; i < (int)m_items.size(); ++i)
        if (focusable(i)) {
            const SDL_FRect r = rowRect(i);
            if (input::PointInRect(px, py, r.x, r.y, r.w, r.h)) return i;
        }
    return -1;
}

void Menu::moveFocus(int dir) {
    const int n = (int)m_items.size();
    if (n == 0) return;
    int i = m_focus;
    for (int step = 0; step < n; ++step) {
        i = (i + dir + n) % n;
        if (focusable(i)) { m_focus = i; return; }
    }
}

void Menu::adjust(int i, int dir) {
    Item& it = m_items[(size_t)i];
    if (it.kind == Kind::Slider) {
        const float step = (it.max - it.min) * 0.05f;
        const float v = std::clamp(it.value + step * (float)dir, it.min, it.max);
        if (v != it.value) { it.value = v; if (it.onSlide) it.onSlide(v); }
    } else if (it.kind == Kind::Toggle) {
        it.on = !it.on;
        if (it.onToggle) it.onToggle(it.on);
    }
}

void Menu::setSliderFromX(int i, float px) {
    Item& it = m_items[(size_t)i];
    const SDL_FRect t = sliderTrack(i);
    const float f = std::clamp((px - t.x) / t.w, 0.0f, 1.0f);
    const float v = it.min + (it.max - it.min) * f;
    if (v != it.value) { it.value = v; if (it.onSlide) it.onSlide(v); }
}

void Menu::activate(int i) {
    Item& it = m_items[(size_t)i];
    if (it.kind == Kind::Button) { if (it.onActivate) it.onActivate(); }
    else if (it.kind == Kind::Toggle) adjust(i, +1);
}

bool Menu::handleEvent(const SDL_Event& e, SDL_Renderer* renderer) {
    // gamepad d-pad / stick: collected here, turned into repeated actions in update()
    if (m_nav.handleEvent(e)) return true;

    const input::MenuAction a = input::GetMenuAction(e);
    switch (a) {
        case input::MenuAction::UP:      moveFocus(-1); return true;
        case input::MenuAction::DOWN:    moveFocus(+1); return true;
        case input::MenuAction::LEFT:    if (!m_items.empty()) adjust(m_focus, -1); return true;
        case input::MenuAction::RIGHT:   if (!m_items.empty()) adjust(m_focus, +1); return true;
        case input::MenuAction::CONFIRM: if (!m_items.empty()) activate(m_focus);   return true;
        default: break;
    }

    float px = 0, py = 0;
    if (input::IsPointerDown(e)) {
        input::GetPointerPosition(e, renderer, px, py);
        const int row = rowAt(px, py);
        if (row < 0) return false;
        m_focus = row;
        const Item& it = m_items[(size_t)row];
        if (it.kind == Kind::Slider) { m_dragging = row; setSliderFromX(row, px); }
        else if (it.kind == Kind::Toggle) adjust(row, +1);
        else m_pressed = row;
        return true;
    }
    if (input::IsPointerMotion(e)) {
        input::GetPointerPosition(e, renderer, px, py);
        if (m_dragging >= 0) { setSliderFromX(m_dragging, px); return true; }
        const int row = rowAt(px, py);
        if (row >= 0) m_focus = row;                      // hover moves focus
        return false;
    }
    if (input::IsPointerUp(e)) {
        input::GetPointerPosition(e, renderer, px, py);
        bool used = false;
        if (m_dragging >= 0) { m_dragging = -1; used = true; }
        if (m_pressed >= 0) {
            if (rowAt(px, py) == m_pressed) activate(m_pressed);   // released on the same row = a click
            m_pressed = -1;
            used = true;
        }
        return used;
    }
    return false;
}

void Menu::update(float dt) {
    const input::MenuAction a = m_nav.update(dt);
    switch (a) {
        case input::MenuAction::UP:    moveFocus(-1); break;
        case input::MenuAction::DOWN:  moveFocus(+1); break;
        case input::MenuAction::LEFT:  if (!m_items.empty()) adjust(m_focus, -1); break;
        case input::MenuAction::RIGHT: if (!m_items.empty()) adjust(m_focus, +1); break;
        default: break;
    }
}

void Menu::render(SDL_Renderer* r) const {
    const float s = m_theme.textScale;
    const float textY = (m_theme.rowHeight - draw::textHeight(s)) * 0.5f;
    if (!m_title.empty()) {
        const SDL_FRect t = { m_area.x, m_area.y, m_area.w, m_theme.rowHeight };
        draw::textCentered(r, t.x + t.w * 0.5f, t.y + textY, m_title, m_theme.accent, s * 1.25f);
    }
    for (int i = 0; i < (int)m_items.size(); ++i) {
        const Item& it = m_items[(size_t)i];
        const SDL_FRect row = rowRect(i);
        const bool focused = (i == m_focus) && it.kind != Kind::Label;
        const SDL_Color txt = it.enabled ? (focused ? m_theme.accent : m_theme.text) : m_theme.textDim;

        if (it.kind == Kind::Label) {
            draw::textCentered(r, row.x + row.w * 0.5f, row.y + textY, it.label, m_theme.textDim, s);
            continue;
        }
        draw::fillRect(r, row, focused ? m_theme.rowFocus : m_theme.row);
        if (focused) draw::fillRect(r, {row.x, row.y, 5.0f, row.h}, m_theme.accent);

        if (it.kind == Kind::Button) {
            draw::textCentered(r, row.x + row.w * 0.5f, row.y + textY, it.label, txt, s);
        } else if (it.kind == Kind::Toggle) {
            draw::text(r, row.x + 20.0f, row.y + textY, it.label, txt, s);
            const std::string v = it.on ? "ON" : "OFF";
            draw::text(r, row.x + row.w - 20.0f - draw::textWidth(v, s), row.y + textY, v, it.on ? m_theme.accent : m_theme.textDim, s);
        } else {   // slider
            draw::text(r, row.x + 20.0f, row.y + textY, it.label, txt, s);
            const SDL_FRect tr = sliderTrack(i);
            draw::fillRect(r, tr, {10, 12, 22, 255});
            const float f = (it.max > it.min) ? (it.value - it.min) / (it.max - it.min) : 0.0f;
            draw::fillRect(r, {tr.x, tr.y, tr.w * f, tr.h}, m_theme.accent);
            draw::fillCircle(r, tr.x + tr.w * f, tr.y + tr.h * 0.5f, 11.0f, focused ? m_theme.accent : m_theme.text);
        }
    }
}

} // namespace fw::ui
