#include "screens/LoginState.h"
#include "core/Store.h"
#include "mail/Imap.h"

namespace om {

enum : uint32_t { K_FIELD = 1, K_GO, K_CANCEL, K_SIGNOUT };

LoginState::LoginState(MailApp& a, Mode m) : Screen(a), m_mode(m) {
    Name = "login";
    m_a.font = m_b.font = font::row;
    m_a.hint = m == Personal ? "YOUR NAME" : "E.G. SUPPORT"; m_b.hint = "NAME@OZORASTUDIO.IN";
    m_a.onSubmit = [this] { focus(1); }; m_b.onSubmit = [this] { focus(2); };
    focus(m == Personal ? 1 : 0);
}
void LoginState::onEnter() { SDL_StartTextInput(app.window()); }
void LoginState::onExit() { SDL_StopTextInput(app.window()); }
void LoginState::focus(int f) { m_focus = clampi(f, 0, 2); m_a.setFocused(m_focus == 0); m_b.setFocused(m_focus == 1); }

void LoginState::cancel() { if (app.backend) app.popState(); }   // the very first login has nothing to go back to

void LoginState::signOut() { store::clear(); app.signedOut(); }

void LoginState::submit() {
    if (m_busy) return;
    const std::string email = trim(m_b.text()), name = trim(m_a.text());
    if (email.find('@') == std::string::npos || m_pass.empty()) { m_error = "ENTER YOUR EMAIL ADDRESS AND PASSWORD"; return; }
    if (m_mode == Group && name.empty()) { m_error = "GIVE THE GROUP A NAME"; focus(0); return; }
    m_error.clear(); m_busy = true;
    MailConfig c = app.mailConfig();
    m_pending = MailboxCfg{m_mode == Personal ? PERSONAL : store::slug(name), m_mode == Personal ? "" : name, email, m_pass};
    m_display = name;
    m_check = std::async(std::launch::async, [c, email, pw = m_pass] {      // never touch the UI from here: it only returns a string
        imap::Client cl; net::Opts no; no.caFile = c.caFile;
        if (!cl.connect(c.imapHost, c.imapPort, no) || !cl.login(email, pw)) return cl.error();
        return std::string();
    });
}

bool LoginState::handle(SDL_Event& e) {
    if (isBack(e)) { cancel(); return true; }
    if (m_busy) return gui.handle(e) || e.type == SDL_EVENT_KEY_DOWN;
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_TAB) { focus(m_focus + ((e.key.mod & SDL_KMOD_SHIFT) ? -1 : 1)); return true; }
    if (m_focus == 2) {                                          // password: append / backspace / paste only
        if (e.type == SDL_EVENT_TEXT_INPUT) { m_pass += e.text.text; return true; }
        if (e.type == SDL_EVENT_KEY_DOWN) {
            if (e.key.key == SDLK_BACKSPACE) { m_pass.erase(utf8Prev(m_pass, m_pass.size())); return true; }
            if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) { submit(); return true; }
            if (ctrl(e) && e.key.key == SDLK_V) { if (char* c = SDL_GetClipboardText()) { m_pass += c; SDL_free(c); } return true; }
            return true;
        }
    } else {
        TextEdit& t = m_focus == 0 ? m_a : m_b;
        if (t.handleEvent(e)) return true;
        if (e.type == SDL_EVENT_KEY_DOWN) return true;
    }
    return gui.handle(e);
}

void LoginState::tick(float dt) {
    (void)dt;
    if (m_busy && m_check.valid() && m_check.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const std::string err = m_check.get(); m_busy = false;
        if (!err.empty()) { m_error = "CONNECTION FAILED: " + err; }
        else {
            MailConfig c = app.mailConfig();
            if (m_mode == Personal) { c.boxes.clear(); c.displayName = m_display; c.boxes.push_back(m_pending); }
            else { c.boxes.erase(std::remove_if(c.boxes.begin(), c.boxes.end(), [&](const MailboxCfg& b) { return b.scope == m_pending.scope; }), c.boxes.end()); c.boxes.push_back(m_pending); }
            store::save(c);
            app.useConfig(c);
        }
    }
    UiEvent ev;
    while (gui.pop(ev)) {
        if (ev.type != UiEvType::Click || m_busy) continue;
        switch (kindOf(ev.id)) {
            case K_FIELD: focus((int)indexOf(ev.id)); if (m_focus < 2) (m_focus == 0 ? m_a : m_b).click(ev.x, ev.y); break;
            case K_GO: submit(); break;
            case K_CANCEL: cancel(); break;
            case K_SIGNOUT: signOut(); break;
        }
    }
}

void LoginState::draw(Painter& p) {
    const Look& L = app.look; const View& v = app.view;
    const float colX = v.colX(), colW = v.colW(), cx = colX + colW / 2;
    float y = v.safeT + 28;
    const char* title = m_mode == Personal ? "SIGN IN" : "ADD GROUP";
    L.title(p, cx, y, title, font::huge);
    y += p.lineHeight(font::huge) + 8;
    const char* sub = m_mode == Personal ? "OZORA MAIL  -  MAIL.OZORASTUDIO.IN" : "A SHARED MAILBOX WITH ITS OWN LOGIN";
    p.spacedCenter(cx, y, sub, font::tiny, L.D(1), 0.18f);
    y += p.lineHeight(font::tiny) + 26;

    const float pad = 14, labelH = p.lineHeight(font::tiny) + 4, lh = p.lineHeight(font::row);
    auto field = [&](int f, const char* label, const std::string* shown, TextEdit* t) {
        const Rect r{colX, y, colW, pad + labelH + lh + pad - 2};
        const bool on = m_focus == f; const UiId id = mk(K_FIELD, f); gui.region(id, r);
        if (on) p.glow(Rect{r.x - 30, r.y - 24, r.w + 60, r.h + 48}, L.core, 0.2f + 0.08f * L.pulse);
        L.panel(p, r, on ? 0.85f : 0.25f, 0.6f);
        p.spaced(colX + pad, y + pad - 2, label, font::tiny, on ? L.hot : L.D(1), 0.22f);
        const Rect box{colX + pad, y + pad + labelH - 2, colW - 2 * pad, lh + 2};
        if (t) t->draw(p, box, L);
        else {
            std::string dots; for (size_t i = 0; i < shown->size(); i = utf8Next(*shown, i)) dots += "*";
            if (dots.empty()) p.text(box.x, box.y, "PASSWORD", font::row, L.D(0.8f));
            else p.text(box.x, box.y, dots, font::row, L.accent, box.w);
            if (on && ((SDL_GetTicks() / 530) % 2) == 0) p.fillRect(Rect{box.x + p.textWidth(dots, font::row) + 1, box.y + 1, 2, lh - 2}, L.hot);
        }
        y += r.h + 10;
    };
    field(0, m_mode == Personal ? "YOUR NAME (OPTIONAL)" : "GROUP NAME", nullptr, &m_a);
    field(1, "EMAIL ADDRESS", nullptr, &m_b);
    field(2, "PASSWORD", &m_pass, nullptr);

    y += 6;
    if (m_busy) p.spacedCenter(cx, y, "CONNECTING...", font::label, L.hot, 0.2f);
    else if (!m_error.empty()) {
        for (const std::string& ln : p.wrap(m_error, font::small, colW)) { p.textCenter(cx, y, ln, font::small, L.warn); y += p.lineHeight(font::small) + 2; }
    }

    const float barTop = v.h - v.safeB - 96, gap = 12;
    const bool two = true; (void)two;
    const float bw = (colW - gap) / 2, bh = 48;
    const Rect back{colX, barTop, bw, bh}, go{colX + bw + gap, barTop, bw, bh};
    gui.region(mk(K_CANCEL), back); gui.region(mk(K_GO), go);
    L.button(p, back, "CANCEL", false, gui.hovered(mk(K_CANCEL)), false, (bool)app.backend);
    L.button(p, go, m_busy ? "..." : "CONNECT", true, gui.hovered(mk(K_GO)) || gui.pressed(mk(K_GO)), false, !m_busy);
}

} // namespace om
