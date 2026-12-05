// ui/Look.h - the Ozora menu look (ported from MenuKit.cpp / the studio site): black stage, a blue "core" glow that beats
// with the pulse, drifting motes, letter-spaced pixel text with a hard drop shadow, diamond markers, thin glowing borders.
// Every screen reads its colours from here and calls backdrop() first.
#pragma once
#include <vector>
#include "ui/Painter.h"

namespace om {

class Look {
public:
    // The palette. Same roles as the site's CSS variables: --core --hot --accent --dim --mote.
    Color core{56, 133, 255, 255}, hot{165, 200, 255, 255}, accent{211, 228, 255, 255}, dim{64, 93, 140, 255}, mote{146, 188, 255, 255};
    Color warn{255, 150, 120, 255};                  // spam / destructive hints

    float pulse = 0;                                 // 0..1 heartbeat envelope, drives every glow

    Look();
    void update(float dt);                           // once per frame
    void backdrop(Painter& p);                       // black + core glows + motes; first thing every screen draws

    Color A(float a) const { return withAlpha(accent, a); }     // accent at alpha  (rgba(var(--accent),a))
    Color C(float a) const { return withAlpha(core, a); }
    Color D(float a = 1) const { return withAlpha(dim, a); }
    Color shadow() const { return Color{0, 0, 0, 190}; }

    // ---- shared pieces ----
    // Screen title: big letter-spaced pixel text, hard shadow, soft core glow behind it.
    void title(Painter& p, float cx, float y, const std::string& s, Font f = font::huge) const;
    // The diamond + gradient line that frames a focused menu row (`.row.on`). `half` = half the text width.
    void focusMarks(Painter& p, float cx, float cy, float half, float t) const;
    // A bordered menu button (`.btn`). Returns nothing; register the same rect with Gui for clicks.
    void button(Painter& p, Rect r, const std::string& label, bool primary, bool hover, bool focus, bool enabled = true) const;
    // A bordered panel (`.cols section`): translucent black with a thin accent border.
    void panel(Painter& p, Rect r, float border = 0.2f, float fill = 0.6f) const;
    // Filled/hollow diamond bullet (unread marker, list bullet).
    void bullet(Painter& p, float cx, float cy, bool lit, float half = 4.5f) const;

private:
    struct Mote { float x, y, r, vx, vy, ph; };
    std::vector<Mote> m_motes;
    float m_beat = 0, m_time = 0;
};

} // namespace om
