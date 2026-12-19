#include "screens/Banner.h"

namespace om {

static const UiId ID_OPEN = mk(1), ID_CLOSE = mk(2);
static constexpr float H = 78, OUT = 0.25f;

void Banner::show(const std::vector<Arrival>& a) {
    if (a.empty()) return;
    m_count = (m_left > OUT ? m_count : 0) + (int)a.size();      // a banner already on screen absorbs the new arrivals
    m_last = a.back();
    if (m_left <= 0) m_age = 0;
    m_left = LIFE;
}

bool Banner::handleEvents(SDL_Event& e) { return m_left > 0 && gui.handle(e); }

void Banner::update(float dt) {
    if (m_left <= 0) return;
    m_age += dt; m_left -= dt; gui.update(dt);
    UiEvent ev;
    while (gui.pop(ev)) {
        if (ev.type != UiEvType::Click) continue;
        if (ev.id == ID_CLOSE) m_left = std::min(m_left, OUT);
        else if (ev.id == ID_OPEN) { const Arrival a = m_last; m_left = 0; app.openMail(a); return; }
    }
}

void Banner::render(SDL_Renderer*) {
    gui.beginFrame();
    if (m_left <= 0) return;
    Painter& p = app.painter; const Look& L = app.look; const View& v = app.view;
    const float in = easeOutCubic(m_age / 0.28f), out = clampf(m_left / OUT, 0, 1), k = std::min(in, out);
    const float w = v.colW(), x = v.colX(), y = v.safeT + 10 - (1 - k) * (H + 24);
    const Rect r{x, y, w, H};
    p.pushAlpha(std::min(1.0f, k * 1.4f));
    p.glow(Rect{x - 50, y - 36, w + 100, H + 72}, L.core, 0.3f + 0.15f * L.pulse);
    p.fillRect(r, Color{6, 16, 44, 244});                                      // opaque: the screen title must not show through
    L.panel(p, r, 0.9f, 0.9f);
    p.fillRect(Rect{x, y, 3, H}, L.A(0.9f));                                  // bright edge on the left, like a selected row
    gui.region(ID_OPEN, r);
    const bool hot = gui.hovered(ID_OPEN) || gui.pressed(ID_OPEN);
    if (hot) p.fillRect(r, L.C(0.14f));

    const float pad = 16, cx = x + pad + 6;
    p.glow(Rect{cx - 22, y + H / 2 - 22, 44, 44}, L.core, 0.5f + 0.3f * L.pulse);
    p.diamond(cx, y + H / 2, 5.5f, L.accent, true);

    const float tx = x + pad + 26, closeW = 36, tw = w - (tx - x) - pad - closeW;
    const std::string head = m_count > 1 ? std::to_string(m_count) + " NEW MAILS" : "NEW MAIL";
    float ty = y + 10;
    const float hw = p.spaced(tx, ty, head, font::tiny, L.hot, 0.2f);
    if (!m_last.scope.empty()) {                                              // which group mailbox it landed in
        std::string b; for (char ch : m_last.box) b += (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
        p.spaced(tx + hw + 14, ty, "- " + b, font::tiny, L.D(1), 0.15f);
    }
    ty += p.lineHeight(font::tiny) + 5;
    std::string from = m_last.from.empty() ? "UNKNOWN" : m_last.from;
    for (char& ch : from) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    p.shadowText(tx, ty, p.ellipsize(from, font::label, tw), font::label, L.accent);
    ty += p.lineHeight(font::label) + 4;
    p.text(tx, ty, m_last.subject, font::textS, withAlpha(L.accent, 0.78f), tw);

    const Rect cb{x + w - closeW - 4, y + 4, closeW, closeW};                 // dismiss
    gui.region(ID_CLOSE, cb);
    const Color xc = gui.hovered(ID_CLOSE) ? L.accent : L.D(1);
    const float mx = cb.x + cb.w / 2, my = cb.y + cb.h / 2;
    p.line(mx - 5, my - 5, mx + 5, my + 5, 1.5f, xc); p.line(mx - 5, my + 5, mx + 5, my - 5, 1.5f, xc);
    const float life = clampf(m_left / LIFE, 0, 1);                           // time left, as a hairline along the bottom
    p.fillRect(Rect{x, y + H - 2, w * life, 2}, L.A(0.6f));
    p.popAlpha();
}

} // namespace om
