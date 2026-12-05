#include "screens/ComposeState.h"

namespace om {

enum : uint32_t { K_BACK = 1, K_FIELD, K_FROM, K_SUGGEST, K_SEND, K_DISCARD };
static constexpr float BAR_H = 80;

// "Name <a@b.c>, d@e.f; ..." -> people. `bad` is set when an entry is not an address.
static std::vector<Person> parseList(const std::string& s, bool& bad) {
    std::vector<Person> out;
    std::string cur; std::vector<std::string> parts;
    for (char c : s) { if (c == ',' || c == ';') { parts.push_back(cur); cur.clear(); } else cur += c; }
    parts.push_back(cur);
    for (std::string part : parts) {
        part = trim(part); if (part.empty()) continue;
        Person p; const size_t lt = part.find('<'), gt = part.find('>');
        if (lt != std::string::npos && gt != std::string::npos && gt > lt) { p.name = trim(part.substr(0, lt)); p.email = trim(part.substr(lt + 1, gt - lt - 1)); }
        else p.email = part;
        const size_t at = p.email.find('@');
        if (at == std::string::npos || at == 0 || p.email.find('.', at) == std::string::npos || p.email.find(' ') != std::string::npos) { bad = true; continue; }
        out.push_back(p);
    }
    return out;
}
static std::string joinList(const std::vector<Person>& v) { std::string s; for (size_t i = 0; i < v.size(); ++i) s += (i ? ", " : "") + v[i].email; return s; }

ComposeState::ComposeState(MailApp& a, Draft init) : Screen(a), m_d(std::move(init)) {
    Name = "compose";
    m_isReply = !m_d.replyToThread.empty();
    m_to.font = m_cc.font = m_subject.font = font::row;
    m_body.font = Font{Face::Body, 15}; m_body.multiline = true;
    m_to.hint = "NAME@EXAMPLE.COM"; m_cc.hint = "OPTIONAL"; m_subject.hint = "WHAT IS IT ABOUT"; m_body.hint = "WRITE SOMETHING...";
    m_to.setText(joinList(m_d.to)); m_cc.setText(joinList(m_d.cc)); m_subject.setText(m_d.subject);
    m_body.setText(m_d.body, false);                                  // caret at the top, above any quoted text
    m_initial = snapshot();
    for (int f : {F_TO, F_CC, F_SUBJECT}) edit(f).onSubmit = [this, f] { focus(f + 1); };
    m_to.onChange = m_cc.onChange = [this] { refreshSuggestions(); };
    focus(m_isReply ? F_BODY : F_TO);
}

void ComposeState::onEnter() { SDL_StartTextInput(app.window()); }
void ComposeState::onExit() { SDL_StopTextInput(app.window()); }

void ComposeState::focus(int f) {
    f = clampi(f, 0, F_COUNT - 1);
    for (int i = 0; i < F_COUNT; ++i) edit(i).setFocused(i == f);
    m_focus = f; refreshSuggestions();
}

bool ComposeState::dirty() const { return snapshot() != m_initial; }

void ComposeState::cycleFrom() {
    if (m_isReply) return;
    const auto groups = app.backend->groups();
    std::vector<Id> ids{PERSONAL}; for (const Group& g : groups) ids.push_back(g.id);
    size_t i = 0; while (i < ids.size() && ids[i] != m_d.scope) ++i;
    m_d.scope = ids[(i + 1) % ids.size()]; m_d.from = Person{};
}

void ComposeState::refreshSuggestions() {
    m_suggest.clear();
    if (m_focus != F_TO && m_focus != F_CC) return;
    const std::string& t = edit(m_focus).text();
    const size_t cut = t.find_last_of(",;");
    const std::string token = trim(cut == std::string::npos ? t : t.substr(cut + 1));
    if (token.size() >= 1 && token.find('@') == std::string::npos) m_suggest = app.backend->suggest(token, 3);
}

void ComposeState::leave() {
    if (!dirty() || m_confirm > 0) { app.popState(); return; }
    m_confirm = 4.0f;
    app.toast("DISCARD THIS DRAFT?", "DISCARD", [a = &app] { a->popState(); }, 4.0f);
}

void ComposeState::send() {
    bool badTo = false, badCc = false;
    const auto to = parseList(m_to.text(), badTo), cc = parseList(m_cc.text(), badCc);
    if (to.empty() || badTo) { app.toast(badTo ? "CHECK THE TO ADDRESS" : "ADD A RECIPIENT"); focus(F_TO); return; }
    if (badCc) { app.toast("CHECK THE CC ADDRESS"); focus(F_CC); return; }
    Draft d = m_d;
    d.to = to; d.cc = cc;
    d.subject = trim(m_subject.text()).empty() ? "(no subject)" : trim(m_subject.text());
    d.body = m_body.text();
    app.backend->send(d);
    app.toast("MESSAGE SENT");
    app.popState();
}

// ---- input --------------------------------------------------------------------------------------------------------
bool ComposeState::handle(SDL_Event& e) {
    if (isBack(e)) { leave(); return true; }
    if (e.type == SDL_EVENT_KEY_DOWN && ctrl(e) && (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER)) { send(); return true; }
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_TAB) { focus(m_focus + ((e.key.mod & SDL_KMOD_SHIFT) ? -1 : 1)); return true; }
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_START) { send(); return true; }
    if (edit(m_focus).handleEvent(e)) return true;
    if (e.type == SDL_EVENT_KEY_DOWN) return true;               // typing keys never leak to anything underneath
    return gui.handle(e);
}

void ComposeState::tick(float dt) {
    m_scroll.update(dt);
    if (m_confirm > 0) m_confirm -= dt;
    UiEvent ev;
    while (gui.pop(ev)) {
        if (ev.type != UiEvType::Click) continue;
        const uint32_t i = indexOf(ev.id);
        switch (kindOf(ev.id)) {
            case K_BACK: case K_DISCARD: leave(); break;
            case K_SEND: send(); break;
            case K_FROM: cycleFrom(); break;
            case K_FIELD: focus((int)i); edit((int)i).click(ev.x, ev.y); break;
            case K_SUGGEST: if (i < m_suggest.size()) {
                TextEdit& t = edit(m_focus); const std::string& s = t.text(); const size_t cut = s.find_last_of(",;");
                t.setText((cut == std::string::npos ? "" : trim(s.substr(0, cut + 1)) + " ") + m_suggest[i].email + ", ");
                m_suggest.clear();
            } break;
        }
    }
}

// ---- drawing ------------------------------------------------------------------------------------------------------
void ComposeState::drawField(Painter& p, int f, const char* label, float x, float& y, float w) {
    const Look& L = app.look; TextEdit& t = edit(f);
    const float pad = 14, inner = w - 2 * pad;
    const float lh = p.lineHeight(t.font), labelH = p.lineHeight(font::tiny) + 4;
    const float textH = f == F_BODY ? std::max(210.0f, t.contentHeight(p, inner) + 8) : lh + 2;
    const Rect r{x, y, w, pad + labelH + textH + pad - 2};
    const bool on = m_focus == f; const UiId id = mk(K_FIELD, f);
    gui.region(id, r);
    if (on) p.glow(Rect{r.x - 30, r.y - 24, r.w + 60, r.h + 48}, L.core, 0.2f + 0.08f * L.pulse);
    L.panel(p, r, on ? 0.85f : (gui.hovered(id) ? 0.5f : 0.25f), 0.6f);
    p.spaced(x + pad, y + pad - 2, label, font::tiny, on ? L.hot : L.D(1), 0.22f);
    t.draw(p, Rect{x + pad, y + pad + labelH - 2, inner, textH}, L);
    if (on) {                                                    // keep the caret on screen while typing
        const size_t key = (size_t)f * 1000003u + t.caret() * 31u + t.text().size();
        if (key != m_caretKey) {
            m_caretKey = key;
            const float cy = y + pad + labelH - 2 + t.caretRect().y;
            m_scroll.ensureVisible(cy, cy + p.lineHeight(t.font), 36);
        }
    }
    y += r.h + 10;
}

void ComposeState::draw(Painter& p) {
    const Look& L = app.look; const View& v = app.view;
    const float colX = v.colX(), colW = v.colW(), cx = colX + colW / 2;
    float y = v.safeT + 14;

    {   // top bar
        const Font f = font::label; const float lh = p.lineHeight(f), w = p.spacedWidth("< BACK", f, 0.2f) + 24;
        const Rect b{colX, y - 6, w, lh + 12};
        gui.region(mk(K_BACK), b);
        const bool hot = gui.hovered(mk(K_BACK)) || gui.pressed(mk(K_BACK));
        if (hot) p.glow(Rect{b.x - 30, b.y - 20, b.w + 60, b.h + 40}, L.core, 0.3f);
        p.shadowSpaced(colX + 12, y, "< BACK", f, hot ? L.hot : L.accent, 0.2f);
        y += lh + 14;
    }
    const char* title = m_isReply ? "REPLY" : "NEW MESSAGE";
    L.title(p, cx, y, title, p.spacedWidth(title, font::huge, 0.3f) < colW ? font::huge : font::title);
    y += p.lineHeight(font::huge) + 14;

    const Rect view{0, y, v.w, v.h - y};
    p.pushClip(view);
    gui.scrollRegion(view, m_scroll);
    p.push(0, y - std::round(m_scroll.offset));
    float cy = 4;

    {   // FROM: personal address, or the group address when composing from a group mailbox
        const std::string addr = app.backend->addressOf(m_d.scope);
        std::string who = m_d.from.email.empty() ? (m_d.scope == PERSONAL ? app.backend->account().name : std::string("Group")) : m_d.from.display();
        for (const Group& g : app.backend->groups()) if (g.id == m_d.scope) who = g.name.substr(0, 1) + lower(g.name.substr(1));
        const float pad = 14, lh = p.lineHeight(font::row), labelH = p.lineHeight(font::tiny) + 4;
        const Rect r{colX, cy, colW, pad + labelH + lh + pad};
        const bool can = !m_isReply && !app.backend->groups().empty();
        const UiId id = mk(K_FROM);
        if (can) gui.region(id, r);
        L.panel(p, r, can && gui.hovered(id) ? 0.5f : 0.2f, 0.45f);
        p.spaced(colX + pad, cy + pad - 2, "FROM", font::tiny, L.D(1), 0.22f);
        p.text(colX + pad, cy + pad + labelH - 2, who + "  <" + addr + ">", font::row, L.A(0.9f), colW - 2 * pad - (can ? 70 : 0));
        if (can) p.textRight(colX + colW - pad, cy + pad + labelH + 2, "CHANGE", font::tiny, L.hot);
        cy += r.h + 10;
    }
    drawField(p, F_TO, "TO", colX, cy, colW);
    if (!m_suggest.empty()) {                                     // address-book hits for the word being typed
        for (size_t i = 0; i < m_suggest.size(); ++i) {
            const Rect r{colX + 8, cy - 4, colW - 16, 34};
            const UiId id = mk(K_SUGGEST, (uint32_t)i); gui.region(id, r);
            const bool h = gui.hovered(id) || gui.pressed(id);
            p.fillRect(r, h ? L.C(0.28f) : Color{0, 0, 0, 170}); p.strokeRect(r, h ? L.A(0.9f) : L.A(0.3f));
            p.diamond(r.x + 14, r.y + 17, 3.2f, L.A(1));
            p.text(r.x + 28, r.y + 8, m_suggest[i].display() + "  " + m_suggest[i].email, font::small, L.accent, r.w - 40);
            cy += 38;
        }
        cy += 6;
    }
    drawField(p, F_CC, "CC", colX, cy, colW);
    drawField(p, F_SUBJECT, "SUBJECT", colX, cy, colW);
    drawField(p, F_BODY, "MESSAGE", colX, cy, colW);
    cy += BAR_H + v.safeB;
    p.pop(); p.popClip();
    m_scroll.setSizes(cy, view.h);

    // ---- bottom bar ----
    const float barH = BAR_H + v.safeB, barTop = v.h - barH;
    p.vfade(Rect{0, barTop - 34, v.w, 34}, Color{0, 0, 0, 0}, Color{0, 0, 0, 242});
    p.fillRect(Rect{0, barTop, v.w, barH}, Color{0, 0, 0, 242});
    const bool wide = colW >= 560;
    const float gap = 12, bw = wide ? 200.0f : (colW - gap) / 2, bh = 48;
    const Rect send{colX + colW - bw, barTop + 16, bw, bh}, disc{send.x - gap - bw, barTop + 16, bw, bh};
    gui.region(mk(K_DISCARD), disc); gui.region(mk(K_SEND), send);
    L.button(p, disc, "DISCARD", false, gui.hovered(mk(K_DISCARD)) || gui.pressed(mk(K_DISCARD)), false);
    L.button(p, send, "SEND", true, gui.hovered(mk(K_SEND)) || gui.pressed(mk(K_SEND)), false);
    if (wide && gui.mouseSeen()) p.spaced(colX, send.y + (bh - p.lineHeight(font::tiny)) / 2, "TAB NEXT FIELD   CTRL+ENTER SEND   ESC BACK", font::tiny, L.D(0.9f), 0.1f);
}

} // namespace om
