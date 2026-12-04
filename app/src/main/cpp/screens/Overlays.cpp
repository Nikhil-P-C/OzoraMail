#include "screens/Overlays.h"

namespace om {

enum : uint32_t { K_SCRIM = 1, K_PANEL, K_ITEM, K_BTN, K_FIELD, K_CELL, K_NAV, K_PRESET, K_SNACK };
static const Font kDlgTitle{Face::Regular, 22};

// ================================================================ Snackbar ==============================================
void SnackbarOverlay::show(const std::string& msg, const std::string& action, std::function<void()> cb, float seconds) {
    Item it{msg, action, std::move(cb), seconds};
    if (m_cur) { m_item = it; m_age = 0; m_anim = std::max(m_anim, 0.6f); } else { m_item = it; m_cur = true; m_age = 0; m_anim = 0; }
}
void SnackbarOverlay::update(float dt) {
    m_gui.update(dt);
    if (!m_cur) return;
    m_age += dt;
    m_anim = m_age < m_item.ttl ? approach(m_anim, 1.0f, 18.0f, dt) : m_anim - dt * 5.0f;
    if (m_age >= m_item.ttl && m_anim <= 0) { m_cur = false; m_anim = 0; }
    UiEvent ev;
    while (m_gui.pop(ev)) if (ev.type == UiEvType::Click && kindOf(ev.id) == K_SNACK) { auto cb = m_item.cb; m_age = m_item.ttl; if (cb) cb(); }
}
void SnackbarOverlay::render(SDL_Renderer*) {
    m_gui.beginFrame();
    if (!m_cur || m_anim <= 0.01f) return;
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    const Color bg = th.dark ? hex(0xE6E1E5) : hex(0x322F35), fg = th.dark ? hex(0x322F35) : hex(0xF5EFF7), act = th.dark ? hex(0x5B4BDB) : hex(0xCFC8FF);
    float e = easeOutCubic(m_anim);
    float aw = m_item.action.empty() ? 0 : p.textWidth(m_item.action, font::bodyM) + 28;
    float w = std::min(ui.w - 32 - ui.safe.left - ui.safe.right, 460.0f);
    float textW = w - 32 - aw;
    auto lines = p.wrap(m_item.msg, font::body, textW, 2);
    float h = std::max(48.0f, lines.size() * p.lineHeight(font::body) + 28);
    float x = ui.wide() ? ui.safe.left + 24 : (ui.w - w) / 2, y = ui.h - ui.safe.bottom - 16 - h + (1 - e) * 30;
    Rect r{x, y, w, h};
    p.pushAlpha(e);
    p.shadow(r, 8, 4, th.dark); p.fillRR(r, 8, bg);
    float ty = y + (h - lines.size() * p.lineHeight(font::body)) / 2;
    for (auto& l : lines) { p.text(x + 16, ty, l, font::body, fg); ty += p.lineHeight(font::body); }
    if (aw > 0) {
        Rect ar{x + w - aw - 4, y + (h - 40) / 2, aw, 40};
        m_gui.region(mk(K_SNACK, 1), ar, R_CLICK);
        wd::tint(ui, m_gui, mk(K_SNACK, 1), ar, 20, fg);
        p.textCenter(ar.x + ar.w / 2, ar.y + (40 - p.lineHeight(font::bodyM)) / 2, m_item.action, font::bodyM, act);
    }
    p.popAlpha();
}
bool SnackbarOverlay::handleEvents(SDL_Event& e) {
    if (!m_cur || m_anim < 0.3f) return false;
    // swallow only a press that started on the Undo/action button; every other touch belongs to the screen underneath
    const bool handled = m_gui.handle(e);
    return handled && m_gui.pressOnRegion();
}

// ================================================================ Modal base =============================================
Modal::Modal(MailApp& a, Place pl) : app(a), gui(a.painter), m_place(pl) { Name = "modal"; }

void Modal::closeThen(std::function<void()> fn) {
    if (m_closing) return;
    m_closing = true; m_after = std::move(fn);
}
void Modal::update(float dt) {
    m_t = m_closing ? m_t - dt * 9.0f : approach(m_t, 1.0f, 22.0f, dt);
    if (m_t > 0.995f && !m_closing) m_t = 1;
    gui.update(dt);
    if (m_closing && m_t <= 0) {
        m_t = 0; app.popOverlay(); auto f = std::move(m_after); m_after = nullptr; m_closing = false; m_t = -1;
        if (f) f();
        return;
    }
    if (m_closing) return;
    UiEvent ev;
    while (gui.pop(ev)) {
        if (ev.type == UiEvType::Click && kindOf(ev.id) == K_SCRIM) { if (wantsCloseOnScrim()) closeThen(); continue; }
        onUi(ev);
        if (m_closing) break;
    }
}
bool Modal::handleEvents(SDL_Event& e) {
    if (m_t < 0) return true;
    if (fw::input::IsBackKey(e) || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) { closeThen(); return true; }
    gui.handle(e);
    return true;                                           // modal: nothing below this may see input
}
void Modal::render(SDL_Renderer*) {
    if (m_t < 0) return;
    Painter& p = app.painter; Ui& ui = app.ui; const Theme& th = ui.th;
    gui.beginFrame();
    const float e = easeOutCubic(clampf(m_t, 0, 1));
    p.fillRect(ui.screen(), scaleAlpha(th.scrim, e));
    gui.region(mk(K_SCRIM), ui.screen(), R_CLICK);

    const float availW = ui.w - ui.safe.left - ui.safe.right;
    const float w = panelWidth(availW), padB = m_place == Place::Bottom ? ui.safe.bottom : 0;
    const float ch = contentHeight(w), maxH = ui.h - ui.safe.top - ui.safe.bottom - 40;
    const float h = std::min(ch + padB, maxH);
    float x = ui.safe.left + (availW - w) / 2, y;
    if (m_place == Place::Bottom) { y = ui.h - h; y += (1 - e) * h * 0.5f; }
    else if (m_place == Place::Anchor) { x = clampf(m_ax - w, 8 + ui.safe.left, ui.w - w - 8); y = clampf(m_ay, ui.safe.top + 4, std::max(ui.safe.top + 4, ui.h - h - 8)); y += (1 - e) * -8; }
    else { y = ui.safe.top + (maxH + 40 - h) / 2; y += (1 - e) * 14; }
    m_panel = Rect{x, y, w, h};

    p.pushAlpha(m_place == Place::Bottom ? 1.0f : e);
    const Color bg = th.dark ? th.containerHigh : th.surface;
    if (m_place == Place::Bottom) {
        p.shadow(m_panel, 28, 6, th.dark);
        p.fillRR(Rect{x, y, w, h + 60}, 28, bg);
    } else { p.shadow(m_panel, cornerRadius(), 5, th.dark); p.fillRR(m_panel, cornerRadius(), bg); }
    gui.region(mk(K_PANEL), m_panel, R_BLOCK);

    const float viewH = h - padB;
    scroll.setSizes(ch, viewH);
    p.pushClip(Rect{x, y, w, viewH + (m_place == Place::Bottom ? 0 : padB)});
    if (ch > viewH + 0.5f) gui.scrollRegion(mk(K_PANEL, 1), Rect{x, y, w, viewH}, scroll); else scroll.offset = 0;
    p.push(x, y - scroll.offset);
    drawContent(Rect{0, 0, w, ch});
    p.pop();
    p.popClip();
    p.popAlpha();
}

// ================================================================ Menu =================================================
MenuModal::MenuModal(MailApp& a, std::vector<MenuItem> items, std::function<void(int)> onPick, Place pl)
    : Modal(a, pl), m_items(std::move(items)), m_pick(std::move(onPick)) {}
float MenuModal::panelWidth(float avail) {
    if (m_place == Place::Bottom) return std::min(avail, 480.0f);
    float w = 200;
    for (auto& it : m_items) w = std::max(w, app.painter.textWidth(it.label, font::bodyL) + (it.icon ? 56 : 32) + 24 + (it.trailing.empty() ? 0 : app.painter.textWidth(it.trailing, font::body) + 16));
    return std::min(w, std::min(avail - 16, 300.0f));
}
float MenuModal::contentHeight(float) { float h = 16; for (auto& it : m_items) h += it.divider ? 9 : 48; return h; }
void MenuModal::drawContent(Rect r) {
    Painter& p = app.painter; Ui& ui = app.ui; const Theme& th = ui.th; float y = 8;
    for (size_t i = 0; i < m_items.size(); ++i) {
        const MenuItem& it = m_items[i];
        if (it.divider) { wd::divider(ui, 0, y + 4, r.w); y += 9; continue; }
        Rect row{0, y, r.w, 48}; UiId id = mk(K_ITEM, (uint32_t)i);
        Color fg = !it.enabled ? withAlpha(th.onSurface, 0.38f) : it.danger ? th.error : th.onSurface;
        if (it.enabled) { gui.region(id, row, R_CLICK); wd::tint(ui, gui, id, row, 0, th.onSurface); }
        float tx = 16;
        if (it.icon) { p.icon(it.icon, 32, y + 24, 22, it.enabled ? (it.danger ? th.error : th.onSurfaceVar) : fg); tx = 56; }
        p.text(tx, y + (48 - p.lineHeight(font::bodyL)) / 2, it.label, font::bodyL, fg, r.w - tx - 16 - (it.trailing.empty() ? 0 : 60));
        if (!it.trailing.empty()) p.textRight(r.w - 16, y + (48 - p.lineHeight(font::body)) / 2, it.trailing, font::body, th.onSurfaceVar);
        if (it.check) p.icon(icon::check, r.w - 28, y + 24, 20, th.primary);
        y += 48;
    }
}
void MenuModal::onUi(const UiEvent& e) {
    if (e.type != UiEvType::Click || kindOf(e.id) != K_ITEM) return;
    int i = (int)indexOf(e.id); auto cb = m_pick; closeThen([cb, i] { if (cb) cb(i); });
}

// ================================================================ List ==================================================
ListModal::ListModal(MailApp& a, std::string title, std::vector<MenuItem> items, Mode mode, std::function<void(int)> onPick, int sel)
    : Modal(a, a.ui.wide() ? Place::Center : Place::Bottom), m_title(std::move(title)), m_items(std::move(items)), m_mode(mode), m_pick(std::move(onPick)), m_sel(sel) {
    checked.assign(m_items.size(), false);
}
float ListModal::contentHeight(float) {
    float h = (m_title.empty() ? 12 : 72) + m_items.size() * 56 + 8;
    if (m_mode == Mode::Check) h += 64;
    return h;
}
void ListModal::drawContent(Rect r) {
    Painter& p = app.painter; Ui& ui = app.ui; const Theme& th = ui.th; float y = 12;
    if (!m_title.empty()) { p.text(24, 22, m_title, kDlgTitle, th.onSurface, r.w - 48); y = 72; }
    for (size_t i = 0; i < m_items.size(); ++i) {
        const MenuItem& it = m_items[i]; Rect row{0, y, r.w, 56}; UiId id = mk(K_ITEM, (uint32_t)i);
        gui.region(id, row, R_CLICK); wd::tint(ui, gui, id, row, 0, th.onSurface);
        float tx = 24;
        if (m_mode == Mode::Radio) { wd::radio(ui, 36, y + 28, (int)i == m_sel); tx = 68; }
        else if (m_mode == Mode::Check) { wd::checkbox(ui, 36, y + 28, checked[i]); tx = 68; }
        else if (it.icon) { p.icon(it.icon, 40, y + 28, 24, it.danger ? th.error : th.onSurfaceVar); tx = 72; }
        p.text(tx, y + (56 - p.lineHeight(font::bodyL)) / 2, it.label, font::bodyL, it.danger ? th.error : th.onSurface, r.w - tx - 24 - (it.trailing.empty() ? 0 : 100));
        if (!it.trailing.empty()) p.textRight(r.w - 24, y + (56 - p.lineHeight(font::body)) / 2, it.trailing, font::body, th.onSurfaceVar);
        y += 56;
    }
    if (m_mode == Mode::Check) {
        y += 8;
        float x = r.w - 16;
        float aw = wd::buttonWidth(ui, "Apply"); x -= aw; wd::button(ui, gui, mk(K_BTN, 1), Rect{x, y, aw, 40}, "Apply", wd::BtnStyle::Text);
        float cw = wd::buttonWidth(ui, "Cancel"); x -= cw + 4; wd::button(ui, gui, mk(K_BTN, 2), Rect{x, y, cw, 40}, "Cancel", wd::BtnStyle::Text);
        if (onCreate) { wd::button(ui, gui, mk(K_BTN, 3), Rect{12, y, 0, 40}, "Create new", wd::BtnStyle::Text, icon::add); }
    }
}
void ListModal::onUi(const UiEvent& e) {
    if (e.type != UiEvType::Click) return;
    if (kindOf(e.id) == K_ITEM) {
        int i = (int)indexOf(e.id);
        if (m_mode == Mode::Check) { checked[i] = !checked[i]; return; }
        auto cb = m_pick; closeThen([cb, i] { if (cb) cb(i); });
    } else if (kindOf(e.id) == K_BTN) {
        if (indexOf(e.id) == 1) { auto cb = onApply; auto st = checked; closeThen([cb, st] { if (cb) cb(st); }); }
        else if (indexOf(e.id) == 2) closeThen();
        else if (indexOf(e.id) == 3) { auto cb = onCreate; closeThen([cb] { if (cb) cb(); }); }
    }
}

// ================================================================ Alert =================================================
AlertModal::AlertModal(MailApp& a, std::string t, std::string m, std::string pos, std::function<void()> onPos, std::string neg, bool danger)
    : Modal(a, Place::Center), m_title(std::move(t)), m_msg(std::move(m)), m_pos(std::move(pos)), m_neg(std::move(neg)), m_onPos(std::move(onPos)), m_danger(danger) {}
float AlertModal::contentHeight(float w) {
    m_lines = app.painter.wrap(m_msg, font::bodyL, w - 48);
    return 24 + app.painter.lineHeight(kDlgTitle) + 16 + m_lines.size() * app.painter.lineHeight(font::bodyL) + 24 + 40 + 16;
}
void AlertModal::drawContent(Rect r) {
    Painter& p = app.painter; Ui& ui = app.ui; const Theme& th = ui.th; float y = 24;
    p.text(24, y, m_title, kDlgTitle, th.onSurface, r.w - 48); y += p.lineHeight(kDlgTitle) + 16;
    for (auto& l : m_lines) { p.text(24, y, l, font::bodyL, th.onSurfaceVar); y += p.lineHeight(font::bodyL); }
    y += 24;
    float x = r.w - 16, pw = wd::buttonWidth(ui, m_pos); x -= pw;
    wd::button(ui, gui, mk(K_BTN, 1), Rect{x, y, pw, 40}, m_pos, m_danger ? wd::BtnStyle::Danger : wd::BtnStyle::Filled);
    if (!m_neg.empty()) { float nw = wd::buttonWidth(ui, m_neg); x -= nw + 8; wd::button(ui, gui, mk(K_BTN, 2), Rect{x, y, nw, 40}, m_neg, wd::BtnStyle::Text); }
}
void AlertModal::onUi(const UiEvent& e) {
    if (e.type != UiEvType::Click || kindOf(e.id) != K_BTN) return;
    if (indexOf(e.id) == 1) { auto cb = m_onPos; closeThen([cb] { if (cb) cb(); }); } else closeThen();
}

// ================================================================ Prompt ================================================
PromptModal::PromptModal(MailApp& a, std::string title, std::string hint, std::string initial, std::string pos, std::function<void(const std::string&)> submit, bool multi)
    : Modal(a, Place::Center), m_title(std::move(title)), m_pos(std::move(pos)), m_submit(std::move(submit)), m_multi(multi) {
    m_edit.hint = hint; m_edit.setText(initial); m_edit.multiline = multi;
    m_edit.onSubmit = [this] { auto cb = m_submit; std::string v = trim(m_edit.text()); if (v.empty() && !m_multi) return; gui.setFocus(nullptr); closeThen([cb, v] { if (cb) cb(v); }); };
}
float PromptModal::contentHeight(float w) {
    float field = m_multi ? std::max(96.0f, m_edit.contentHeight(app.painter, w - 80) + 32) : 56;
    return 24 + app.painter.lineHeight(kDlgTitle) + 16 + field + 24 + 40 + 16;
}
void PromptModal::drawContent(Rect r) {
    Painter& p = app.painter; Ui& ui = app.ui; const Theme& th = ui.th; float y = 24;
    p.text(24, y, m_title, kDlgTitle, th.onSurface, r.w - 48); y += p.lineHeight(kDlgTitle) + 16;
    float fh = m_multi ? std::max(96.0f, m_edit.contentHeight(p, r.w - 80) + 32) : 56;
    Rect box{24, y, r.w - 48, fh};
    p.strokeRR(box, 8, m_edit.focused() ? 2 : 1, m_edit.focused() ? th.primary : th.outline, th.dark ? th.containerHigh : th.surface);
    m_edit.draw(p, gui, mk(K_FIELD), Rect{box.x + 16, box.y + (m_multi ? 16 : (fh - p.lineHeight(m_edit.font)) / 2), box.w - 32, m_multi ? fh - 32 : p.lineHeight(m_edit.font)}, th, th.onSurface, m_first);
    m_first = false;
    y += fh + 24;
    float x = r.w - 16, pw = wd::buttonWidth(ui, m_pos); x -= pw;
    wd::button(ui, gui, mk(K_BTN, 1), Rect{x, y, pw, 40}, m_pos, wd::BtnStyle::Filled);
    float nw = wd::buttonWidth(ui, "Cancel"); x -= nw + 8; wd::button(ui, gui, mk(K_BTN, 2), Rect{x, y, nw, 40}, "Cancel", wd::BtnStyle::Text);
}
void PromptModal::onUi(const UiEvent& e) {
    if (e.type != UiEvType::Click || kindOf(e.id) != K_BTN) return;
    if (indexOf(e.id) == 1) { auto cb = m_submit; std::string v = trim(m_edit.text()); if (v.empty() && !m_multi) return; gui.setFocus(nullptr); closeThen([cb, v] { if (cb) cb(v); }); }
    else { gui.setFocus(nullptr); closeThen(); }
}

// ================================================================ Date & time ===========================================
DateTimeModal::DateTimeModal(MailApp& a, std::string title, time::Epoch initial, std::function<void(time::Epoch)> pick)
    : Modal(a, Place::Center), m_title(std::move(title)), m_pick(std::move(pick)) {
    time::DateTime d = time::local(initial);
    m_vy = m_sy = d.y; m_vm = m_sm = d.m; m_sd = d.d; m_minutes = d.hh * 60 + (d.mm / 15) * 15;
}
void DateTimeModal::drawContent(Rect r) {
    Painter& p = app.painter; Ui& ui = app.ui; const Theme& th = ui.th;
    p.text(24, 20, m_title, kDlgTitle, th.onSurface, r.w - 48);
    float y = 64;
    char hdr[48]; std::snprintf(hdr, sizeof hdr, "%s %d", time::monthName(m_vm, false), m_vy);
    p.text(24, y + 8, hdr, font::title, th.onSurface);
    wd::iconButton(ui, gui, mk(K_NAV, 1), r.w - 72, y + 20, icon::chevron_left, th.onSurfaceVar);
    wd::iconButton(ui, gui, mk(K_NAV, 2), r.w - 32, y + 20, icon::chevron_right, th.onSurfaceVar);
    y += 44;
    const float cell = (r.w - 24) / 7.0f;
    static const char* wk = "SMTWTFS";
    for (int i = 0; i < 7; ++i) p.textCenter(12 + cell * (i + 0.5f), y + 8, std::string(1, wk[i]), font::caption, th.onSurfaceVar);
    y += 32;
    const int first = time::weekdayOf(m_vy, m_vm, 1), dim = time::daysInMonth(m_vy, m_vm);
    const time::Epoch today = time::startOfDay(ui.now);
    for (int d = 1; d <= dim; ++d) {
        int idx = first + d - 1, row = idx / 7, col = idx % 7;
        float cx = 12 + cell * (col + 0.5f), cy = y + row * 40 + 20;
        bool past = time::fromLocal(m_vy, m_vm, d, 23, 59) < today, sel = (m_vy == m_sy && m_vm == m_sm && d == m_sd), isToday = time::sameDay(time::fromLocal(m_vy, m_vm, d, 12), ui.now);
        UiId id = mk(K_CELL, (uint32_t)d);
        if (!past) gui.region(id, Rect{cx - cell / 2, cy - 20, cell, 40}, R_CLICK);
        if (sel) p.circle(cx, cy, 18, th.primary);
        else if (isToday) p.strokeRR(Rect{cx - 18, cy - 18, 36, 36}, 18, 1, th.primary, th.dark ? th.containerHigh : th.surface);
        else wd::tint(ui, gui, id, Rect{cx - 18, cy - 18, 36, 36}, 18, th.onSurface);
        p.textCenter(cx, cy - p.lineHeight(font::body) / 2, std::to_string(d), font::body, sel ? th.onPrimary : past ? withAlpha(th.onSurface, 0.38f) : th.onSurface);
    }
    y += 6 * 40 + 8;
    // time stepper
    int h12 = (m_minutes / 60) % 12; if (h12 == 0) h12 = 12;
    char tb[24]; std::snprintf(tb, sizeof tb, "%d:%02d %s", h12, m_minutes % 60, m_minutes < 720 ? "AM" : "PM");
    wd::iconButton(ui, gui, mk(K_NAV, 3), 44, y + 28, icon::chevron_left, th.onSurfaceVar);
    wd::iconButton(ui, gui, mk(K_NAV, 4), r.w - 44, y + 28, icon::chevron_right, th.onSurfaceVar);
    p.icon(icon::time, r.w / 2 - 66, y + 28, 20, th.onSurfaceVar);
    p.textCenter(r.w / 2 + 12, y + 28 - p.lineHeight(font::titleL) / 2, tb, font::titleL, th.onSurface);
    y += 56;
    float x = r.w - 16, sw = wd::buttonWidth(ui, "Save"); x -= sw;
    wd::button(ui, gui, mk(K_BTN, 1), Rect{x, y, sw, 40}, "Save", wd::BtnStyle::Filled);
    float cw = wd::buttonWidth(ui, "Cancel"); x -= cw + 8; wd::button(ui, gui, mk(K_BTN, 2), Rect{x, y, cw, 40}, "Cancel", wd::BtnStyle::Text);
}
void DateTimeModal::onUi(const UiEvent& e) {
    if (e.type != UiEvType::Click) return;
    const uint32_t k = kindOf(e.id), i = indexOf(e.id);
    if (k == K_CELL) { m_sy = m_vy; m_sm = m_vm; m_sd = (int)i; }
    else if (k == K_NAV) {
        if (i == 1) { if (--m_vm < 1) { m_vm = 12; --m_vy; } } else if (i == 2) { if (++m_vm > 12) { m_vm = 1; ++m_vy; } }
        else if (i == 3) m_minutes = (m_minutes + 1440 - 15) % 1440; else if (i == 4) m_minutes = (m_minutes + 15) % 1440;
    } else if (k == K_BTN) {
        if (i == 1) {
            time::Epoch t = time::fromLocal(m_sy, m_sm, m_sd, m_minutes / 60, m_minutes % 60);
            if (t <= app.ui.now) { app.snack("Pick a time in the future"); return; }
            auto cb = m_pick; closeThen([cb, t] { if (cb) cb(t); });
        } else closeThen();
    }
}

// ================================================================ flows =================================================
std::vector<std::pair<std::string, time::Epoch>> snoozePresets(time::Epoch now) {
    std::vector<std::pair<std::string, time::Epoch>> out; time::DateTime d = time::local(now);
    if (d.hh < 16) out.push_back({"Later today", time::fromLocal(d.y, d.m, d.d, 18, 0)});
    out.push_back({"Tomorrow", time::fromLocal(d.y, d.m, d.d + 1, 8, 0)});
    int toSat = (6 - d.wday + 7) % 7; if (toSat == 0) toSat = 7;
    out.push_back({"This weekend", time::fromLocal(d.y, d.m, d.d + toSat, 8, 0)});
    int toMon = (1 - d.wday + 7) % 7; if (toMon == 0) toMon = 7;
    out.push_back({"Next week", time::fromLocal(d.y, d.m, d.d + toMon, 8, 0)});
    return out;
}

void showSnoozeMenu(MailApp& app, const std::vector<Id>& ids, std::function<void()> after) {
    auto presets = snoozePresets(app.ui.now);
    std::vector<MenuItem> items;
    for (auto& pr : presets) { MenuItem it; it.icon = icon::schedule; it.label = pr.first; it.trailing = time::clock12(pr.second); items.push_back(it); }
    MenuItem pick; pick.icon = icon::calendar; pick.label = "Pick date & time"; items.push_back(pick);
    auto m = std::make_unique<ListModal>(app, "Snooze until...", items, ListModal::Mode::Actions, [&app, ids, presets, after](int i) {
        auto doSnooze = [&app, ids, after](time::Epoch t) {
            app.act(ids, "Snoozed until " + time::snoozeLabel(t, app.ui.now), [ids, t](MailBackend& b) { b.snooze(ids, t); });
            if (after) after();
        };
        if (i < (int)presets.size()) doSnooze(presets[i].second);
        else app.showModal(std::make_unique<DateTimeModal>(app, "Pick date & time", time::addDays(app.ui.now, 1), doSnooze));
    });
    app.showModal(std::move(m));
}

void showScheduleMenu(MailApp& app, std::function<void(time::Epoch)> onPick) {
    time::DateTime d = time::local(app.ui.now);
    int toMon = (1 - d.wday + 7) % 7; if (toMon == 0) toMon = 7;
    std::vector<std::pair<std::string, time::Epoch>> pr = {{"Tomorrow morning", time::fromLocal(d.y, d.m, d.d + 1, 8, 0)}, {"Tomorrow afternoon", time::fromLocal(d.y, d.m, d.d + 1, 13, 0)},
                                                         {"Monday morning", time::fromLocal(d.y, d.m, d.d + toMon, 8, 0)}};
    std::vector<MenuItem> items;
    for (auto& x : pr) { MenuItem it; it.icon = icon::schedule; it.label = x.first; it.trailing = time::snoozeLabel(x.second, app.ui.now); items.push_back(it); }
    MenuItem pick; pick.icon = icon::calendar; pick.label = "Pick date & time"; items.push_back(pick);
    app.showModal(std::make_unique<ListModal>(app, "Schedule send", items, ListModal::Mode::Actions, [&app, pr, onPick](int i) {
        if (i < (int)pr.size()) onPick(pr[i].second);
        else app.showModal(std::make_unique<DateTimeModal>(app, "Schedule send", time::addDays(app.ui.now, 1), onPick));
    }));
}

void showLabelPicker(MailApp& app, const std::vector<Id>& ids, std::function<void()> after) {
    std::vector<Label> labs; for (auto& l : app.backend->labels()) if (!l.system) labs.push_back(l);
    auto snaps = app.backend->snapshot(ids);
    std::vector<MenuItem> items; std::vector<bool> initial;
    for (auto& l : labs) {
        MenuItem it; it.label = l.name; items.push_back(it);
        bool all = !snaps.empty(); for (auto& s : snaps) if (!s.labels.count(l.id)) all = false;
        initial.push_back(all);
    }
    auto m = std::make_unique<ListModal>(app, "Label as", items, ListModal::Mode::Check, nullptr);
    m->checked = initial;
    m->onApply = [&app, ids, labs, initial, after](const std::vector<bool>& now) {
        std::vector<Id> add, rem;
        for (size_t i = 0; i < labs.size(); ++i) { if (now[i] && !initial[i]) add.push_back(labs[i].id); if (!now[i] && initial[i]) rem.push_back(labs[i].id); }
        if (add.empty() && rem.empty()) return;
        app.act(ids, "Labels updated", [ids, add, rem](MailBackend& b) { b.applyLabels(ids, add, rem); });
        if (after) after();
    };
    m->onCreate = [&app, ids, after] {
        app.showModal(std::make_unique<PromptModal>(app, "New label", "Label name", "", "Create", [&app, ids, after](const std::string& name) {
            static const uint32_t pal[] = {0x4285F4, 0x0F9D58, 0xF4B400, 0xE91E63, 0x9C27B0, 0x00ACC1, 0xFF7043};
            Id lid = app.backend->createLabel(name, hex(pal[fnv1a(name) % 7]));
            app.backend->applyLabels(ids, {lid}, {});
            app.snack("Label \"" + name + "\" created and applied");
            if (after) after();
        }));
    };
    app.showModal(std::move(m));
}

void showMovePicker(MailApp& app, const std::vector<Id>& ids, std::function<void()> after) {
    std::vector<Label> targets; std::vector<MenuItem> items;
    auto add = [&](const Label& l, uint32_t ic) { targets.push_back(l); MenuItem it; it.icon = ic; it.label = l.name; items.push_back(it); };
    for (auto& l : app.backend->labels()) {
        if (l.id == sys::INBOX) add(l, icon::inbox); else if (l.id == sys::SPAM) add(l, icon::report); else if (l.id == sys::TRASH) add(l, icon::trash);
        else if (!l.system) add(l, icon::label);
    }
    app.showModal(std::make_unique<ListModal>(app, "Move to", items, ListModal::Mode::Actions, [&app, ids, targets, after](int i) {
        const Label t = targets[i];
        app.act(ids, "Conversation moved to " + t.name, [ids, t](MailBackend& b) {
            if (t.id == sys::INBOX) b.moveToInbox(ids); else if (t.id == sys::SPAM) b.markSpam(ids); else if (t.id == sys::TRASH) b.trash(ids); else b.moveToLabel(ids, t.id);
        });
        if (after) after();
    }));
}

void showAccountSwitcher(MailApp& app, float right, float top) {
    auto accs = app.backend->accounts(); std::vector<MenuItem> items;
    for (size_t i = 0; i < accs.size(); ++i) { MenuItem it; it.icon = icon::account; it.label = accs[i].email; it.check = (int)i == app.backend->currentAccount(); items.push_back(it); }
    MenuItem set; set.divider = true; items.push_back(set);
    MenuItem st; st.icon = icon::settings; st.label = "Manage settings"; items.push_back(st);
    auto m = std::make_unique<MenuModal>(app, items, [&app, n = accs.size()](int i) { if (i < (int)n) app.backend->switchAccount(i); else app.openSettings(); });
    m->anchor(right, top);
    app.showModal(std::move(m));
}

} // namespace om
