#include "ui/Widgets.h"

namespace om::wd {

void tint(Ui& ui, Gui& g, UiId id, Rect r, float radius, Color base) {
    float a = g.stateLayer(id);
    if (a > 0.01f) ui.p.fillRR(r, radius, withAlpha(base, 0.12f * a));
}

void iconButton(Ui& ui, Gui& g, UiId id, float cx, float cy, uint32_t ic, Color c, float size, float hit) {
    Rect r{cx - hit / 2, cy - hit / 2, hit, hit};
    g.region(id, r, R_CLICK);
    tint(ui, g, id, r, hit / 2, ui.th.onSurface);
    ui.p.icon(ic, cx, cy, size, c);
}

float buttonWidth(Ui& ui, const std::string& label, uint32_t lead) {
    return ui.p.textWidth(label, font::bodyM) + 32 + (lead ? 26 : 0);
}

float button(Ui& ui, Gui& g, UiId id, Rect r, const std::string& label, BtnStyle st, uint32_t lead, bool enabled) {
    const Theme& t = ui.th; Painter& p = ui.p;
    if (r.w <= 0) r.w = buttonWidth(ui, label, lead);
    if (r.h <= 0) r.h = 40;
    Color bg{0, 0, 0, 0}, fg = t.primary; bool border = false;
    switch (st) {
        case BtnStyle::Filled: bg = t.primary; fg = t.onPrimary; break;
        case BtnStyle::Tonal: bg = t.primaryContainer; fg = t.onPrimaryContainer; break;
        case BtnStyle::Outlined: border = true; break;
        case BtnStyle::Danger: bg = t.error; fg = t.dark ? hex(0x601410) : hex(0xFFFFFF); break;
        default: break;
    }
    if (!enabled) { fg = withAlpha(t.onSurface, 0.38f); if (bg.a) bg = withAlpha(t.onSurface, 0.12f); }
    else g.region(id, r, R_CLICK);
    if (border) p.strokeRR(r, r.h / 2, 1, t.outline, t.surface); else if (bg.a) p.fillRR(r, r.h / 2, bg);
    if (enabled) tint(ui, g, id, r, r.h / 2, st == BtnStyle::Filled || st == BtnStyle::Danger ? fg : t.primary);
    float tw = p.textWidth(label, font::bodyM), total = tw + (lead ? 26 : 0), x = r.x + (r.w - total) / 2, cy = r.y + r.h / 2;
    if (lead) { p.icon(lead, x + 9, cy, 18, fg); x += 26; }
    p.text(x, cy - p.lineHeight(font::bodyM) / 2, label, font::bodyM, fg);
    return r.w;
}

float chipWidth(Ui& ui, const std::string& label, uint32_t lead, uint32_t trail) {
    return ui.p.textWidth(label, font::label) + 24 + (lead ? 26 : 0) + (trail ? 22 : 0);
}
float chip(Ui& ui, Gui& g, UiId id, float x, float y, const std::string& label, bool selected, uint32_t lead, uint32_t trail, float h) {
    const Theme& t = ui.th; Painter& p = ui.p;
    float w = chipWidth(ui, label, lead, trail); Rect r{x, y, w, h};
    g.region(id, r, R_CLICK);
    if (selected) p.fillRR(r, 8, t.primaryContainer); else p.strokeRR(r, 8, 1, t.outlineVar, t.surface);
    tint(ui, g, id, r, 8, t.onSurface);
    Color fg = selected ? t.onPrimaryContainer : t.onSurface;
    float cx = x + 12;
    if (lead) { p.icon(lead, cx + 9, y + h / 2, 18, selected ? t.onPrimaryContainer : t.onSurfaceVar); cx += 26; }
    p.text(cx, y + (h - p.lineHeight(font::label)) / 2, label, font::label, fg); cx += p.textWidth(label, font::label);
    if (trail) p.icon(trail, cx + 11, y + h / 2, 16, fg);
    return w;
}

void avatarLetter(Ui& ui, float cx, float cy, float r, const std::string& letter, Color c) {
    ui.p.circle(cx, cy, r, c);
    Font f{Face::Medium, r * 0.9f};
    ui.p.textCenter(cx, cy - ui.p.lineHeight(f) / 2, letter, f, hex(0xFFFFFF));
}
void avatar(Ui& ui, float cx, float cy, float r, const Person& who, bool checked) {
    if (checked) { ui.p.circle(cx, cy, r, ui.th.primary); ui.p.icon(icon::check, cx, cy, r * 1.1f, ui.th.onPrimary); return; }
    avatarLetter(ui, cx, cy, r, upperGlyph(firstGlyph(who.display())), avatarColor(who.email.empty() ? who.name : who.email));
}

float labelPill(Ui& ui, float x, float y, const std::string& text, Color color, float maxW) {
    Painter& p = ui.p; std::string s = maxW > 0 ? p.ellipsize(text, font::tiny, maxW - 12) : text;
    float w = p.textWidth(s, font::tiny) + 12, h = 18;
    p.fillRR(Rect{x, y, w, h}, 4, withAlpha(color, ui.th.dark ? 0.30f : 0.16f));
    p.text(x + 6, y + (h - p.lineHeight(font::tiny)) / 2, s, font::tiny, ui.th.dark ? mix(color, hex(0xFFFFFF), 0.45f) : mix(color, hex(0x000000), 0.35f));
    return w;
}

void checkbox(Ui& ui, float cx, float cy, bool on, float size) {
    ui.p.icon(on ? icon::check_on : icon::check_off, cx, cy, size + 2, on ? ui.th.primary : ui.th.onSurfaceVar);
}
void radio(Ui& ui, float cx, float cy, bool on) { ui.p.icon(on ? icon::radio_on : icon::radio_off, cx, cy, 22, on ? ui.th.primary : ui.th.onSurfaceVar); }

void toggle(Ui& ui, float xr, float cy, bool on) {
    const Theme& t = ui.th; Painter& p = ui.p; Rect tr{xr - 48, cy - 14, 48, 28};
    if (on) p.fillRR(tr, 14, t.primary); else p.strokeRR(tr, 14, 2, t.outline, t.surface);
    float tx = on ? tr.x + tr.w - 14 : tr.x + 14;
    p.circle(tx, cy, on ? 11 : 7, on ? t.onPrimary : t.outline);
}

void divider(Ui& ui, float x, float y, float w) { ui.p.fillRect(Rect{x, y, w, 1}, ui.th.outlineVar); }

void fab(Ui& ui, Gui& g, UiId id, float xr, float yb, uint32_t ic, const std::string& label, float expanded) {
    const Theme& t = ui.th; Painter& p = ui.p;
    float lw = p.textWidth(label, font::title), w = lerpf(56, 56 + lw + 8, expanded), h = 56;
    Rect r{xr - w, yb - h, w, h};
    g.region(id, r, R_CLICK);
    p.shadow(r, 16, 3, t.dark);
    p.fillRR(r, 16, t.primaryContainer);
    tint(ui, g, id, r, 16, t.onPrimaryContainer);
    p.icon(ic, r.x + 28, r.y + h / 2, 24, t.onPrimaryContainer);
    if (expanded > 0.05f) { p.pushClip(Rect{r.x + 48, r.y, r.w - 48, h}); p.text(r.x + 56, r.y + (h - p.lineHeight(font::title)) / 2, label, font::title, withAlpha(t.onPrimaryContainer, expanded)); p.popClip(); }
}

void spinner(Ui& ui, float cx, float cy, float r, Color c) {
    float a0 = ui.time * 5.0f, sweep = 1.6f + 1.2f * std::sin(ui.time * 3.0f);
    ui.p.arc(cx, cy, r, 2.6f, a0, a0 + sweep, c);
}

void badge(Ui& ui, float xr, float cy, int n, Color bg, Color fg) {
    std::string s = n > 99 ? "99+" : std::to_string(n); float w = std::max(20.0f, ui.p.textWidth(s, font::tiny) + 10);
    ui.p.fillRR(Rect{xr - w, cy - 9, w, 18}, 9, bg);
    ui.p.textCenter(xr - w / 2, cy - ui.p.lineHeight(font::tiny) / 2, s, font::tiny, fg);
}

void sectionHeader(Ui& ui, float x, float y, const std::string& s) { ui.p.text(x, y, s, font::label, ui.th.primary); }

float tile(Ui& ui, Gui& g, UiId id, float y, float w, uint32_t ic, const std::string& title, const std::string& sub, float x, bool clickable) {
    Painter& p = ui.p; const Theme& t = ui.th;
    float h = sub.empty() ? 56 : 72; Rect r{x, y, w, h};
    if (clickable) { g.region(id, r, R_CLICK); tint(ui, g, id, r, 0, t.onSurface); }
    float tx = x + 16;
    if (ic) { p.icon(ic, x + 40, y + h / 2, 24, t.onSurfaceVar); tx = x + 72; }
    float maxW = w - (tx - x) - 16;
    if (sub.empty()) p.text(tx, y + (h - p.lineHeight(font::bodyL)) / 2, title, font::bodyL, t.onSurface, maxW);
    else {
        p.text(tx, y + 14, title, font::bodyL, t.onSurface, maxW);
        auto lines = p.wrap(sub, font::body, maxW, 1);
        if (!lines.empty()) p.text(tx, y + 14 + p.lineHeight(font::bodyL) + 2, lines[0], font::body, t.onSurfaceVar, maxW);
    }
    return h;
}

void emptyState(Ui& ui, Rect a, uint32_t ic, const std::string& title, const std::string& sub) {
    Painter& p = ui.p; const Theme& t = ui.th; float cx = a.x + a.w / 2, cy = a.y + a.h * 0.38f;
    p.circle(cx, cy, 52, withAlpha(t.primary, 0.10f));
    p.circle(cx, cy, 36, withAlpha(t.primary, 0.14f));
    p.icon(ic, cx, cy, 40, t.primary);
    p.textCenter(cx, cy + 70, title, font::titleL, t.onSurface, a.w - 48);
    auto lines = p.wrap(sub, font::body, std::min(a.w - 48, 300.0f), 3);
    float y = cy + 70 + p.lineHeight(font::titleL) + 6;
    for (auto& l : lines) { p.textCenter(cx, y, l, font::body, t.onSurfaceVar); y += p.lineHeight(font::body) + 2; }
}

void fileTypeIcon(const std::string& mime, const std::string& name, uint32_t& ic, Color& c) {
    std::string n = lower(name);
    auto ends = [&](const char* e) { std::string s = e; return n.size() >= s.size() && n.compare(n.size() - s.size(), s.size(), s) == 0; };
    if (mime == "application/pdf" || ends(".pdf")) { ic = icon::pdf; c = hex(0xD93025); }
    else if (startsWith(mime, "image/")) { ic = icon::image; c = hex(0xA142F4); }
    else if (ends(".xlsx") || ends(".xls") || ends(".csv")) { ic = icon::table; c = hex(0x188038); }
    else if (ends(".docx") || ends(".doc")) { ic = icon::doc; c = hex(0x1A73E8); }
    else if (ends(".pptx") || ends(".ppt")) { ic = icon::slides; c = hex(0xE8710A); }
    else if (startsWith(mime, "audio/")) { ic = icon::audio; c = hex(0xC2185B); }
    else if (startsWith(mime, "video/")) { ic = icon::video; c = hex(0x00838F); }
    else { ic = icon::file; c = hex(0x5F6368); }
}

} // namespace om::wd
