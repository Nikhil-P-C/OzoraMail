#include "screens/ThreadState.h"
#include "core/Files.h"

namespace om {

enum : uint32_t { K_BACK = 1, K_ACTION, K_SAVE };

ThreadState::ThreadState(MailApp& a, Id id, Folder from) : Screen(a), m_id(std::move(id)), m_from(from) {
    Name = "thread";
    app.backend->setRead({m_id}, true);
    load();
}

void ThreadState::load() {
    m_rev = app.backend->revision();
    m_ok = app.backend->getThread(m_id, m_thread);
    m_wrap.clear();
}

void ThreadState::save(int mi, int ai) {
    std::string name, data, res;
    if (!app.backend->attachmentData(m_id, ai, name, data)) { app.toast("STILL DOWNLOADING - TRY AGAIN IN A MOMENT"); return; }
    if (files::saveDownload(name, data, res)) { const size_t a = res.find("Android/"); app.toast("SAVED: " + (a == std::string::npos ? res : res.substr(a)), "", {}, 6.0f); } else app.toast(res, "", {}, 5.0f);
    (void)mi;
}

static const char* label(Folder f, int which) {
    static const char* L[4][2] = {{"ARCHIVE", "SPAM"}, {"INBOX", "SPAM"}, {"NOT SPAM", "DELETE"}, {"", ""}};
    return L[(int)f][which];
}

void ThreadState::run(int action) {
    if (!m_ok) return;
    const std::vector<Id> ids{m_id};
    const Folder f = m_thread.s.folder;
    if (action == 0) { app.reply(m_id); return; }
    if (f == Folder::Sent) return;
    if (f == Folder::Spam && action == 2) {                    // delete forever: press twice
        if (m_armLeft <= 0) { m_armLeft = 3.0f; app.toast("PRESS DELETE AGAIN TO REMOVE IT FOR GOOD", "", {}, 3.0f); return; }
        app.backend->deleteForever(ids); app.toast("DELETED"); app.popState(); return;
    }
    if (action == 2) app.move(ids, "MARKED AS SPAM", [&](MailBackend& b) { b.markSpam(ids); });
    else if (f == Folder::Inbox) app.move(ids, "ARCHIVED", [&](MailBackend& b) { b.archive(ids); });
    else app.move(ids, "MOVED TO INBOX", [&](MailBackend& b) { b.moveToInbox(ids); });
    app.popState();
}

bool ThreadState::handle(SDL_Event& e) {
    if (isBack(e) || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_BACKSPACE)) { app.popState(); return true; }
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !ctrl(e)) {
        switch (e.key.key) {
            case SDLK_R: run(0); return true;
            case SDLK_A: run(1); return true;
            case SDLK_S: run(2); return true;
            default: break;
        }
    }
    if (e.type == SDL_EVENT_KEY_DOWN) {
        const float page = std::max(80.0f, m_scroll.view - 60);
        switch (e.key.key) {
            case SDLK_DOWN: m_scroll.wheel(60); return true;
            case SDLK_UP: m_scroll.wheel(-60); return true;
            case SDLK_PAGEDOWN: case SDLK_SPACE: m_scroll.wheel(page); return true;
            case SDLK_END: m_scroll.scrollTo(m_scroll.maxOffset(), false); return true;
            case SDLK_HOME: m_scroll.scrollTo(0, false); return true;
            case SDLK_PAGEUP: m_scroll.wheel(-page); return true;
            default: break;
        }
    }
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        switch (e.gbutton.button) {
            case SDL_GAMEPAD_BUTTON_DPAD_DOWN: m_scroll.wheel(80); return true;
            case SDL_GAMEPAD_BUTTON_DPAD_UP: m_scroll.wheel(-80); return true;
            case SDL_GAMEPAD_BUTTON_SOUTH: run(0); return true;
            case SDL_GAMEPAD_BUTTON_WEST: run(1); return true;
            case SDL_GAMEPAD_BUTTON_NORTH: run(2); return true;
            default: break;
        }
    }
    return gui.handle(e);
}

void ThreadState::tick(float dt) {
    m_scroll.update(dt);
    if (m_armLeft > 0) m_armLeft -= dt;
    if (app.backend->revision() != m_rev) load();
    UiEvent ev;
    while (gui.pop(ev)) {
        if (ev.type != UiEvType::Click) continue;
        if (kindOf(ev.id) == K_BACK) app.popState();
        else if (kindOf(ev.id) == K_ACTION) run((int)indexOf(ev.id));
        else if (kindOf(ev.id) == K_SAVE) save((int)(indexOf(ev.id) >> 8), (int)(indexOf(ev.id) & 255));
    }
}

void ThreadState::draw(Painter& p) {
    const Look& L = app.look; const View& v = app.view;
    const float colX = v.colX(), colW = v.colW(), cx = colX + colW / 2;
    float y = v.safeT + 14;

    // ---- top bar: BACK and where we came from ----
    {
        const Font f = font::label; const float lh = p.lineHeight(f), w = p.spacedWidth("< BACK", f, 0.2f) + 24;
        const Rect b{colX, y - 6, w, lh + 12};
        gui.region(mk(K_BACK), b);
        const bool hot = gui.hovered(mk(K_BACK)) || gui.pressed(mk(K_BACK));
        if (hot) p.glow(Rect{b.x - 30, b.y - 20, b.w + 60, b.h + 40}, L.core, 0.3f);
        p.shadowSpaced(colX + 12, y, "< BACK", f, hot ? L.hot : L.accent, 0.2f);
        const std::string where = (m_ok && m_thread.s.scope != PERSONAL ? m_thread.s.scope : std::string("personal")) + "  -  " + folderName(m_ok ? m_thread.s.folder : m_from);
        std::string up; for (char c : where) up += (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
        p.textRight(colX + colW, y + 2, up, font::tiny, L.D(1));
        y += lh + 22;
    }
    if (!m_ok) { p.spacedCenter(cx, y + 60, "THIS CONVERSATION IS GONE", font::label, L.D(1), 0.2f); return; }

    // ---- scrolling content: subject, actions, messages ----
    const Rect view{0, y, v.w, v.h - y};
    p.pushClip(view);
    gui.scrollRegion(view, m_scroll);
    p.push(0, y - std::round(m_scroll.offset));
    float cy = 0;

    const Font sf = font::title;
    const auto lines = p.wrap(m_thread.s.subject, sf, colW - 4, 4);
    const float slh = p.lineHeight(sf) + 2;
    p.glow(Rect{colX - 60, -10, colW + 120, (float)lines.size() * slh + 50}, L.core, 0.18f + 0.06f * L.pulse);
    for (const std::string& ln : lines) { p.shadowText(colX, cy, ln, sf, L.accent); cy += slh; }
    cy += 6;
    p.hfade(Rect{colX, cy, colW, 1}, L.A(0.4f), L.A(0)); cy += 14;

    // action buttons (REPLY + two folder actions), flowing onto a second line on narrow screens
    {
        const Folder f = m_thread.s.folder;
        const char* names[3] = {"REPLY", label(f, 0), (f == Folder::Spam && m_armLeft > 0) ? "SURE?" : label(f, 1)};
        const float bh = 40, gap = 10; float x = colX, rowY = cy;
        for (int i = 0; i < (f == Folder::Sent ? 1 : 3); ++i) {
            const float w = std::max(104.0f, p.spacedWidth(names[i], font::label, 0.2f) + 40);
            if (x + w > colX + colW + 0.5f && x > colX) { x = colX; rowY += bh + gap; }
            const Rect b{x, rowY, w, bh};
            const UiId id = mk(K_ACTION, i);
            gui.region(id, b);
            L.button(p, b, names[i], i == 0, gui.hovered(id) || gui.pressed(id), false);
            x += w + gap;
        }
        cy = rowY + bh + 18;
    }

    // messages
    const Font bf = font::text, nf = font::row;
    const float pad = 16, inner = colW - 2 * pad, blh = p.lineHeight(bf) + 5;
    for (size_t mi = 0; mi < m_thread.messages.size(); ++mi) {
        const Message& m = m_thread.messages[mi];
        if (m_wrap.size() != m_thread.messages.size() || m_wrapW != inner) { m_wrap.assign(m_thread.messages.size(), {}); m_wrapW = inner; }
        if (m_wrap[mi].empty() && !m.body.empty()) m_wrap[mi] = p.wrap(m.body, bf, inner);
        const std::vector<std::string>& body = m_wrap[mi];
        std::string to; for (size_t i = 0; i < m.to.size(); ++i) to += (i ? ", " : "") + m.to[i].display();
        std::string cc; for (size_t i = 0; i < m.cc.size(); ++i) cc += (i ? ", " : "") + m.cc[i].display();
        const float h = pad + p.lineHeight(nf) + 4 + p.lineHeight(font::tiny) + (cc.empty() ? 0 : p.lineHeight(font::tiny) + 2) + 12 + 1 + 12
                      + (float)body.size() * blh + (m.attachments.empty() ? 0 : 14 + (float)m.attachments.size() * 36) + pad;
        const Rect r{colX, cy, colW, h};
        if (mi + 1 == m_thread.messages.size()) m_lastTop = cy;
        // only paint what is visible
        if (cy + h >= m_scroll.offset - 10 && cy <= m_scroll.offset + view.h + 10) {
            L.panel(p, r, m.unread ? 0.5f : 0.25f, 0.62f);
            float ty = cy + pad;
            L.bullet(p, colX + pad + 4, ty + p.lineHeight(nf) / 2, m.unread, 4);
            const std::string when = time::fullDate(m.date);
            const float ww = p.textWidth(when, font::tiny);
            p.shadowText(colX + pad + 16, ty, m.from.display(), nf, L.accent, inner - 16 - ww - 10);
            p.text(colX + colW - pad - ww, ty + 4, when, font::tiny, L.D(1));
            ty += p.lineHeight(nf) + 4;
            p.text(colX + pad + 16, ty, "TO  " + to, font::tiny, L.D(1), inner - 16);
            ty += p.lineHeight(font::tiny);
            if (!cc.empty()) { ty += 2; p.text(colX + pad + 16, ty, "CC  " + cc, font::tiny, L.D(1), inner - 16); ty += p.lineHeight(font::tiny); }
            ty += 12;
            p.hfade(Rect{colX + pad, ty, inner, 1}, L.A(0.3f), L.A(0.05f)); ty += 13;
            {   // only the visible lines are drawn (long mails stay cheap)
                const int first = std::max(0, (int)((m_scroll.offset - 20 - ty) / blh)), last = std::min((int)body.size(), (int)((m_scroll.offset + view.h + 20 - ty) / blh) + 1);
                for (int li = first; li < last; ++li) if (!body[li].empty()) p.text(colX + pad, ty + li * blh, body[li], bf, L.A(0.88f));
                ty += (float)body.size() * blh;
            }
            if (!m.attachments.empty()) {
                ty += 14;
                for (size_t ai = 0; ai < m.attachments.size(); ++ai) {
                    const Attachment& a = m.attachments[ai];
                    const std::string sz = time::shortSize(a.size);
                    const float bw = 64, bh = 26; const Rect sb{colX + colW - pad - bw, ty, bw, bh};
                    const UiId sid = mk(K_SAVE, (uint32_t)(mi * 256 + std::min<size_t>(ai, 255)));
                    gui.region(sid, sb);
                    const bool hot = gui.hovered(sid) || gui.pressed(sid);
                    p.fillRect(sb, hot ? L.C(0.3f) : Color{0, 0, 0, 150}); p.strokeRect(sb, hot ? L.A(1) : L.A(0.55f));
                    p.spacedCenter(sb.x + bw / 2, sb.y + (bh - p.lineHeight(font::tiny)) / 2, "SAVE", font::tiny, L.accent, 0.15f);
                    p.diamond(colX + pad + 4, ty + 13, 3.2f, L.A(1));
                    const float sw = p.textWidth(sz, font::textS);
                    p.text(colX + pad + 16, ty + 4, a.name, font::textS, L.A(0.85f), inner - 16 - bw - sw - 24);
                    p.textRight(sb.x - 10, ty + 4, sz, font::textS, L.D(1));
                    ty += 36;
                }
            }
        }
        cy += h + 12;
    }
    cy += 24 + v.safeB;
    p.pop(); p.popClip();

    m_scroll.setSizes(cy, view.h);
    if (!m_placed) {                                        // open on the newest message, like a chat
        m_placed = true;
        if (m_thread.messages.size() > 1) m_scroll.scrollTo(std::min(m_lastTop - 12, m_scroll.maxOffset()), false);
    }
}

} // namespace om
