#include "screens/AccountsState.h"
#include "core/Store.h"

namespace om {

enum : uint32_t { K_BACK = 1, K_ACT, K_ADD, K_NOTIFY };

AccountsState::AccountsState(MailApp& a) : Screen(a) { Name = "accounts"; }

void AccountsState::act(int row) {
    if (m_armed != row || m_armLeft <= 0) { m_armed = row; m_armLeft = 3.0f; return; }
    MailConfig c = app.mailConfig();
    if (row == 0) { store::clear(); app.signedOut(); return; }               // switch account: sign out of everything, then sign in again
    if (row < (int)c.boxes.size()) { c.boxes.erase(c.boxes.begin() + row); store::save(c); app.useConfig(c); }
}

bool AccountsState::handle(SDL_Event& e) {
    if (isBack(e)) { app.popState(); return true; }
    return gui.handle(e);
}

void AccountsState::tick(float dt) {
    if (m_armLeft > 0 && (m_armLeft -= dt) <= 0) m_armed = -1;
    UiEvent ev;
    while (gui.pop(ev)) {
        if (ev.type != UiEvType::Click) continue;
        switch (kindOf(ev.id)) {
            case K_BACK: app.popState(); return;
            case K_ADD: app.addGroup(); return;
            case K_NOTIFY: app.setNotify(!app.mailConfig().notify); break;
            case K_ACT: act((int)indexOf(ev.id)); return;
        }
    }
}

void AccountsState::draw(Painter& p) {
    const Look& L = app.look; const View& v = app.view;
    const float colX = v.colX(), colW = v.colW(), cx = colX + colW / 2;
    float y = v.safeT + 28;
    L.title(p, cx, y, "ACCOUNTS", font::huge);
    y += p.lineHeight(font::huge) + 6;
    p.spacedCenter(cx, y, "ALL MAILBOXES ARE SIGNED IN AT ONCE", font::tiny, L.D(1), 0.12f);
    y += p.lineHeight(font::tiny) + 22;

    const MailConfig& c = app.mailConfig();
    for (size_t i = 0; i < c.boxes.size(); ++i) {
        const MailboxCfg& b = c.boxes[i];
        const Rect r{colX, y, colW, 76}; L.panel(p, r, 0.3f, 0.6f);
        p.spaced(r.x + 14, r.y + 12, i == 0 ? "PERSONAL" : "GROUP  " + [&] { std::string u; for (char ch : b.name) u += (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch; return u; }(), font::tiny, L.hot, 0.18f);
        const bool armed = m_armed == (int)i && m_armLeft > 0;
        const std::string label = armed ? "SURE?" : (i == 0 ? "SWITCH" : "REMOVE");
        const float bw = 96, bh = 34; const Rect bb{r.x + r.w - 14 - bw, r.y + (r.h - bh) / 2, bw, bh};
        const UiId id = mk(K_ACT, (uint32_t)i); gui.region(id, bb);
        const bool hot = gui.hovered(id) || gui.pressed(id);
        p.fillRect(bb, hot ? L.C(0.3f) : Color{0, 0, 0, 150});
        p.strokeRect(bb, armed ? withAlpha(L.warn, 1.0f) : (hot ? L.A(1) : L.A(0.5f)));
        p.spacedCenter(bb.x + bw / 2, bb.y + (bh - p.lineHeight(font::tiny)) / 2, label, font::tiny, armed ? L.warn : L.accent, 0.15f);
        p.text(r.x + 14, r.y + 36, b.email, font::row, L.accent, r.w - 28 - bw - 12);
        y += r.h + 10;
    }
    {   // new-mail notifications: the in-app banner, the system notification and (Android) the background service
        const bool on = c.notify;
        const Rect r{colX, y, colW, 76}; L.panel(p, r, 0.3f, 0.6f);
        p.spaced(r.x + 14, r.y + 12, "NEW MAIL NOTIFICATIONS", font::tiny, L.hot, 0.18f);
        const float bw = 96, bh = 34; const Rect bb{r.x + r.w - 14 - bw, r.y + (r.h - bh) / 2, bw, bh};
        const UiId id = mk(K_NOTIFY); gui.region(id, bb);
        const bool hot = gui.hovered(id) || gui.pressed(id);
        p.fillRect(bb, on ? L.C(hot ? 0.45f : 0.3f) : Color{0, 0, 0, 150});
        p.strokeRect(bb, on || hot ? L.A(1) : L.A(0.5f));
        p.spacedCenter(bb.x + bw / 2, bb.y + (bh - p.lineHeight(font::tiny)) / 2, on ? "ON" : "OFF", font::tiny, on ? L.accent : L.D(1), 0.2f);
#ifdef __ANDROID__
        const char* note = "BANNER IN THE APP, A NOTIFICATION WHEN IT IS IN THE BACKGROUND. KEEPS THE APP RUNNING (STATUS NOTIFICATION).";
#else
        const char* note = "A BANNER DROPS IN WHEN NEW MAIL ARRIVES.";
#endif
        float ny = r.y + 36;
        for (const std::string& ln : p.wrap(note, font::tiny, r.w - 28 - bw - 12, 2)) { p.text(r.x + 14, ny, ln, font::tiny, L.D(1)); ny += p.lineHeight(font::tiny) + 1; }
        y += r.h + 10;
    }
    if (m_armed == 0 && m_armLeft > 0) {
        for (const std::string& ln : p.wrap("SWITCHING SIGNS YOU OUT OF EVERY MAILBOX ON THIS DEVICE. PRESS AGAIN TO CONFIRM.", font::tiny, colW)) { p.text(colX, y, ln, font::tiny, L.warn); y += p.lineHeight(font::tiny) + 2; }
    }

    const float barTop = v.h - v.safeB - 80, gap = 12, bw = (colW - gap) / 2, bh = 48;
    const Rect back{colX, barTop, bw, bh}, add{colX + bw + gap, barTop, bw, bh};
    gui.region(mk(K_BACK), back); gui.region(mk(K_ADD), add);
    L.button(p, back, "BACK", false, gui.hovered(mk(K_BACK)) || gui.pressed(mk(K_BACK)), false);
    L.button(p, add, "+ ADD GROUP", true, gui.hovered(mk(K_ADD)) || gui.pressed(mk(K_ADD)), false);
}

} // namespace om
