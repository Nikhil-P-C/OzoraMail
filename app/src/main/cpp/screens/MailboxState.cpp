#include "screens/MailboxState.h"
#include "screens/ThreadState.h"
#include "fw/input/Pointer.h"

namespace om {

enum : uint32_t { K_SCOPE = 1, K_TAB, K_ROW, K_ACT, K_COMPOSE, K_ACCOUNTS, K_REFRESH };
static constexpr float ROW_H = 80, ROW_GAP = 8, BAR_H = 80;
static const Folder TABS[4] = {Folder::Inbox, Folder::Archive, Folder::Spam, Folder::Sent};

static const char* actionLabel(Folder f, int which) {
    static const char* L[4][2] = {{"ARCHIVE", "SPAM"}, {"INBOX", "SPAM"}, {"NOT SPAM", "DELETE"}, {"", ""}};
    return L[(int)f][which];
}

MailboxState::MailboxState(MailApp& a) : Screen(a) { Name = "mailbox"; reload(); }

int MailboxState::scopeIndex() const {
    for (size_t i = 0; i < m_groups.size(); ++i) if (m_groups[i].id == app.scope) return (int)i + 1;
    return 0;
}

void MailboxState::reload() {
    m_rev = app.backend->revision();
    m_groups = app.backend->groups();
    if (scopeIndex() == 0) app.scope = PERSONAL;                 // the group vanished: fall back to personal
    m_rows = app.backend->list(app.scope, app.folder);
    m_focus = clampi(m_focus, 0, std::max(0, (int)m_rows.size() - 1));
    if (m_longRow >= (int)m_rows.size()) m_longRow = -1;
}

void MailboxState::setScope(int index) {
    const int n = (int)m_groups.size() + 1;
    index = (index % n + n) % n;
    app.scope = index == 0 ? PERSONAL : m_groups[index - 1].id;
    m_focus = 0; m_longRow = -1; m_scroll.scrollTo(0, false); reload();
}
void MailboxState::setFolder(Folder f) {
    if (f == app.folder) return;
    app.folder = f; m_focus = 0; m_longRow = -1; m_scroll.scrollTo(0, false); reload();
}
void MailboxState::open(int row) {
    if (row >= 0 && row < (int)m_rows.size()) app.openThread(m_rows[row].id, app.folder);
}
void MailboxState::step(int dir) {
    if (m_rows.empty()) return;
    m_kb = true; m_longRow = -1;
    m_focus = clampi(m_focus + dir, 0, (int)m_rows.size() - 1);
    m_scroll.ensureVisible(m_focus * (ROW_H + ROW_GAP), m_focus * (ROW_H + ROW_GAP) + ROW_H, 6);
}

void MailboxState::act(int which, int row) {
    if (row < 0 || row >= (int)m_rows.size() || app.folder == Folder::Sent) return;
    const std::vector<Id> ids{m_rows[row].id};
    const Folder f = app.folder;
    m_longRow = -1;
    if (f == Folder::Spam && which == 1) {                        // delete forever: press twice
        if (m_armed == ids[0] && m_armLeft > 0) { app.backend->deleteForever(ids); m_armed.clear(); app.toast("DELETED"); }
        else { m_armed = ids[0]; m_armLeft = 2.5f; }
        return;
    }
    if (which == 1) app.move(ids, "MARKED AS SPAM", [&](MailBackend& b) { b.markSpam(ids); });
    else if (f == Folder::Inbox) app.move(ids, "ARCHIVED", [&](MailBackend& b) { b.archive(ids); });
    else app.move(ids, "MOVED TO INBOX", [&](MailBackend& b) { b.moveToInbox(ids); });
}

// ---- input --------------------------------------------------------------------------------------------------------
bool MailboxState::handle(SDL_Event& e) {
    if (e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_FINGER_DOWN) m_kb = false;
    if (fw::input::IsPointerDown(e)) {                                              // pull-to-refresh: drag down 90 dp while at the top
        float x, y; gui.toDp(e, x, y); m_pullY0 = y;
        m_pull = m_scroll.offset < 2 && !(e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button != SDL_BUTTON_LEFT);
    } else if (m_pull && fw::input::IsPointerMotion(e)) {
        float x, y; gui.toDp(e, x, y);
        if (y - m_pullY0 > 90) { m_pull = false; app.refresh(false, true); }
    } else if (fw::input::IsPointerUp(e)) m_pull = false;
    if (e.type == SDL_EVENT_KEY_DOWN) {
        const bool shift = (e.key.mod & SDL_KMOD_SHIFT) != 0;
        switch (e.key.key) {
            case SDLK_DOWN: step(1); return true;
            case SDLK_UP: step(-1); return true;
            case SDLK_LEFT: if (!e.key.repeat) for (int i = 1; i < 4; ++i) if (TABS[i] == app.folder) { setFolder(TABS[i - 1]); break; } return true;
            case SDLK_RIGHT: if (!e.key.repeat) for (int i = 0; i < 3; ++i) if (TABS[i] == app.folder) { setFolder(TABS[i + 1]); break; } return true;
            case SDLK_TAB: if (!e.key.repeat) setScope(scopeIndex() + (shift ? -1 : 1)); return true;
            case SDLK_RETURN: case SDLK_KP_ENTER: if (!e.key.repeat) { m_kb = true; open(m_focus); } return true;
            case SDLK_A: if (!e.key.repeat) act(0, m_focus); return true;
            case SDLK_S: if (!e.key.repeat) act(1, m_focus); return true;
            case SDLK_C: if (!e.key.repeat && !ctrl(e)) app.compose(Draft{}); return true;
            case SDLK_R: case SDLK_F5: if (!e.key.repeat) app.refresh(false, true); return true;
            case SDLK_ESCAPE: case SDLK_AC_BACK: app.back(); return true;
            default: return false;
        }
    }
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        switch (e.gbutton.button) {
            case SDL_GAMEPAD_BUTTON_DPAD_DOWN: step(1); return true;
            case SDL_GAMEPAD_BUTTON_DPAD_UP: step(-1); return true;
            case SDL_GAMEPAD_BUTTON_DPAD_LEFT: for (int i = 1; i < 4; ++i) if (TABS[i] == app.folder) { setFolder(TABS[i - 1]); break; } return true;
            case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: for (int i = 0; i < 3; ++i) if (TABS[i] == app.folder) { setFolder(TABS[i + 1]); break; } return true;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: setScope(scopeIndex() - 1); return true;
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: setScope(scopeIndex() + 1); return true;
            case SDL_GAMEPAD_BUTTON_SOUTH: m_kb = true; open(m_focus); return true;
            case SDL_GAMEPAD_BUTTON_WEST: act(0, m_focus); return true;
            case SDL_GAMEPAD_BUTTON_NORTH: act(1, m_focus); return true;
            case SDL_GAMEPAD_BUTTON_START: app.compose(Draft{}); return true;
            default: return false;
        }
    }
    return gui.handle(e);
}

void MailboxState::tick(float dt) {
    m_scroll.update(dt);
    if (m_armLeft > 0 && (m_armLeft -= dt) <= 0) m_armed.clear();
    if (app.backend->revision() != m_rev) reload();
    UiEvent ev;
    while (gui.pop(ev)) {
        const uint32_t i = indexOf(ev.id);
        switch (kindOf(ev.id)) {
            case K_SCOPE: if (ev.type == UiEvType::Click) { if (i > m_groups.size()) app.addGroup(); else setScope((int)i); } break;
            case K_REFRESH: if (ev.type == UiEvType::Click) app.refresh(false, true); break;
            case K_ACCOUNTS: if (ev.type == UiEvType::Click) app.openAccounts(); break;
            case K_TAB: if (ev.type == UiEvType::Click) setFolder(TABS[i]); break;
            case K_ROW:
                if (ev.type == UiEvType::Click) { m_focus = (int)i; open((int)i); }
                else { m_longRow = (int)i; m_focus = (int)i; }                     // long-press on touch: reveal the row's actions
                break;
            case K_ACT: if (ev.type == UiEvType::Click) act((int)(i & 1), (int)(i >> 1)); break;
            case K_COMPOSE: if (ev.type == UiEvType::Click) app.compose(Draft{}); break;
        }
    }
}

// ---- drawing ------------------------------------------------------------------------------------------------------
void MailboxState::drawRow(Painter& p, Rect r, int i) {
    const Look& L = app.look; const ThreadSummary& t = m_rows[i];
    const UiId id = mk(K_ROW, i), a0 = mk(K_ACT, i * 2), a1 = mk(K_ACT, i * 2 + 1);
    gui.region(id, r, R_CLICK | R_LONG);
    const bool hov = gui.hovered(id) || gui.hovered(a0) || gui.hovered(a1);
    const bool lit = hov || gui.pressed(id) || (m_kb && m_focus == i) || m_longRow == i;
    const float pad = 14;

    if (lit) p.glow(Rect{r.x - 30, r.y - 26, r.w + 60, r.h + 52}, L.core, 0.22f + 0.1f * L.pulse);
    L.panel(p, r, lit ? 0.85f : 0.25f, lit ? 0.75f : 0.6f);
    if (lit) p.fillRect(r, L.C(0.14f));
    L.bullet(p, r.x + 20, r.y + 24, t.unread);

    const float tx = r.x + 38, right = r.x + r.w - pad;
    const std::string when = time::listTime(t.date, time::now());
    const float whenW = p.textWidth(when, font::small);
    p.text(right - whenW, r.y + 12, when, font::small, L.D(1));
    float limit = right - whenW - 10;
    if (t.hasAttachment) { const float w = p.spacedWidth("FILE", font::tiny, 0.15f); p.spaced(limit - w, r.y + 14, "FILE", font::tiny, L.hot, 0.15f); limit -= w + 10; }

    std::string who = (t.count > 1 || t.folder == Folder::Sent) ? t.senders : t.lastFrom.display();
    p.shadowText(tx, r.y + 9, who, font::row, t.unread ? L.accent : L.A(0.72f), limit - tx);
    p.shadowText(tx, r.y + 33, t.subject, font::small, t.unread ? L.A(0.95f) : L.A(0.6f), right - tx);

    // actions: shown on the focused / hovered / long-pressed row
    float snipRight = right;
    if (lit && app.folder != Folder::Sent && (gui.mouseSeen() || m_longRow == i || m_kb)) {
        const Font f = font::tiny; const float h = 22, y = r.y + r.h - h - 9;
        std::string l1 = actionLabel(app.folder, 0);
        std::string l2 = actionLabel(app.folder, 1);
        if (app.folder == Folder::Spam && m_armed == t.id && m_armLeft > 0) l2 = "SURE?";
        const float w2 = p.spacedWidth(l2, f, 0.15f) + 20, w1 = p.spacedWidth(l1, f, 0.15f) + 20;
        const Rect b2{right - w2, y, w2, h}, b1{b2.x - 8 - w1, y, w1, h};
        gui.region(a0, b1); gui.region(a1, b2);
        auto small = [&](Rect b, const std::string& s, UiId bid, bool warn) {
            const bool h2 = gui.hovered(bid) || gui.pressed(bid);
            p.fillRect(b, h2 ? L.C(0.3f) : Color{0, 0, 0, 150});
            p.strokeRect(b, warn ? withAlpha(L.warn, h2 ? 1.0f : 0.7f) : (h2 ? L.A(1) : L.A(0.5f)));
            p.spacedCenter(b.x + b.w / 2, b.y + (b.h - p.lineHeight(f)) / 2, s, f, warn ? L.warn : L.accent, 0.15f);
        };
        small(b1, l1, a0, false); small(b2, l2, a1, true);
        snipRight = b1.x - 12;
    }
    p.text(tx, r.y + 54, t.snippet, font::textS, L.A(0.5f), snipRight - tx);
}

void MailboxState::draw(Painter& p) {
    const Look& L = app.look; const View& v = app.view;
    const float cx = v.colX() + v.colW() / 2, colX = v.colX(), colW = v.colW();
    float y = v.safeT + 14;

    // ---- title ----
    const Font tf = p.spacedWidth("OZORA MAIL", font::huge, 0.3f) < colW ? font::huge : font::title;
    L.title(p, cx, y, "OZORA MAIL", tf);
    y += p.lineHeight(tf) + 14;

    {   // REFRESH: look for new mail now (also: pull the list down, press R, or just come back to the app)
        const Font f = font::tiny; const std::string t = "REFRESH"; const float w = p.spacedWidth("REFRESH", f, 0.18f) + 20, h = p.lineHeight(f) + 14;
        const Rect b{colX, v.safeT + 6, w, h}; const UiId id = mk(K_REFRESH); gui.region(id, b);
        const bool hot = gui.hovered(id) || gui.pressed(id);
        p.strokeRect(b, hot ? L.A(1) : L.A(0.45f)); p.spacedCenter(b.x + w / 2, b.y + 7, t, f, hot ? L.hot : L.accent, 0.18f);
    }
    {   // ACCOUNTS: switch account, add or remove groups
        const Font f = font::tiny; const std::string t = "ACCOUNTS"; const float w = p.spacedWidth(t, f, 0.18f) + 20, h = p.lineHeight(f) + 14;
        const Rect b{colX + colW - w, v.safeT + 6, w, h}; const UiId id = mk(K_ACCOUNTS); gui.region(id, b);
        const bool hot = gui.hovered(id) || gui.pressed(id);
        p.strokeRect(b, hot ? L.A(1) : L.A(0.45f)); p.spacedCenter(b.x + w / 2, b.y + 7, t, f, hot ? L.hot : L.accent, 0.18f);
    }

    // ---- mailbox strip: PERSONAL + one entry per group ----
    {
        std::vector<std::string> names{"PERSONAL"}; std::vector<Id> ids{PERSONAL};
        for (const Group& g : m_groups) { names.push_back(g.name); ids.push_back(g.id); }
        names.push_back("+"); ids.push_back("\x01");                        // add a group mailbox
        const Font f = font::label; const float em = 0.16f;
        float gap = 28, total = 0;
        auto measure = [&] { total = 0; for (auto& n : names) total += p.spacedWidth(n, f, em); total += gap * (names.size() - 1); };
        measure(); if (total > colW) { gap = 16; measure(); }
        float x = total <= colW ? cx - total / 2 : colX;
        const int active = scopeIndex(); const float lh = p.lineHeight(f);
        for (size_t i = 0; i < names.size(); ++i) {
            const float w = p.spacedWidth(names[i], f, em);
            const Rect hit{x - gap / 2, y - 4, w + gap, lh + 14};
            gui.region(mk(K_SCOPE, (uint32_t)i), hit);
            const bool on = (int)i == active && ids[i] != "\x01", hov = gui.hovered(mk(K_SCOPE, (uint32_t)i));
            if (on) {
                p.glow(Rect{x - 50, y - 18, w + 100, lh + 40}, L.core, 0.3f + 0.1f * L.pulse);
                p.shadowSpaced(x, y, names[i], f, L.accent, em);
                p.hfade(Rect{x - 10, y + lh + 5, (w + 20) / 2, 2}, L.A(0), L.A(0.9f));
                p.hfade(Rect{x + w / 2, y + lh + 5, (w + 20) / 2, 2}, L.A(0.9f), L.A(0));
            } else p.shadowSpaced(x, y, names[i], f, hov ? L.A(0.85f) : L.D(1), em);
            if (ids[i] != "\x01" && app.backend->unread(ids[i], Folder::Inbox) > 0) {            // something unread waits in that mailbox
                p.glow(Rect{x + w + 1, y - 7, 18, 18}, L.core, 0.6f);
                p.diamond(x + w + 8, y + 2, 3, L.A(1));
            }
            x += w + gap;
        }
        y += lh + 16;
    }

    // ---- info line ----
    {
        std::string info;
        const int si = scopeIndex();
        if (si == 0) info = "PERSONAL  -  " + app.backend->addressOf(PERSONAL);
        else { info = "GROUP  -  " + m_groups[si - 1].address; if (m_groups[si - 1].members > 0) info += "  -  " + std::to_string(m_groups[si - 1].members) + " MEMBERS"; }
        const std::string st = app.backend->status(); if (!st.empty()) info += "  -  " + st;
        p.spacedCenter(cx, y, p.ellipsize(info, font::tiny, colW), font::tiny, L.D(1), 0.14f);
        y += p.lineHeight(font::tiny) + 14;
    }

    // ---- folder tabs ----
    {
        const float cell = std::min(colW / 4, 120.0f), x0 = cx - cell * 2.0f;
        const float lh = p.lineHeight(font::row);
        for (int i = 0; i < 4; ++i) {
            const Folder f = TABS[i]; const bool on = f == app.folder;
            const UiId id = mk(K_TAB, i); const Rect cellR{x0 + i * cell, y - 6, cell, lh + 22};
            gui.region(id, cellR);
            const std::string label = folderName(f);
            const int n = (f == Folder::Archive || f == Folder::Sent) ? 0 : app.backend->unread(app.scope, f);
            const Font fn = on ? Font{Face::Pixel, 18} : font::row;
            const float w = p.spacedWidth(label, fn, 0.14f), cxx = x0 + i * cell + cell / 2;
            const float ty = y + (on ? -1.0f : 0.0f);
            if (on) {
                p.glow(Rect{cxx - cell * 0.8f, y - 22, cell * 1.6f, lh + 50}, L.core, 0.34f + 0.12f * L.pulse);
                p.shadowSpaced(cxx - w / 2, ty, label, fn, L.accent, 0.14f);
                const float uw = w + 28;
                p.hfade(Rect{cxx - uw / 2, y + lh + 6, uw / 2, 2}, L.A(0), L.A(0.95f));
                p.hfade(Rect{cxx, y + lh + 6, uw / 2, 2}, L.A(0.95f), L.A(0));
                p.diamond(cxx, y + lh + 7, 3.5f, L.A(1));
            } else p.shadowSpaced(cxx - w / 2, ty, label, fn, gui.hovered(id) ? L.A(0.85f) : L.D(1), 0.14f);
            if (n > 0) {                                                          // unread count, top-right of the label
                const std::string c = std::to_string(n);
                const float cw = p.textWidth(c, font::tiny);
                p.glow(Rect{cxx + w / 2 + 1, ty - 8, cw + 12, 22}, L.core, 0.5f);
                p.text(cxx + w / 2 + 7, ty - 3, c, font::tiny, L.hot);
            }
        }
        y += lh + 22;
    }

    // ---- list ----
    m_listTop = y;
    const Rect view{colX, y, colW, v.h - y};
    const float barH = BAR_H + v.safeB;
    m_scroll.setSizes((float)m_rows.size() * (ROW_H + ROW_GAP) + barH + 4, view.h);
    p.hfade(Rect{colX, y - 1, colW / 2, 1}, L.A(0), L.A(0.35f)); p.hfade(Rect{cx, y - 1, colW / 2, 1}, L.A(0.35f), L.A(0));
    p.pushClip(view);
    gui.scrollRegion(view, m_scroll);
    p.push(0, y - std::round(m_scroll.offset));
    if (m_rows.empty()) {
        const char* msg[4] = {"ALL CAUGHT UP", "NO ARCHIVED MAIL", "NO SPAM", "NOTHING SENT YET"};
        const char* sub[4] = {"NOTHING NEW IN THIS INBOX", "ARCHIVED MAIL LIVES HERE", "THE FILTER IS HAVING A QUIET DAY", "MAIL YOU SEND SHOWS UP HERE"};
        const int fi = (int)app.folder;
        const float my = std::max(40.0f, (view.h - barH) / 2 - 50) + std::round(m_scroll.offset);
        L.focusMarks(p, cx, my + 18, p.spacedWidth(msg[fi], font::title, 0.2f) / 2, 1.0f);
        p.shadowSpaced(cx - p.spacedWidth(msg[fi], font::title, 0.2f) / 2, my, msg[fi], font::title, L.accent, 0.2f);
        p.spacedCenter(cx, my + 44, sub[fi], font::tiny, L.D(1), 0.2f);
    } else {
        const float top = std::round(m_scroll.offset);
        for (int i = 0; i < (int)m_rows.size(); ++i) {
            const float ry = 10 + i * (ROW_H + ROW_GAP);
            if (ry + ROW_H < top - 20 || ry > top + view.h + 20) continue;      // off screen: not drawn, not hit-tested
            drawRow(p, Rect{colX, ry, colW, ROW_H}, i);
        }
    }
    p.pop(); p.popClip();

    // ---- bottom bar: fade + COMPOSE ----
    const float barTop = v.h - barH;
    p.vfade(Rect{0, barTop - 34, v.w, 34}, Color{0, 0, 0, 0}, Color{0, 0, 0, 242});
    p.fillRect(Rect{0, barTop, v.w, barH}, Color{0, 0, 0, 242});
    const bool wide = colW >= 560;
    const float bw = wide ? 230.0f : colW, bh = 48;
    const Rect cb{wide ? colX + colW - bw : colX, barTop + 16, bw, bh};
    gui.region(mk(K_COMPOSE), cb);
    L.button(p, cb, "+ COMPOSE", true, gui.hovered(mk(K_COMPOSE)) || gui.pressed(mk(K_COMPOSE)), false);
    if (wide && gui.mouseSeen()) {
        const std::string h = app.folder == Folder::Sent ? std::string("UP/DOWN SELECT   ENTER OPEN   C COMPOSE   TAB MAILBOX") : std::string("UP/DOWN SELECT   ENTER OPEN   A ") + actionLabel(app.folder, 0) + "   S " + actionLabel(app.folder, 1) + "   C COMPOSE   TAB MAILBOX";
        p.spaced(colX, cb.y + (bh - p.lineHeight(font::tiny)) / 2, p.ellipsize(h, font::tiny, colW - bw - 20), font::tiny, L.D(0.9f), 0.1f);
    }
}

} // namespace om
