#include "screens/Toast.h"

namespace om {

static const UiId ID_ACTION = mk(1);
static constexpr float BAR_LIFT = 96;   // clears the 80dp bottom bars

void Toast::show(const std::string& msg, const std::string& action, std::function<void()> cb, float seconds) {
    m_msg = msg; m_action = action; m_cb = std::move(cb); m_left = seconds; m_age = 0;
}

bool Toast::handleEvents(SDL_Event& e) { return m_left > 0 && gui.handle(e); }

void Toast::update(float dt) {
    if (m_left <= 0) return;
    m_age += dt; m_left -= dt; gui.update(dt);
    UiEvent ev;
    while (gui.pop(ev)) if (ev.id == ID_ACTION && ev.type == UiEvType::Click) {
        auto cb = std::move(m_cb); m_left = 0; m_cb = nullptr;
        if (cb) cb();
    }
}

void Toast::render(SDL_Renderer*) {
    gui.beginFrame();
    if (m_left <= 0) return;
    Painter& p = app.painter; const Look& L = app.look; const View& v = app.view;
    const float fade = std::min(easeOutCubic(m_age / 0.18f), clampf(m_left / 0.3f, 0, 1));
    const Font f = font::label; const float em = 0.1f;
    const float lh = p.lineHeight(f), h = 44;
    const float actW = m_action.empty() ? 0 : p.spacedWidth(m_action, f, 0.2f) + 28;
    const float w = std::min(v.colW(), std::max(220.0f, p.spacedWidth(m_msg, f, em) + 40 + actW));
    const float x = v.colX() + (v.colW() - w) / 2, y = v.h - v.safeB - BAR_LIFT - h + (1 - fade) * 10;
    p.pushAlpha(fade);
    L.panel(p, Rect{x, y, w, h}, 0.55f, 0.85f);
    p.glow(Rect{x - 40, y - 30, w + 80, h + 60}, L.core, 0.2f);
    p.shadowSpaced(x + 16, y + (h - lh) / 2, p.ellipsize(m_msg, f, w - 32 - actW), f, L.accent, em);
    if (!m_action.empty()) {
        const Rect b{x + w - actW - 6, y + 6, actW, h - 12};
        gui.region(ID_ACTION, b);
        L.button(p, b, m_action, true, gui.hovered(ID_ACTION) || gui.pressed(ID_ACTION), false);
    }
    p.popAlpha();
}

} // namespace om
