#include "screens/SearchState.h"
#include "backend/SearchQuery.h"

namespace om {

struct Chip { const char* label; const char* token; uint32_t icon; };
static const Chip kChips[] = {{"Unread", "is:unread", icon::mark_unread}, {"Starred", "is:starred", icon::star_border}, {"Attachments", "has:attachment", icon::attach},
                              {"Last 7 days", "newer_than:7d", icon::calendar}, {"From me", "from:me", icon::send}, {"Important", "is:important", icon::important_outline},
                              {"Inbox", "in:inbox", icon::inbox}, {"Trash", "in:trash", icon::trash}};
static const char* kOps[] = {"from:", "to:", "subject:", "has:attachment", "is:unread", "is:starred", "label:", "before:2026/12/01", "older_than:30d", "filename:pdf"};

SearchState::SearchState(MailApp& app, std::string initial) : m_app(app), m_gui(app.painter) {
    Name = "search"; m_chips.horizontal = true;
    m_edit.font = font::bodyL; m_edit.hint = "Search in mail"; m_edit.setText(initial);
    m_edit.onSubmit = [this] { submit(); };
    m_edit.onChange = [this] { runQuery(); };
    runQuery();
}

void SearchState::runQuery() {
    const std::string q = trim(m_edit.text());
    m_lastQuery = m_edit.text(); m_rev = m_app.backend->revision();
    m_results.clear(); m_people.clear();
    if (!q.empty()) { ListRequest r; r.query = q; m_results = m_app.backend->listThreads(r); }
    // suggest people for the word being typed (no operator yet)
    const std::string t = m_edit.text();
    size_t sp = t.find_last_of(' '); std::string word = sp == std::string::npos ? t : t.substr(sp + 1);
    if (word.size() >= 2 && word.find(':') == std::string::npos) m_people = m_app.backend->suggestContacts(word, 4);
    m_scroll.scrollTo(0, false);
}
void SearchState::submit() { m_app.backend->addRecentSearch(m_edit.text()); m_gui.setFocus(nullptr); }

void SearchState::update(float dt) {
    m_in = approach(m_in, 1.0f, 22.0f, dt); m_gui.update(dt);
    if (m_first) { m_first = false; m_gui.setFocus(&m_edit); }
    if (m_app.backend->revision() != m_rev) runQuery();
    UiEvent ev;
    while (m_gui.pop(ev)) {
        if (ev.type != UiEvType::Click) continue;
        const uint32_t k = kindOf(ev.id), i = indexOf(ev.id);
        switch (k) {
            case K_BACK: m_app.popState(); return;
            case K_CLEAR: m_edit.clear(); m_gui.setFocus(&m_edit); break;
            case K_CHIP: setQuery(queryToggleToken(m_edit.text(), kChips[i].token)); break;
            case K_RECENT: { auto r = m_app.backend->recentSearches(); if (i < r.size()) { setQuery(r[i]); m_gui.setFocus(nullptr); } break; }
            case K_RECENTX: break;
            case K_CLEARALL: m_app.backend->clearRecentSearches(); break;
            case K_HINT: { std::string t = m_edit.text(); if (!t.empty() && t.back() != ' ') t += ' '; setQuery(t + kOps[i]); m_gui.setFocus(&m_edit); break; }
            case K_PERSON: if (i < m_people.size()) {
                std::string t = m_edit.text(); size_t sp = t.find_last_of(' '); std::string head = sp == std::string::npos ? "" : t.substr(0, sp + 1);
                setQuery(head + "from:" + m_people[i].email + " "); m_gui.setFocus(&m_edit);
            } break;
            case K_RESULT: if (i < m_results.size()) { m_app.backend->addRecentSearch(m_edit.text()); std::vector<Id> ids; for (auto& t : m_results) ids.push_back(t.id); m_app.openThread(m_results[i].id, ids); } break;
            case K_RSTAR: if (i < m_results.size()) m_app.backend->setStarred({m_results[i].id}, !m_results[i].starred); break;
        }
    }
}

bool SearchState::handleEvents(SDL_Event& e) {
    if (fw::input::IsBackKey(e) || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) { m_app.popState(); return true; }
    m_gui.handle(e); return true;
}

void SearchState::render(SDL_Renderer*) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    m_gui.beginFrame();
    const float e = easeOutCubic(m_in);
    p.pushAlpha(0.2f + 0.8f * e);
    p.fillRect(ui.screen(), th.surface);
    const float cw = ui.wide() ? std::min(ui.w, 720.0f) : ui.w, x0 = (ui.w - cw) / 2;
    float y = ui.safe.top + 8;
    // ---- list (drawn first, chrome on top)
    const float chipsY = y + 60, listY = chipsY + 48;
    Rect area{x0, listY, cw, ui.h - listY};
    const bool empty = trim(m_edit.text()).empty();
    float contentH = 0;
    auto recents = m_app.backend->recentSearches();
    const float rowH = 80;
    if (empty) contentH = (recents.empty() ? 0 : 48 + recents.size() * 56 + 8) + 48 + 180;
    else contentH = m_people.size() * 56 + (m_results.empty() ? 0 : 36 + m_results.size() * rowH) + 24;
    m_scroll.setSizes(contentH, area.h);
    m_gui.scrollRegion(mk(K_LIST), area, m_scroll);
    p.pushClip(area); p.push(x0, listY - m_scroll.offset);
    float yy = 0; const float w = cw;
    if (empty) {
        if (!recents.empty()) {
            p.text(16, yy + 14, "Recent searches", font::label, th.onSurfaceVar);
            Rect ca{w - 120, yy + 4, 112, 32}; m_gui.region(mk(K_CLEARALL), ca, R_CLICK); p.textRight(w - 16, yy + 12, "Clear all", font::captionM, th.primary);
            yy += 48;
            for (size_t i = 0; i < recents.size(); ++i) {
                Rect r{0, yy, w, 56}; UiId id = mk(K_RECENT, (uint32_t)i); m_gui.region(id, r, R_CLICK); wd::tint(ui, m_gui, id, r, 0, th.onSurface);
                p.icon(icon::history, 36, yy + 28, 22, th.onSurfaceVar); p.text(68, yy + (56 - p.lineHeight(font::bodyL)) / 2, recents[i], font::bodyL, th.onSurface, w - 100);
                yy += 56;
            }
            yy += 8;
        }
        p.text(16, yy + 14, "Search tips", font::label, th.onSurfaceVar); yy += 44;
        float x = 16, cy = yy;
        for (size_t i = 0; i < sizeof kOps / sizeof *kOps; ++i) {
            float cwid = wd::chipWidth(ui, kOps[i], 0, 0); if (x + cwid > w - 16 && x > 16) { x = 16; cy += 44; }
            wd::chip(ui, m_gui, mk(K_HINT, (uint32_t)i), x, cy, kOps[i], false); x += cwid + 8;
        }
    } else {
        for (size_t i = 0; i < m_people.size(); ++i) {
            Rect r{0, yy, w, 56}; UiId id = mk(K_PERSON, (uint32_t)i); m_gui.region(id, r, R_CLICK); wd::tint(ui, m_gui, id, r, 0, th.onSurface);
            wd::avatar(ui, 36, yy + 28, 18, m_people[i], false);
            p.text(68, yy + 9, "From: " + m_people[i].display(), font::bodyM, th.onSurface, w - 88); p.text(68, yy + 31, m_people[i].email, font::caption, th.onSurfaceVar, w - 88);
            yy += 56;
        }
        if (m_results.empty()) { p.push(0, 0); wd::emptyState(ui, Rect{0, yy + 20, w, 300}, icon::search, "No results", "Try different words or fewer filters."); p.pop(); }
        else {
            p.text(16, yy + 10, std::to_string(m_results.size()) + (m_results.size() == 1 ? " result" : " results"), font::label, th.onSurfaceVar); yy += 36;
            const int first = std::max(0, (int)std::floor((m_scroll.offset - yy) / rowH)), last = std::min((int)m_results.size() - 1, (int)std::ceil((m_scroll.offset + area.h - yy) / rowH));
            for (int i = first; i <= last; ++i) {
                const ThreadSummary& t = m_results[i]; float ry = yy + i * rowH; Rect r{0, ry, w, rowH}; UiId id = mk(K_RESULT, (uint32_t)i);
                m_gui.region(id, r, R_CLICK); wd::tint(ui, m_gui, id, r, 0, th.onSurface);
                wd::avatar(ui, 36, ry + 32, 20, t.lastFrom, false);
                p.textRight(w - 16, ry + 15, time::listTime(t.date, ui.now), t.unread ? font::captionM : font::caption, t.unread ? th.onSurface : th.onSurfaceVar);
                p.text(72, ry + 12, t.senders, t.unread ? font::bodyM : font::body, th.onSurface, w - 72 - 90);
                p.text(72, ry + 34, t.subject, t.unread ? font::bodyM : font::body, th.onSurface, w - 72 - 52);
                p.text(72, ry + 55, t.snippet, font::body, th.onSurfaceVar, w - 72 - 52);
                m_gui.region(mk(K_RSTAR, (uint32_t)i), Rect{w - 52, ry + 38, 44, 40}, R_CLICK);
                p.icon(t.starred ? icon::star : icon::star_border, w - 28, ry + 56, 22, t.starred ? th.star : th.outline);
            }
        }
    }
    p.pop(); p.popClip();
    // ---- chrome: search field + chips
    p.fillRect(Rect{0, 0, ui.w, listY}, th.surface);
    Rect bar{x0 + 12, y, cw - 24, 52};
    p.fillRR(bar, 26, th.container);
    wd::iconButton(ui, m_gui, mk(K_BACK), bar.x + 26, bar.y + 26, icon::back, th.onSurface);
    m_edit.draw(p, m_gui, mk(K_LIST, 1), Rect{bar.x + 56, bar.y + (52 - p.lineHeight(font::bodyL)) / 2, bar.w - 56 - 52, p.lineHeight(font::bodyL)}, th, th.onSurface);
    if (!m_edit.empty()) wd::iconButton(ui, m_gui, mk(K_CLEAR), bar.x + bar.w - 26, bar.y + 26, icon::close, th.onSurfaceVar);
    float total = 0; for (auto& c : kChips) total += wd::chipWidth(ui, c.label, c.icon, 0) + 8;
    Rect chipArea{x0, chipsY, cw, 40}; m_chips.setSizes(total + 24, chipArea.w);
    m_gui.scrollRegion(mk(K_LIST, 2), chipArea, m_chips);
    p.pushClip(chipArea); p.push(x0 - m_chips.offset, chipsY);
    float cx = 16;
    for (size_t i = 0; i < sizeof kChips / sizeof *kChips; ++i) cx += wd::chip(ui, m_gui, mk(K_CHIP, (uint32_t)i), cx, 4, kChips[i].label, queryHasToken(m_edit.text(), kChips[i].token), kChips[i].icon) + 8;
    p.pop(); p.popClip();
    wd::divider(ui, 0, listY - 1, ui.w);
    p.popAlpha();
}

} // namespace om
