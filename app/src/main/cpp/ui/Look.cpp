#include "ui/Look.h"
#include <cmath>

namespace om {

static constexpr float BEAT = 1.15f;                                       // seconds per heartbeat (same as MenuKit)
static float bump(float t, float c, float s) { const float d = (t - c) / s; return std::exp(-0.5f * d * d); }

Look::Look() {
    uint32_t seed = 12345;                                                 // deterministic motes: screenshots are reproducible
    auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; };
    for (int i = 0; i < 44; ++i)
        m_motes.push_back({rnd(), rnd(), 1.0f + rnd() * 2.2f, (rnd() - 0.5f) * 0.012f, -0.01f - rnd() * 0.02f, rnd() * 6.28f});
}

void Look::update(float dt) {
    m_time += dt;
    m_beat = std::fmod(m_beat + dt, BEAT);
    // two quick thumps per beat, then a long decay - the menu's heartbeat
    const float env = std::min(1.0f, bump(m_beat, 0, 0.055f) + 0.72f * bump(m_beat, 0.27f, 0.065f) + bump(m_beat - BEAT, 0, 0.055f));
    pulse += (env - pulse) * std::min(1.0f, (env > pulse ? 26.0f : 3.2f) * dt);
    for (Mote& m : m_motes) {
        m.x += m.vx * dt + std::sin(m_time / 2.0f + m.ph) * 0.00015f; m.y += m.vy * dt;
        if (m.y < -0.02f) { m.y = 1.02f; m.x = std::fmod(m.x * 7.31f + 0.37f, 1.0f); }
    }
}

void Look::backdrop(Painter& p) {
    const Rect s = p.screen();
    p.fillRect(s, Color{0, 0, 0, 255});
    const float vmax = std::max(s.w, s.h), cx = s.w * 0.5f, cy = s.h * 0.42f;
    const float sc = 1.0f - 0.2f * pulse;                                  // the core contracts on every beat
    auto ellipse = [&](float w, float h) { return Rect{cx - w * sc * 0.5f, cy - h * sc * 0.5f, w * sc, h * sc}; };
    p.glow(ellipse(1.70f * vmax, 1.00f * vmax), core, 0.8f * (0.55f + 0.2f * pulse));
    p.glow(ellipse(0.90f * vmax, 0.55f * vmax), core, 0.85f * 0.5f);
    p.glow(ellipse(std::min(430.0f, s.w * 0.8f), std::min(300.0f, s.w * 0.56f)), hot, 0.95f * 0.4f);
    for (const Mote& m : m_motes) {
        const float a = (0.25f + 0.2f * std::sin(m_time * 1.1f + m.ph)) * (0.85f + 0.25f * pulse);
        const float r = m.r * 5;
        p.glow(Rect{m.x * s.w - r, m.y * s.h - r, r * 2, r * 2}, mote, a);
    }
}

void Look::title(Painter& p, float cx, float y, const std::string& s, Font f) const {
    const float em = 0.3f, w = p.spacedWidth(s, f, em), h = p.lineHeight(f);
    p.glow(Rect{cx - w * 0.75f, y - h * 0.9f, w * 1.5f, h * 2.8f}, core, 0.32f + 0.12f * pulse);
    p.shadowSpaced(cx - w * 0.5f, y, s, f, accent, em);
}

void Look::focusMarks(Painter& p, float cx, float cy, float half, float t) const {
    if (t <= 0.01f) return;
    p.glow(Rect{cx - half - 110, cy - 30, (half + 110) * 2, 60}, core, 0.22f * t);
    const float ln = std::min(110.0f, 40.0f + half * 0.6f) * t, gap = 14;
    p.diamond(cx - half - gap - 4, cy, 4.5f, A(t));
    p.diamond(cx + half + gap + 4, cy, 4.5f, A(t));
    p.hfade(Rect{cx - half - gap - 12 - ln, cy - 1, ln, 2}, A(0), A(0.85f * t));
    p.hfade(Rect{cx + half + gap + 12, cy - 1, ln, 2}, A(0.85f * t), A(0));
}

void Look::button(Painter& p, Rect r, const std::string& label, bool primary, bool hover, bool focus, bool enabled) const {
    const bool lit = (hover || focus) && enabled;
    if (lit) p.glow(Rect{r.x - 36, r.y - 36, r.w + 72, r.h + 72}, core, 0.34f + 0.1f * pulse);      // box-shadow: 0 0 24px core
    p.fillRect(r, lit ? C(0.18f + (primary ? 0.06f : 0)) : (primary ? C(0.24f) : Color{0, 0, 0, 128}));
    p.strokeRect(r, lit || primary ? A(1) : A(0.45f));
    const Font f = font::label;
    const float lh = p.lineHeight(f);
    const Color tc = enabled ? accent : D(0.7f);
    const float w = p.spacedWidth(label, f, 0.2f);
    p.shadowSpaced(r.x + (r.w - w) / 2, r.y + (r.h - lh) / 2, label, f, tc, 0.2f);
}

void Look::panel(Painter& p, Rect r, float border, float fill) const {
    p.fillRect(r, Color{0, 0, 0, (Uint8)std::lround(fill * 255)});
    p.strokeRect(r, A(border));
}

void Look::bullet(Painter& p, float cx, float cy, bool lit, float half) const {
    if (lit) {
        p.glow(Rect{cx - half * 3, cy - half * 3, half * 6, half * 6}, core, 0.55f + 0.25f * pulse);
        p.diamond(cx, cy, half * 0.8f, A(1));
    } else p.diamond(cx, cy, half * 0.8f, D(0.9f), false);
}

} // namespace om
