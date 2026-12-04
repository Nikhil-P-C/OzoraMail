#include "screens/InboxState.h"

namespace om {

InboxState::InboxState(MailApp& app) : m_app(app), m_gui(app.painter), m_nav(app), m_view(app) {
    Name = "inbox";
    m_cat = app.prefs.categoryTabs ? 0 : -1;
    reload();
}

int InboxState::prefsHash() const {
    const Prefs& p = m_app.prefs;
    return p.inboxType | (p.categoryTabs << 4) | (p.catSocial << 5) | (p.catPromotions << 6) | (p.catUpdates << 7) | (p.catForums << 8) | (p.density << 9);
}

void InboxState::reload() {
    ListRequest req; req.labelId = m_label;
    req.category = (m_label == sys::INBOX && m_app.prefs.categoryTabs) ? m_cat : (m_label == sys::INBOX ? m_cat : -1);
    if (m_label == sys::INBOX && m_app.prefs.categoryTabs && m_cat < 0) req.category = 0;
    m_threads = m_app.backend->listThreads(req);
    if (m_label == sys::INBOX && m_cat < 0 && !m_app.prefs.categoryTabs) { /* plain inbox: everything */ }
    // "inbox type": surface important / unread / starred first
    if (m_label == sys::INBOX && m_app.prefs.inboxType > 0) {
        const int t = m_app.prefs.inboxType;
        std::stable_partition(m_threads.begin(), m_threads.end(), [t](const ThreadSummary& s) { return t == 1 ? s.important : t == 2 ? s.unread : s.starred; });
    }
    m_rev = m_app.backend->revision(); m_prefsHash = prefsHash();
    // drop selections that no longer exist
    for (auto it = m_sel.begin(); it != m_sel.end();) { bool found = false; for (auto& t : m_threads) if (t.id == *it) { found = true; break; } if (!found) it = m_sel.erase(it); else ++it; }
}

void InboxState::setMailbox(const Id& label, int category) {
    m_label = label; m_cat = category; if (label == sys::INBOX && category < 0 && m_app.prefs.categoryTabs) m_cat = 0;
    m_sel.clear(); m_scroll.scrollTo(0, false); m_view.close(); reload();
}

std::vector<ThreadSummary> InboxState::selected() const {
    std::vector<ThreadSummary> v; for (auto& t : m_threads) if (m_sel.count(t.id)) v.push_back(t); return v;
}
std::vector<Id> InboxState::selectedIds() const { std::vector<Id> v; for (auto& t : m_threads) if (m_sel.count(t.id)) v.push_back(t.id); return v; }

void InboxState::toggleSelect(int i) {
    if (i < 0 || i >= (int)m_threads.size()) return;
    const Id& id = m_threads[i].id;
    if (!m_sel.erase(id)) m_sel.insert(id);
}

void InboxState::openRow(int i) {
    if (i < 0 || i >= (int)m_threads.size()) return;
    const ThreadSummary& t = m_threads[i];
    if (m_label == sys::DRAFT && !t.hasDraft) return;
    if (m_label == sys::DRAFT) {
        Thread th; if (m_app.backend->getThread(t.id, th)) for (auto& m : th.messages) if (m.isDraft) { m_app.editDraft(m.id); return; }
        return;
    }
    m_cursor = i;
    if (m_app.ui.wide()) m_view.open(t.id); else m_app.openThread(t.id, listIds());
}

void InboxState::openDrawer() {
    m_app.pushOverlay(std::make_unique<DrawerOverlay>(m_app, m_label, m_cat, [this](const NavTarget& t) { handleNav(t); }));
}

void InboxState::handleNav(const NavTarget& t) {
    if (t.settings) { m_app.openSettings(); return; }
    if (t.help) { m_app.showModal(std::make_unique<AlertModal>(m_app, "Help & feedback", "Ozora Mail is a front-end built on the Ozora 2D framework. Connect your own mail engine through the MailBackend interface.", "OK", nullptr, "")); return; }
    if (t.createLabel) {
        m_app.showModal(std::make_unique<PromptModal>(m_app, "New label", "Label name", "", "Create", [this](const std::string& n) {
            static const uint32_t pal[] = {0x4285F4, 0x0F9D58, 0xF4B400, 0xE91E63, 0x9C27B0, 0x00ACC1, 0xFF7043};
            m_app.backend->createLabel(n, hex(pal[fnv1a(n) % 7])); m_app.snack("Label \"" + n + "\" created");
        }));
        return;
    }
    setMailbox(t.label, t.category);
}

void InboxState::performSwipe(int i, int dir) {
    if (i < 0 || i >= (int)m_threads.size()) return;
    const ThreadSummary s = m_threads[i];
    const SwipeAction a = (SwipeAction)(dir > 0 ? m_app.prefs.swipeRight : m_app.prefs.swipeLeft);
    if (a == SwipeAction::None) { m_gui.resetSwipe(fnv1a(s.id)); return; }
    Act act = swipeToAct(a, s);
    if (m_label == sys::TRASH && act == Act::Trash) act = Act::DeleteForever;
    const uint32_t key = fnv1a(s.id);
    const bool removes = act == Act::Archive || act == Act::Trash || act == Act::DeleteForever;
    runAct(m_app, act, {s.id}, m_label, nullptr);
    if (!removes) m_gui.resetSwipe(key);
    if (m_view.isOpen() && m_view.id() == s.id && removes) m_view.close();
}

// ============================================================ update / events ==========================================
void InboxState::update(float dt) {
    m_gui.update(dt); m_view.update(dt);
    if (m_app.backend->revision() != m_rev || prefsHash() != m_prefsHash) reload();
    if (m_view.isOpen() && m_view.gone()) m_view.close();

    // pull to refresh: released while pulled far enough
    if (m_scroll.dragging) { m_pullMax = std::max(m_pullMax, m_scroll.overscroll()); m_wasDragging = true; }
    else if (m_wasDragging) { if (m_pullMax > 60) m_app.backend->requestSync(); m_pullMax = 0; m_wasDragging = false; }
    // FAB label collapses while scrolling down, returns when scrolling up / at top
    float d = m_scroll.offset - m_lastOffset; m_lastOffset = m_scroll.offset;
    float target = m_fab > 0.5f ? 1.0f : 0.0f;
    if (m_scroll.offset < 8 || d < -3) target = 1; else if (d > 3) target = 0;
    m_fab = approach(m_fab, target, 14.0f, dt);

    UiEvent ev; NavTarget nt;
    while (m_gui.pop(ev)) {
        if (m_nav.resolve(ev, nt)) { handleNav(nt); continue; }
        if (m_view.onEvent(ev)) continue;
        const uint32_t k = kindOf(ev.id), i = indexOf(ev.id);
        if (threadbar::handle(m_app, ev, m_view.summary(), m_label, [this] { m_view.close(); }, [this] { m_view.close(); },
                              [this](int dlt) { auto it = std::find_if(m_threads.begin(), m_threads.end(), [&](auto& t) { return t.id == m_view.id(); });
                                                if (it == m_threads.end()) return; long idx = (it - m_threads.begin()) + dlt; if (idx >= 0 && idx < (long)m_threads.size()) openRow((int)idx); })) continue;
        switch (k) {
            case K_THREAD:
                if (ev.type == UiEvType::Click) { if (!m_sel.empty()) toggleSelect((int)i); else openRow((int)i); }
                else if (ev.type == UiEvType::LongPress || ev.type == UiEvType::ContextClick) toggleSelect((int)i);
                else if (ev.type == UiEvType::SwipeCommit) performSwipe((int)i, ev.dir);
                break;
            case K_AVATAR: if (ev.type == UiEvType::Click) toggleSelect((int)i); break;
            case K_STAR: if (ev.type == UiEvType::Click && i < m_threads.size()) m_app.backend->setStarred({m_threads[i].id}, !m_threads[i].starred); break;
            case K_TAB: if (ev.type == UiEvType::Click) { m_cat = (int)i; m_scroll.scrollTo(0, false); reload(); } break;
            case K_SEARCH: if (ev.type == UiEvType::Click) m_app.openSearch(""); break;
            case K_MENU: if (ev.type == UiEvType::Click) openDrawer(); break;
            case K_ACCT: if (ev.type == UiEvType::Click) showAccountSwitcher(m_app, ev.x + 24, ev.y + 8); break;
            case K_FAB: { Draft d; const Account a = m_app.backend->accounts()[m_app.backend->currentAccount()]; d.from = Person{a.name, a.email}; m_app.applySignature(d); m_app.compose(d, false); break; }
            case K_PANECLOSE: m_view.close(); break;
            case K_BANNER: {
                const Id lab = m_label;
                m_app.showModal(std::make_unique<AlertModal>(m_app, lab == sys::TRASH ? "Empty Trash?" : "Delete all spam?", "These conversations will be permanently deleted.", "Delete forever",
                                                             [this, lab] { m_app.backend->emptyFolder(lab); m_app.snack("Done"); }, "Cancel", true));
                break;
            }
            case K_SEL: {
                auto sel = selected(); auto ids = selectedIds(); auto done = [this] { clearSelection(); };
                switch (i) {
                    case 0: clearSelection(); break;
                    case 1: runAct(m_app, Act::Archive, ids, m_label, done); break;
                    case 2: runAct(m_app, m_label == sys::TRASH ? Act::DeleteForever : Act::Trash, ids, m_label, done); break;
                    case 3: { bool anyUnread = false; for (auto& s : sel) anyUnread |= s.unread; runAct(m_app, anyUnread ? Act::MarkRead : Act::MarkUnread, ids, m_label, done); break; }
                    case 4: showOverflow(m_app, sel, m_label, ev.x + 8, ev.y + 8, done, [this] { for (auto& t : m_threads) m_sel.insert(t.id); }); break;
                }
                break;
            }
        }
    }
}

bool InboxState::handleEvents(SDL_Event& e) {
    if (fw::input::IsPointerDown(e)) m_cursor = -1;                       // pointer input retires the keyboard cursor
    if (fw::input::IsBackKey(e) || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) {
        if (!m_sel.empty()) clearSelection();
        else if (m_view.isOpen()) m_view.close();
        else if (m_label != sys::INBOX) setMailbox(sys::INBOX, m_app.prefs.categoryTabs ? 0 : -1);
        else if (e.key.key != SDLK_ESCAPE) m_app.back();
        return true;
    }
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !m_gui.focus()) {
        const bool shift = e.key.mod & SDL_KMOD_SHIFT, ctrl = e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI);
        if (!ctrl) {
            auto target = [&]() -> std::vector<Id> { if (!m_sel.empty()) return selectedIds(); if (m_view.isOpen()) return {m_view.id()}; if (m_cursor >= 0 && m_cursor < (int)m_threads.size()) return {m_threads[m_cursor].id}; return {}; };
            switch (e.key.key) {
                case SDLK_C: { Draft d; const Account a = m_app.backend->accounts()[m_app.backend->currentAccount()]; d.from = Person{a.name, a.email}; m_app.applySignature(d); m_app.compose(d, false); return true; }
                case SDLK_SLASH: m_app.openSearch(""); return true;
                case SDLK_J: if (m_cursor + 1 < (int)m_threads.size()) { ++m_cursor; m_scroll.ensureVisible(m_cursor * rowHeight(), (m_cursor + 1) * rowHeight(), 0); } return true;
                case SDLK_K: if (m_cursor > 0) { --m_cursor; m_scroll.ensureVisible(m_cursor * rowHeight(), (m_cursor + 1) * rowHeight(), 0); } return true;
                case SDLK_O: case SDLK_RETURN: if (m_cursor >= 0) openRow(m_cursor); return true;
                case SDLK_X: if (m_cursor >= 0) toggleSelect(m_cursor); return true;
                case SDLK_E: { auto t = target(); if (!t.empty()) runAct(m_app, Act::Archive, t, m_label, [this] { clearSelection(); m_view.close(); }); return true; }
                case SDLK_3: if (shift) { auto t = target(); if (!t.empty()) runAct(m_app, Act::Trash, t, m_label, [this] { clearSelection(); m_view.close(); }); return true; } break;
                case SDLK_S: { auto t = target(); if (!t.empty() && m_cursor >= 0 && m_cursor < (int)m_threads.size()) m_app.backend->setStarred(t, !m_threads[m_cursor].starred); return true; }
                case SDLK_I: if (shift) { auto t = target(); if (!t.empty()) runAct(m_app, Act::MarkRead, t, m_label); return true; } break;
                case SDLK_U: if (shift) { auto t = target(); if (!t.empty()) runAct(m_app, Act::MarkUnread, t, m_label); return true; } break;
                default: break;
            }
        }
    }
    m_gui.handle(e);
    return true;
}

// ============================================================ drawing ==================================================
void InboxState::drawTopBar(Rect r, bool showMenu) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    if (!m_sel.empty()) {
        p.fillRect(Rect{r.x, r.y - 8, r.w, r.h + 16}, th.surface);
        p.fillRR(r, r.h / 2, th.selected);
        wd::iconButton(ui, m_gui, mk(K_SEL, 0), r.x + 26, r.y + r.h / 2, icon::close, th.onSurface);
        p.text(r.x + 54, r.y + (r.h - p.lineHeight(font::title)) / 2, std::to_string(m_sel.size()), font::title, th.onSurface);
        auto sel = selected(); bool anyUnread = false; for (auto& s : sel) anyUnread |= s.unread;
        float x = r.x + r.w - 26;
        wd::iconButton(ui, m_gui, mk(K_SEL, 4), x, r.y + r.h / 2, icon::more, th.onSurface); x -= 42;
        wd::iconButton(ui, m_gui, mk(K_SEL, 3), x, r.y + r.h / 2, anyUnread ? icon::mark_read : icon::mark_unread, th.onSurface); x -= 42;
        wd::iconButton(ui, m_gui, mk(K_SEL, 2), x, r.y + r.h / 2, m_label == sys::TRASH ? icon::delete_forever : icon::trash, th.onSurface); x -= 42;
        wd::iconButton(ui, m_gui, mk(K_SEL, 1), x, r.y + r.h / 2, icon::archive, th.onSurface);
        return;
    }
    p.fillRR(r, r.h / 2, th.container);
    m_gui.region(mk(K_SEARCH), Rect{r.x + 48, r.y, r.w - 48 - 56, r.h}, R_CLICK);
    wd::tint(ui, m_gui, mk(K_SEARCH), r, r.h / 2, th.onSurface);
    if (showMenu) wd::iconButton(ui, m_gui, mk(K_MENU), r.x + 26, r.y + r.h / 2, icon::menu, th.onSurface);
    else p.icon(icon::search, r.x + 26, r.y + r.h / 2, 24, th.onSurfaceVar);
    std::string hint = "Search in mail";
    if (m_label != sys::INBOX) { auto labs = m_app.backend->labels(); for (auto& l : labs) if (l.id == m_label) hint = "Search in " + l.name; }
    p.text(r.x + 56, r.y + (r.h - p.lineHeight(font::bodyL)) / 2, hint, font::bodyL, th.onSurfaceVar, r.w - 56 - 60);
    const Account acc = m_app.backend->accounts()[m_app.backend->currentAccount()];
    Rect ar{r.x + r.w - 48, r.y + 2, 44, r.h - 4}; m_gui.region(mk(K_ACCT), ar, R_CLICK);
    wd::avatarLetter(ui, r.x + r.w - 26, r.y + r.h / 2, 16, upperGlyph(firstGlyph(acc.name)), acc.color);
}

void InboxState::drawTabs(Rect r) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th; const Prefs& pr = m_app.prefs;
    struct T { Category c; uint32_t ic; Color col; } all[] = {{Category::Primary, icon::inbox, th.primary}, {Category::Promotions, icon::offer, hex(0x188038)}, {Category::Social, icon::people, hex(0x1A73E8)},
                                                             {Category::Updates, icon::info, hex(0xE8710A)}, {Category::Forums, icon::forum, hex(0xA142F4)}};
    std::vector<T> tabs;
    for (auto& t : all) { if (t.c == Category::Promotions && !pr.catPromotions) continue; if (t.c == Category::Social && !pr.catSocial) continue; if (t.c == Category::Updates && !pr.catUpdates) continue; if (t.c == Category::Forums && !pr.catForums) continue; tabs.push_back(t); }
    p.fillRect(r, th.surface);
    const float w = r.w / tabs.size();
    for (size_t i = 0; i < tabs.size(); ++i) {
        const bool sel = (int)tabs[i].c == m_cat; Rect tr{r.x + i * w, r.y, w, r.h}; UiId id = mk(K_TAB, (uint32_t)tabs[i].c);
        m_gui.region(id, tr, R_CLICK); wd::tint(ui, m_gui, id, tr, 0, th.onSurface);
        Color c = sel ? tabs[i].col : th.onSurfaceVar;
        p.icon(tabs[i].ic, tr.x + tr.w / 2, tr.y + 17, 22, c);
        p.textCenter(tr.x + tr.w / 2, tr.y + 32, categoryName(tabs[i].c), font::captionM, c, w - 8);
        int unread = m_app.backend->unreadCount(sys::INBOX, (int)tabs[i].c);
        if (unread > 0) wd::badge(ui, tr.x + tr.w / 2 + 24 + (unread > 9 ? 6 : 0), tr.y + 10, unread, tabs[i].col, hex(0xFFFFFF));
        if (sel) p.fillRR(Rect{tr.x + 12, tr.y + tr.h - 3, tr.w - 24, 3}, 2, tabs[i].col);
    }
    wd::divider(ui, r.x, r.y + r.h - 1, r.w);
}

void InboxState::drawRow(int i, float y, float w) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th; const ThreadSummary& t = m_threads[i];
    const float h = rowHeight(); const bool compact = m_app.prefs.density == 1;
    const uint32_t key = fnv1a(t.id); const UiId rid = mk(K_THREAD, (uint32_t)i);
    const bool sel = m_sel.count(t.id) > 0, open = m_view.isOpen() && m_view.id() == t.id;
    const float off = m_gui.swipeOffset(key);
    Rect row{0, y, w, h};
    m_gui.region(rid, row, R_CLICK | R_LONG | R_SWIPE_L | R_SWIPE_R, key);
    // revealed swipe action behind the row
    if (std::fabs(off) > 1) {
        const SwipeAction a = (SwipeAction)(off > 0 ? m_app.prefs.swipeRight : m_app.prefs.swipeLeft);
        Color bg = a == SwipeAction::Delete ? th.error : a == SwipeAction::Snooze ? th.warn : a == SwipeAction::MarkRead ? th.primary : th.ok;
        if (a == SwipeAction::None) bg = th.outline;
        p.fillRect(row, th.dark ? mix(th.surface, bg, 0.55f) : bg);
        const float ix = off > 0 ? std::min(36.0f, off - 12) : w - std::min(36.0f, -off - 12);
        if (std::fabs(off) > 24 && swipeIconCode(a)) p.icon(swipeIconCode(a), ix, y + h / 2, 24, hex(0xFFFFFF));
    }
    p.push(off, 0);
    Color bg = sel ? th.selected : t.unread ? th.surface : mix(th.surface, th.surfaceDim, 0.7f);
    p.fillRect(Rect{0, y, w, h}, bg);
    if (m_cursor == i && m_gui.mouseSeen()) p.fillRect(Rect{0, y, 3, h}, th.primary);
    if (open) p.fillRect(Rect{0, y, w, h}, withAlpha(th.primary, 0.08f));
    wd::tint(ui, m_gui, rid, row, 0, th.onSurface);

    float tx = 16;
    if (!compact && m_app.prefs.senderAvatars) {
        Rect av{8, y + 12, 56, 56}; m_gui.region(mk(K_AVATAR, (uint32_t)i), av, R_CLICK);
        wd::avatar(ui, 36, y + 32, 20, t.lastFrom, sel);
        tx = 72;
    }
    const std::string time = t.snoozedUntil && m_label == sys::SNOOZED ? time::snoozeLabel(t.snoozedUntil, ui.now) : time::listTime(t.date, ui.now);
    const float timeW = p.textWidth(time, font::caption);
    p.textRight(w - 16, y + (compact ? 10 : 14) + 1, time, t.unread ? font::captionM : font::caption, t.unread ? th.onSurface : th.onSurfaceVar);
    float rightEdge = w - 16 - timeW - 8;
    if (t.hasAttachment) { p.icon(icon::attach, rightEdge - 8, y + (compact ? 10 : 14) + 8, 16, th.onSurfaceVar); rightEdge -= 20; }
    // sender line
    std::string who = t.senders; if (m_label == sys::DRAFT) who = "Draft";
    const Font wf = t.unread ? font::semi : font::body;
    float wx = p.text(tx, y + (compact ? 8 : 12), who, wf, m_label == sys::DRAFT ? th.error : th.onSurface, rightEdge - tx - (t.count > 1 ? 30 : 0));
    if (t.count > 1) p.text(tx + wx + 6, y + (compact ? 10 : 14), std::to_string(t.count), font::caption, th.onSurfaceVar);
    const float starX = w - 16 - 12;
    if (compact) {
        std::string line = t.subject + " - " + t.snippet;
        p.text(tx, y + 30, line, font::body, th.onSurfaceVar, w - tx - 56);
    } else {
        p.text(tx, y + 34, t.subject.empty() ? "(no subject)" : t.subject, t.unread ? font::semi : font::body, t.unread ? th.onSurface : th.onSurfaceVar, w - tx - 52);
        float sx = tx; const float sy = y + 55;
        if (t.snoozedUntil && m_label != sys::SNOOZED) { p.icon(icon::snooze, sx + 8, sy + 9, 14, th.warn); sx += 20; }
        if (t.scheduledAt) { p.icon(icon::schedule, sx + 8, sy + 9, 14, th.primary); sx += 20; }
        if (!t.userLabels.empty()) {
            auto labs = m_app.backend->labels(); int shown = 0;
            for (auto& id : t.userLabels) for (auto& l : labs) if (l.id == id && shown < 2) { sx += wd::labelPill(ui, sx, sy - 1, l.name, l.color, 90) + 4; ++shown; }
        }
        p.text(sx, sy, t.snippet, font::body, th.onSurfaceVar, w - sx - 52);
    }
    // star
    Rect sr{w - 52, y + (compact ? 24 : 38), 44, 40}; m_gui.region(mk(K_STAR, (uint32_t)i), sr, R_CLICK);
    p.icon(t.starred ? icon::star : icon::star_border, starX, y + (compact ? 38 : 56), 22, t.starred ? th.star : th.outline);
    if (!compact) { /* nothing */ }
    p.pop();
}

void InboxState::drawEmpty(Rect a) {
    Ui& ui = m_app.ui; uint32_t ic = icon::inbox; std::string t = "No conversations", s = "Nothing to show here yet.";
    const Id& l = m_label;
    if (l == sys::INBOX) { ic = icon::done_all; t = "You're all caught up"; s = "New messages will show up here."; if (m_cat > 0) { t = std::string("No ") + categoryName((Category)m_cat) + " mail"; s = "Messages in this category will appear here."; } }
    else if (l == sys::STARRED) { ic = icon::star; t = "No starred messages"; s = "Stars let you give messages a special status to make them easier to find."; }
    else if (l == sys::SNOOZED) { ic = icon::snooze; t = "Nothing snoozed"; s = "Snooze a conversation and it will come back when you need it."; }
    else if (l == sys::TRASH) { ic = icon::trash; t = "Trash is empty"; s = "Conversations you delete show up here for 30 days."; }
    else if (l == sys::SPAM) { ic = icon::report; t = "No spam. Nice."; s = "Messages marked as spam show up here."; }
    else if (l == sys::DRAFT) { ic = icon::drafts; t = "No drafts"; s = "Messages you start writing and don't send are saved here."; }
    else if (l == sys::SENT) { ic = icon::send; t = "Nothing sent yet"; s = "Messages you send show up here."; }
    else if (l == sys::SCHEDULED) { ic = icon::schedule; t = "Nothing scheduled"; s = "Use Schedule send in the compose screen to send later."; }
    else if (l == sys::IMPORTANT) { ic = icon::important; t = "No important mail"; s = "Important messages show up here."; }
    wd::emptyState(ui, a, ic, t, s);
}

void InboxState::render(SDL_Renderer*) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    m_gui.beginFrame();
    p.fillRect(ui.screen(), th.surface);

    const bool huge = ui.huge(), wide = ui.wide();
    const float navW = huge ? 288.0f : 0.0f;
    const float restW = ui.w - navW;
    const float listW = wide ? clampf(restW * 0.40f, 340, 440) : ui.w;
    m_listRect = Rect{navW, 0, listW, ui.h};
    m_paneRect = Rect{navW + listW, 0, ui.w - navW - listW, ui.h};

    if (huge) {
        p.fillRect(Rect{0, 0, navW, ui.h}, th.dark ? th.surfaceDim : th.surfaceDim);
        m_nav.draw(m_gui, Rect{0, 0, navW, ui.h}, m_label, m_cat);
    }

    // ---- list column ----
    Rect L = m_listRect; float y = ui.safe.top + 8;
    Rect bar{L.x + 12, y, L.w - 24, 52}; y += 52 + 8;
    const bool tabs = m_label == sys::INBOX && m_app.prefs.categoryTabs;
    Rect tabR{L.x, y, L.w, 56}; if (tabs) y += 56;
    float bannerH = 0;
    const bool banner = (m_label == sys::TRASH || m_label == sys::SPAM) && !m_threads.empty();
    if (banner) bannerH = 64;
    Rect listArea{L.x, y + bannerH, L.w, ui.h - y - bannerH};
    const float rh = rowHeight(), n = (float)m_threads.size();
    m_scroll.setSizes(n * rh + 110, listArea.h);
    m_gui.scrollRegion(mk(K_LIST), listArea, m_scroll);

    p.pushClip(listArea);
    p.push(listArea.x, listArea.y - m_scroll.offset);
    if (m_threads.empty() && m_app.backend->syncState() != SyncState::Syncing) { p.push(0, m_scroll.offset); drawEmpty(Rect{0, 0, listArea.w, listArea.h}); p.pop(); }
    else {
        const int first = std::max(0, (int)std::floor(m_scroll.offset / rh)), last = std::min((int)m_threads.size() - 1, (int)std::ceil((m_scroll.offset + listArea.h) / rh));
        for (int i = first; i <= last; ++i) drawRow(i, i * rh, listArea.w);
    }
    p.pop();
    p.popClip();

    if (banner) {
        Rect b{L.x, y, L.w, bannerH}; p.fillRect(b, th.surfaceDim);
        auto lines = p.wrap(m_label == sys::TRASH ? "Messages that have been in Trash more than 30 days will be automatically deleted." : "Messages that have been in Spam more than 30 days will be automatically deleted.", font::caption, L.w - 32, 2);
        for (size_t i = 0; i < lines.size(); ++i) p.text(L.x + 16, y + 8 + i * 15, lines[i], font::caption, th.onSurfaceVar);
        wd::button(ui, m_gui, mk(K_BANNER), Rect{L.x + 8, y + 34, 0, 28}, m_label == sys::TRASH ? "Empty Trash now" : "Delete all spam messages now", wd::BtnStyle::Text);
    }
    // sync spinner / pull-to-refresh indicator
    const float pull = m_scroll.overscroll(); const bool syncing = m_app.backend->syncState() == SyncState::Syncing;
    if (pull > 6 || syncing) {
        const float cy = listArea.y + (syncing ? 28 : std::min(pull, 90.0f) * 0.5f + 8);
        p.circle(L.x + L.w / 2, cy, 18, th.dark ? th.containerHigh : th.surface); p.shadow(Rect{L.x + L.w / 2 - 18, cy - 18, 36, 36}, 18, 2, th.dark);
        p.circle(L.x + L.w / 2, cy, 18, th.dark ? th.containerHigh : th.surface);
        if (syncing || pull > 60) wd::spinner(ui, L.x + L.w / 2, cy, 8, th.primary);
        else p.arc(L.x + L.w / 2, cy, 8, 2.6f, -1.57f, -1.57f + pull / 60.0f * 5.5f, th.primary);
    }
    // top chrome drawn above the list
    p.fillRect(Rect{L.x, 0, L.w, tabs ? tabR.y : y}, th.surface);
    drawTopBar(bar, !huge);
    if (tabs) drawTabs(tabR);
    if (wide) p.fillRect(Rect{L.x + L.w - 1, 0, 1, ui.h}, th.outlineVar);

    // ---- FAB ----
    if (m_sel.empty()) wd::fab(ui, m_gui, mk(K_FAB), L.x + L.w - 16, ui.h - ui.safe.bottom - 16 - m_app.snackInset() * 0.9f, icon::edit, "Compose", clampf(m_fab, 0, 1));

    // ---- reading pane ----
    if (wide) {
        Rect R = m_paneRect; p.fillRect(R, th.surface);
        if (m_view.isOpen()) {
            Rect tb{R.x, ui.safe.top, R.w, 56};
            m_view.draw(m_gui, Rect{R.x, tb.y + 56, R.w, R.h - tb.y - 56});
            threadbar::draw(m_app, m_gui, tb, m_view.summary(), false, true);
            wd::divider(ui, R.x, tb.y + 55, R.w);
        } else {
            wd::emptyState(ui, R, icon::mail_outline, "Select a conversation", "Choose a message from the list to read it here.");
        }
    }
    // ---- left-edge swipe opens the drawer (phones / tablets) ----
    if (!huge) {
        m_gui.dragRegion(mk(K_EDGE), Rect{0, ui.safe.top + 120, 18, ui.h}, [this](DragPhase ph, float x, float) {
            if (ph == DragPhase::Begin) { m_edgeX0 = x; m_drawerOpening = false; }
            else if (ph == DragPhase::Move && !m_drawerOpening && x - m_edgeX0 > 36) { m_drawerOpening = true; openDrawer(); }
        });
    }
}

} // namespace om
