#include "screens/ComposeState.h"
#include <mutex>

namespace om {

// ---- file dialog results arrive from SDL (possibly on another thread): queue them ------------------------------------
static std::mutex g_fileMx; static std::vector<std::string> g_files; static bool g_fileError = false;
static void SDLCALL onFilePicked(void*, const char* const* list, int) {
    std::lock_guard<std::mutex> lk(g_fileMx);
    if (!list) { g_fileError = true; return; }
    for (; *list; ++list) g_files.push_back(*list);
}

bool ComposeState::validEmail(const std::string& s) {
    size_t at = s.find('@'); if (at == std::string::npos || at == 0 || at + 1 >= s.size()) return false;
    size_t dot = s.rfind('.'); return dot != std::string::npos && dot > at + 1 && dot + 1 < s.size() && s.find(' ') == std::string::npos;
}

ComposeState::ComposeState(MailApp& app, Draft init, bool focusBody) : m_app(app), m_gui(app.painter), m_init(std::move(init)), m_focusBody(focusBody) {
    Name = "compose";
    const Account a = app.backend->accounts()[app.backend->currentAccount()];
    m_from = m_init.from.email.empty() ? Person{a.name, a.email} : m_init.from;
    m_draftId = m_init.id; m_isReply = !m_init.threadId.empty() || !m_init.inReplyToMessage.empty();
    m_to.chips = m_init.to; m_cc.chips = m_init.cc; m_bcc.chips = m_init.bcc; m_showCc = !m_cc.chips.empty() || !m_bcc.chips.empty();
    m_att = m_init.attachments; m_schedule = m_init.scheduleAt;
    for (Recip* r : {&m_to, &m_cc, &m_bcc}) {
        r->edit.font = font::bodyL; r->edit.onSubmit = [this, r] { commit(*r); }; r->edit.onTab = [this, r] {                         // Tab: commit the chip and move to the next field
            commit(*r);
            TextEdit* next = &m_subject;
            if (r == &m_to && m_showCc) next = &m_cc.edit; else if (r == &m_cc) next = &m_bcc.edit;
            m_gui.setFocus(next);
        };
        r->edit.onBackspaceEmpty = [r] { if (!r->chips.empty()) r->chips.pop_back(); };
        r->edit.onChange = [this, r] {
            const std::string& t = r->edit.text();
            if (!t.empty() && (t.back() == ',' || t.back() == ';' || t.back() == ' ') && validEmail(trim(t.substr(0, t.size() - 1)))) commit(*r);
            m_activeRecip = r; m_suggest = m_app.backend->suggestContacts(trim(r->edit.text()), 4);
        };
    }
    m_subject.font = font::bodyL; m_subject.hint = ""; m_subject.setText(m_init.subject);
    m_subject.onSubmit = [this] { m_gui.setFocus(&m_body); };
    m_body.font = font::bodyL; m_body.multiline = true; m_body.hint = "Compose email"; m_body.setText(m_init.body, false);
    m_body.setCaret(m_isReply ? 0 : m_init.body.size());
    m_initialBody = m_init.body;
}

bool ComposeState::hasContent() const {
    if (!m_to.chips.empty() || !m_cc.chips.empty() || !m_bcc.chips.empty() || !trim(m_to.edit.text()).empty() || !trim(m_subject.text()).empty() || !m_att.empty()) return true;
    return trim(m_body.text()) != trim(m_initialBody);   // untouched signature/quote does not count as content
}

void ComposeState::commit(Recip& r) {
    std::string t = r.edit.text(); if (trim(t).empty()) { r.edit.clear(); return; }
    if (m_activeRecip == &r && !m_suggest.empty() && !validEmail(trim(t))) { r.chips.push_back(m_suggest[0]); r.edit.clear(); m_suggest.clear(); return; }   // accept the top suggestion
    for (auto& c : t) if (c == ';' || c == ',') c = ' ';
    for (const std::string& tok : split(t, ' ')) {
        std::string e = trim(tok); if (e.empty()) continue;
        Person p{"", e};
        for (auto& s : m_app.backend->suggestContacts(e, 1)) if (lower(s.email) == lower(e)) p = s;
        r.chips.push_back(p);
    }
    r.edit.clear(); m_suggest.clear();
}

Draft ComposeState::collect() {
    commitAll();
    Draft d; d.id = m_draftId; d.threadId = m_init.threadId; d.inReplyToMessage = m_init.inReplyToMessage; d.from = m_from;
    d.to = m_to.chips; d.cc = m_cc.chips; d.bcc = m_bcc.chips; d.subject = trim(m_subject.text()); d.body = m_body.text(); d.attachments = m_att; d.scheduleAt = m_schedule;
    return d;
}

void ComposeState::send() {
    Draft d = collect();
    if (d.to.empty() && d.cc.empty() && d.bcc.empty()) { m_app.showModal(std::make_unique<AlertModal>(m_app, "No recipients", "Add at least one recipient before sending.", "OK", nullptr, "")); return; }
    for (auto* list : {&d.to, &d.cc, &d.bcc}) for (auto& p : *list) if (!validEmail(p.email)) {
        m_app.showModal(std::make_unique<AlertModal>(m_app, "Invalid address", "\"" + p.email + "\" doesn't look like a valid email address.", "OK", nullptr, "")); return; }
    auto go = [this, d]() { m_closing = true; m_app.sendDraft(d, d.scheduleAt); m_app.popState(); };
    const bool bodyEmpty = trim(m_body.text()).empty() || trim(m_body.text()) == trim(m_initialBody);
    if (d.subject.empty() && bodyEmpty && m_att.empty()) { m_app.showModal(std::make_unique<AlertModal>(m_app, "Send anyway?", "Send this message without a subject or text in the body?", "Send", go)); return; }
    if (d.subject.empty()) { m_app.showModal(std::make_unique<AlertModal>(m_app, "Send without subject?", "This message has no subject.", "Send", go)); return; }
    if (m_app.prefs.confirmSend) { m_app.showModal(std::make_unique<AlertModal>(m_app, "Send message?", "", "Send", go)); return; }
    go();
}

void ComposeState::closeSaving() {
    m_closing = true;
    if (hasContent()) { Draft d = collect(); m_app.backend->saveDraft(d); m_app.snack("Draft saved"); }
    else if (!m_draftId.empty()) m_app.backend->deleteDraft(m_draftId);
    m_app.popState();
}
void ComposeState::discard() {
    m_app.showModal(std::make_unique<AlertModal>(m_app, "Discard draft?", "This draft will be deleted.", "Discard", [this] {
        m_closing = true; if (!m_draftId.empty()) m_app.backend->deleteDraft(m_draftId); m_app.popState(); m_app.snack("Draft discarded");
    }, "Cancel", true));
}

void ComposeState::pickFile() {
    SDL_ShowOpenFileDialog(onFilePicked, nullptr, m_app.window(), nullptr, 0, nullptr, true);
}
void ComposeState::pollFiles() {
    std::vector<std::string> files; bool err = false;
    { std::lock_guard<std::mutex> lk(g_fileMx); files.swap(g_files); err = g_fileError; g_fileError = false; }
    if (err) m_app.snack("The file picker isn't available here");
    for (auto& f : files) {
        SDL_PathInfo info{}; SDL_GetPathInfo(f.c_str(), &info);
        std::string name = f; size_t s = name.find_last_of("/\\"); if (s != std::string::npos) name = name.substr(s + 1);
        std::string ext = lower(name.substr(name.find_last_of('.') == std::string::npos ? name.size() : name.find_last_of('.')));
        std::string mime = ext == ".pdf" ? "application/pdf" : (ext == ".png" || ext == ".jpg" || ext == ".jpeg") ? "image/" + ext.substr(1) : "application/octet-stream";
        m_att.push_back(Attachment{name, mime, (int64_t)info.size});
    }
}

void ComposeState::update(float dt) {
    m_in = approach(m_in, 1.0f, 20.0f, dt); if (m_in > 0.995f) m_in = 1;
    m_gui.update(dt); pollFiles();
    if (!m_inited) { m_inited = true; m_gui.setFocus(m_focusBody ? &m_body : (m_to.chips.empty() ? &m_to.edit : &m_body)); }
    // blur -> turn typed text into chips
    TextEdit* f = m_gui.focus();
    if (f != m_lastFocus) {
        if (m_lastFocus == &m_to.edit) commit(m_to); else if (m_lastFocus == &m_cc.edit) commit(m_cc); else if (m_lastFocus == &m_bcc.edit) commit(m_bcc);
        if (f != &m_to.edit && f != &m_cc.edit && f != &m_bcc.edit) m_suggest.clear();
        m_lastFocus = f;
    }
    // keep the caret visible while typing in the body
    if (m_body.focused() && (m_body.caret() != m_lastCaret || m_body.text().size() != m_lastLen)) {
        m_lastCaret = m_body.caret(); m_lastLen = m_body.text().size();
        Rect c = m_body.caretRect(); m_scroll.ensureVisible(m_bodyY + c.y, m_bodyY + c.y + c.h, 24);
    }
    UiEvent ev;
    while (m_gui.pop(ev)) {
        if (ev.type != UiEvType::Click) continue;
        const uint32_t k = kindOf(ev.id), i = indexOf(ev.id);
        switch (k) {
            case K_BACK: closeSaving(); return;
            case K_SEND: send(); return;
            case K_ATTACH: pickFile(); break;
            case K_FROM: {
                auto accs = m_app.backend->accounts(); std::vector<MenuItem> items;
                for (auto& a : accs) { MenuItem it; it.icon = icon::account; it.label = a.email; it.check = a.email == m_from.email; items.push_back(it); }
                auto m = std::make_unique<MenuModal>(m_app, items, [this, accs](int c) { m_from = Person{accs[c].name, accs[c].email}; });
                m->anchor(ev.x + 100, ev.y + 8); m_app.showModal(std::move(m)); break;
            }
            case K_MORE: {
                std::vector<MenuItem> items(m_schedule ? 4 : 3);
                items[0].icon = icon::schedule; items[0].label = "Schedule send"; items[1].icon = icon::drafts; items[1].label = "Save draft"; items[2].icon = icon::trash; items[2].label = "Discard";
                if (m_schedule) { items[3].icon = icon::close; items[3].label = "Cancel schedule"; }
                auto m = std::make_unique<MenuModal>(m_app, items, [this](int c) {
                    if (c == 0) showScheduleMenu(m_app, [this](time::Epoch t) { m_schedule = t; });
                    else if (c == 1) closeSaving(); else if (c == 2) discard(); else m_schedule = 0;
                });
                m->anchor(ev.x + 24, ev.y + 20); m_app.showModal(std::move(m)); break;
            }
            case K_CCTOG: m_showCc = !m_showCc; break;
            case K_SCHED: showScheduleMenu(m_app, [this](time::Epoch t) { m_schedule = t; }); break;
            case K_ATTX: if (i < m_att.size()) m_att.erase(m_att.begin() + i); break;
            case K_CHIP: {
                Recip* r = i / 1000 == 0 ? &m_to : i / 1000 == 1 ? &m_cc : &m_bcc; size_t idx = i % 1000;
                if (idx < r->chips.size()) { Person p = r->chips[idx]; r->chips.erase(r->chips.begin() + idx); r->edit.setText(p.email); m_gui.setFocus(&r->edit); }
                break;
            }
            case K_ROW: { Recip* r = i == 0 ? &m_to : i == 1 ? &m_cc : &m_bcc; m_gui.setFocus(&r->edit); break; }
            case K_SUGGEST: if (m_activeRecip && i < m_suggest.size()) { m_activeRecip->chips.push_back(m_suggest[i]); m_activeRecip->edit.clear(); m_suggest.clear(); } break;
        }
    }
}

bool ComposeState::handleEvents(SDL_Event& e) {
    if (fw::input::IsBackKey(e) || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) { closeSaving(); return true; }
    if (e.type == SDL_EVENT_KEY_DOWN && (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) && e.key.key == SDLK_RETURN) { send(); return true; }
    m_gui.handle(e);
    return true;
}

float ComposeState::drawRecipRow(Rect area, float y, const char* label, Recip& r, uint32_t rowIdx) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    const float labelW = 56, lineH = 40, right = area.w - 56;      // keep clear of the Cc/Bcc chevron
    // measure first (flow layout), then draw
    struct Pos { float x, y; float w; };
    std::vector<Pos> pos; float x = labelW, cy = 0;
    for (auto& c : r.chips) { float w = p.textWidth(c.display(), font::body) + 24 + 24 + 8; w = std::min(w, right - labelW); if (x + w > right && x > labelW) { x = labelW; cy += lineH; } pos.push_back({x, cy, w}); x += w + 6; }
    if (x + 110 > right && x > labelW) { x = labelW; cy += lineH; }
    const float rowH = cy + lineH + 16;
    m_gui.region(mk(K_ROW, rowIdx), Rect{area.x, y, area.w, rowH}, R_CLICK);
    p.text(area.x + 16, y + 8 + (lineH - 16 - p.lineHeight(font::bodyL)) / 2 + 8, label, font::bodyL, th.onSurfaceVar);
    for (size_t i = 0; i < r.chips.size(); ++i) {
        const Person& c = r.chips[i]; Rect cr{area.x + pos[i].x, y + 8 + pos[i].y + 2, pos[i].w, 32};
        const bool bad = !validEmail(c.email); UiId id = mk(K_CHIP, rowIdx * 1000 + (uint32_t)i);
        m_gui.region(id, cr, R_CLICK);
        p.strokeRR(cr, 16, 1, bad ? th.error : th.outlineVar, th.surface); wd::tint(ui, m_gui, id, cr, 16, th.onSurface);
        wd::avatarLetter(ui, cr.x + 16, cr.y + 16, 12, upperGlyph(firstGlyph(c.display())), avatarColor(c.email));
        p.text(cr.x + 34, cr.y + (32 - p.lineHeight(font::body)) / 2, c.display(), font::body, bad ? th.error : th.onSurface, cr.w - 42);
    }
    const float ex = area.x + x, ey = y + 8 + cy + (lineH - p.lineHeight(font::bodyL)) / 2;
    r.edit.draw(p, m_gui, mk(K_FIELD, rowIdx), Rect{ex, ey, area.x + right - ex, p.lineHeight(font::bodyL)}, th, th.onSurface);
    if (m_activeRecip == &r && r.edit.focused() && !m_suggest.empty()) m_suggestRect = Rect{area.x + labelW - 8, y + rowH, area.w - labelW - 8, (float)m_suggest.size() * 56};
    wd::divider(ui, area.x, y + rowH - 1, area.w);
    return rowH;
}

void ComposeState::render(SDL_Renderer*) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    m_gui.beginFrame(); m_suggestRect = Rect{0, 0, 0, 0};
    const bool floating = ui.wide();
    const float e = easeOutCubic(m_in);
    Rect panel = ui.screen(); float safeTop = ui.safe.top;
    if (floating) {
        panel.w = std::min(680.0f, ui.w - 48); panel.h = std::min(ui.h - 80, 760.0f);
        panel.x = (ui.w - panel.w) / 2; panel.y = (ui.h - panel.h) / 2; safeTop = 0;
        p.fillRect(ui.screen(), scaleAlpha(th.scrim, e));
        m_gui.region(mk(K_PANEL), ui.screen(), R_BLOCK);
        p.pushAlpha(e); p.shadow(panel, 16, 6, th.dark); p.fillRR(panel, 16, th.surface);
        p.push(panel.x, panel.y + (1 - e) * 20); p.pushClip(Rect{0, 0, panel.w, panel.h});
    } else {
        p.push(0, (1 - e) * 60); p.pushAlpha(0.3f + 0.7f * e); p.fillRect(ui.screen(), th.surface);
    }
    const float W = panel.w, H = panel.h, bottomInset = floating ? 0 : ui.safe.bottom;
    Rect bar{0, safeTop, W, 56};
    Rect body{0, bar.y + 56, W, H - bar.y - 56 - bottomInset};

    // ---- scrolling form
    Painter* pp = &p; (void)pp;
    float y = 0;
    const float total = 8000;                 // upper bound for the scroll region; real height set below after layout
    (void)total;
    float contentTop = body.y;
    p.pushClip(body);
    m_gui.scrollRegion(mk(K_PANEL, 1), body, m_scroll);
    p.push(0, contentTop - m_scroll.offset);
    Rect area{0, 0, W, 0};
    // From
    {   const float rowH = 56; Rect r{0, y, W, rowH}; const UiId id = mk(K_FROM);
        const bool multi = m_app.backend->accounts().size() > 1;
        if (multi) { m_gui.region(id, r, R_CLICK); wd::tint(ui, m_gui, id, r, 0, th.onSurface); }
        p.text(16, y + (rowH - p.lineHeight(font::bodyL)) / 2, "From", font::bodyL, th.onSurfaceVar);
        wd::avatarLetter(ui, 84, y + rowH / 2, 12, upperGlyph(firstGlyph(m_from.display())), avatarColor(m_from.email));
        p.text(106, y + (rowH - p.lineHeight(font::bodyL)) / 2, m_from.email, font::bodyL, th.onSurface, W - 106 - 56);
        if (multi) p.icon(icon::expand_more, W - 28, y + rowH / 2, 22, th.onSurfaceVar);
        wd::divider(ui, 0, y + rowH - 1, W); y += rowH; }
    // To (+ cc/bcc toggle)
    {   float h = drawRecipRow(area.w ? area : Rect{0, 0, W, 0}, y, "To", m_to, 0);
        Rect tg{W - 48, y + 4, 44, 44}; m_gui.region(mk(K_CCTOG), tg, R_CLICK);
        p.icon(m_showCc ? icon::expand_less : icon::expand_more, W - 26, y + 26, 22, th.onSurfaceVar);
        y += h; }
    if (m_showCc) { y += drawRecipRow(Rect{0, 0, W, 0}, y, "Cc", m_cc, 1); y += drawRecipRow(Rect{0, 0, W, 0}, y, "Bcc", m_bcc, 2); }
    // Subject
    {   const float rowH = 56;
        if (m_subject.empty() && !m_subject.focused()) p.text(16, y + (rowH - p.lineHeight(font::bodyL)) / 2, "Subject", font::bodyL, th.onSurfaceVar);
        m_subject.draw(p, m_gui, mk(K_FIELD, 10), Rect{16, y + (rowH - p.lineHeight(font::bodyL)) / 2, W - 32, p.lineHeight(font::bodyL)}, th, th.onSurface);
        wd::divider(ui, 0, y + rowH - 1, W); y += rowH; }
    // schedule banner
    if (m_schedule) {
        Rect b{16, y + 8, W - 32, 40}; m_gui.region(mk(K_SCHED), b, R_CLICK);
        p.fillRR(b, 8, th.primaryContainer); p.icon(icon::schedule, b.x + 22, b.y + 20, 20, th.onPrimaryContainer);
        p.text(b.x + 44, b.y + (40 - p.lineHeight(font::bodyM)) / 2, "Scheduled: " + time::snoozeLabel(m_schedule, ui.now), font::bodyM, th.onPrimaryContainer, b.w - 60);
        y += 56;
    }
    // attachments
    if (!m_att.empty()) {
        float x = 16, ay = y + 8;
        for (size_t i = 0; i < m_att.size(); ++i) {
            float w = std::min(220.0f, W - 32); if (x + w > W - 16 && x > 16) { x = 16; ay += 48; }
            Rect r{x, ay, w, 40}; uint32_t ic; Color c; wd::fileTypeIcon(m_att[i].mime, m_att[i].name, ic, c);
            p.strokeRR(r, 12, 1, th.outlineVar, th.surface); p.icon(ic, r.x + 20, r.y + 20, 20, c);
            p.text(r.x + 38, r.y + (40 - p.lineHeight(font::body)) / 2, m_att[i].name, font::body, th.onSurface, r.w - 38 - 36);
            wd::iconButton(ui, m_gui, mk(K_ATTX, (uint32_t)i), r.x + r.w - 18, r.y + 20, icon::close, th.onSurfaceVar, 16, 32);
            x += w + 8;
        }
        y = ay + 56;
    }
    // body: at least fills the viewport so tapping blank space focuses it
    const float bodyW = W - 32;
    float bh = std::max(m_body.contentHeight(p, bodyW) + 24, body.h - y - 8);
    m_bodyY = y + 12;
    m_body.draw(p, m_gui, mk(K_FIELD, 11), Rect{16, y + 12, bodyW, bh - 12}, th, th.onSurface);
    m_gui.region(mk(K_FIELD, 12), Rect{0, y + 12 + m_body.contentHeight(p, bodyW), W, 0.01f}, 0);
    y += bh;
    m_scroll.setSizes(y + 40, body.h);
    // autocomplete dropdown (inside the scroll content, above the fields)
    if (m_suggestRect.w > 0 && !m_suggest.empty()) {
        p.shadow(m_suggestRect, 8, 4, th.dark); p.fillRR(m_suggestRect, 8, th.dark ? th.containerHigh : th.surface);
        for (size_t i = 0; i < m_suggest.size(); ++i) {
            Rect r{m_suggestRect.x, m_suggestRect.y + i * 56, m_suggestRect.w, 56}; UiId id = mk(K_SUGGEST, (uint32_t)i);
            m_gui.region(id, r, R_CLICK); wd::tint(ui, m_gui, id, r, 8, th.onSurface);
            wd::avatar(ui, r.x + 28, r.y + 28, 18, m_suggest[i], false);
            p.text(r.x + 60, r.y + 10, m_suggest[i].display(), font::bodyM, th.onSurface, r.w - 72);
            p.text(r.x + 60, r.y + 30, m_suggest[i].email, font::caption, th.onSurfaceVar, r.w - 72);
        }
    }
    p.pop(); p.popClip();

    // ---- app bar
    p.fillRect(Rect{0, 0, W, bar.y + 56}, th.surface);
    wd::iconButton(ui, m_gui, mk(K_BACK), 28, bar.y + 28, icon::back, th.onSurface);
    p.text(64, bar.y + (56 - p.lineHeight(font::titleL)) / 2, m_isReply ? "Reply" : "Compose", font::titleL, th.onSurface);
    float x = W - 28;
    wd::iconButton(ui, m_gui, mk(K_MORE), x, bar.y + 28, icon::more, th.onSurface); x -= 44;
    wd::iconButton(ui, m_gui, mk(K_SEND), x, bar.y + 28, m_schedule ? icon::schedule : icon::send, th.primary, 24); x -= 44;
    wd::iconButton(ui, m_gui, mk(K_ATTACH), x, bar.y + 28, icon::attach, th.onSurface);
    wd::divider(ui, 0, bar.y + 55, W);

    if (floating) { p.popClip(); p.pop(); p.popAlpha(); } else { p.popAlpha(); p.pop(); }
}

} // namespace om
