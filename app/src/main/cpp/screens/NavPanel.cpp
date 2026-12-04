#include "screens/NavPanel.h"

namespace om {

enum : uint32_t { K_SCRIM = 1, K_PANEL, K_ACCOUNT };

void NavPanel::draw(Gui& gui, Rect area, const Id& curLabel, int curCat) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    const auto labels = m_app.backend->labels();
    auto find = [&](const char* id) -> const Label* { for (auto& l : labels) if (l.id == id) return &l; return nullptr; };
    m_rows.clear();

    struct Row { std::string title; uint32_t ic; Color icc; NavTarget t; int count; bool header; bool divider; };
    std::vector<Row> rows;
    auto sys = [&](const char* id, uint32_t ic, const char* name) {
        const Label* l = find(id); int count = l ? (std::string(id) == sys::DRAFT ? l->total : l->unread) : 0;
        NavTarget t; t.label = id; t.labelName = name; rows.push_back({name, ic, th.onSurfaceVar, t, count, false, false});
    };
    auto cat = [&](Category c, uint32_t ic, Color col) {
        NavTarget t; t.label = sys::INBOX; t.category = (int)c; t.labelName = categoryName(c);
        rows.push_back({categoryName(c), ic, col, t, m_app.backend->unreadCount(sys::INBOX, (int)c), false, false});
    };
    {   NavTarget t; t.label = sys::INBOX; t.labelName = "Inbox"; t.category = -1;
        const Label* l = find(sys::INBOX); rows.push_back({"Inbox", icon::inbox, th.onSurfaceVar, t, l ? l->unread : 0, false, false}); }
    rows.push_back({"", 0, {}, {}, 0, false, true});
    if (m_app.prefs.catSocial) cat(Category::Social, icon::people, hex(0x1A73E8));
    if (m_app.prefs.catPromotions) cat(Category::Promotions, icon::offer, hex(0x188038));
    if (m_app.prefs.catUpdates) cat(Category::Updates, icon::info, hex(0xE8710A));
    if (m_app.prefs.catForums) cat(Category::Forums, icon::forum, hex(0xA142F4));
    rows.push_back({"All labels", 0, {}, {}, 0, true, false});
    sys(sys::STARRED, icon::star_border, "Starred"); sys(sys::SNOOZED, icon::snooze, "Snoozed"); sys(sys::IMPORTANT, icon::important_outline, "Important");
    sys(sys::SENT, icon::send, "Sent"); sys(sys::SCHEDULED, icon::schedule, "Scheduled"); sys(sys::OUTBOX, icon::outbox, "Outbox"); sys(sys::DRAFT, icon::drafts, "Drafts");
    sys(sys::ALL, icon::mail_outline, "All mail"); sys(sys::SPAM, icon::report, "Spam"); sys(sys::TRASH, icon::trash, "Trash");
    bool anyUser = false;
    for (auto& l : labels) if (!l.system && l.showInList) {
        if (!anyUser) { rows.push_back({"", 0, {}, {}, 0, false, true}); rows.push_back({"Labels", 0, {}, {}, 0, true, false}); anyUser = true; }
        NavTarget t; t.label = l.id; t.labelName = l.name; rows.push_back({l.name, icon::label, l.color, t, l.unread, false, false});
    }
    {   NavTarget t; t.createLabel = true; rows.push_back({"Create new", icon::add, th.onSurfaceVar, t, 0, false, false}); }
    rows.push_back({"", 0, {}, {}, 0, false, true});
    {   NavTarget t; t.settings = true; rows.push_back({"Settings", icon::settings, th.onSurfaceVar, t, 0, false, false}); }
    {   NavTarget t; t.help = true; rows.push_back({"Help & feedback", icon::help, th.onSurfaceVar, t, 0, false, false}); }

    // ---- layout ----
    const float headerH = 72 + ui.safe.top, rowH = 52;
    float contentH = headerH + 8;
    for (auto& r : rows) contentH += r.divider ? 17 : r.header ? 40 : rowH;
    contentH += 16 + ui.safe.bottom;
    scroll.setSizes(contentH, area.h);
    gui.scrollRegion(mk(K_ROW, 0xFFFFF), area, scroll);
    p.pushClip(area);
    p.push(area.x, area.y - scroll.offset);
    float w = area.w;
    // brand header
    float by = ui.safe.top + 22;
    p.circle(40, by + 18, 18, th.primary); p.icon(icon::mail, 40, by + 18, 20, th.onPrimary);
    p.text(68, by + 18 - p.lineHeight(font::titleL) / 2, "Ozora Mail", font::titleL, th.onSurface);
    float y = headerH + 8;
    for (auto& r : rows) {
        if (r.divider) { wd::divider(ui, 28, y + 8, w - 56); y += 17; continue; }
        if (r.header) { p.text(28, y + 12, r.title, font::label, th.onSurfaceVar); y += 40; continue; }
        const uint32_t idx = (uint32_t)m_rows.size(); m_rows.push_back(r.t);
        Rect pill{12, y + 2, w - 24, rowH - 4}; const UiId id = mk(K_ROW, idx);
        const bool plainInbox = r.t.label == sys::INBOX && r.t.category < 0;            // the "Inbox" row is current for Primary too
        const bool sel = !r.t.settings && !r.t.help && !r.t.createLabel && r.t.label == curLabel &&
                         (curLabel != sys::INBOX ? true : (plainInbox ? (curCat <= 0) : r.t.category == curCat));
        gui.region(id, Rect{pill.x, pill.y - 2, pill.w, rowH}, R_CLICK);
        if (sel) p.fillRR(pill, 26, th.selected);
        wd::tint(ui, gui, id, pill, 26, th.onSurface);
        p.icon(r.ic, 40, y + rowH / 2, 24, sel ? th.onSurface : r.icc);
        const Font f = sel || r.count > 0 ? font::bodyM : font::bodyL;
        p.text(68, y + (rowH - p.lineHeight(f)) / 2, r.title, f, th.onSurface, w - 68 - 64);
        if (r.count > 0) p.textRight(w - 28, y + (rowH - p.lineHeight(font::caption)) / 2, std::to_string(r.count), font::captionM, sel ? th.onSurface : th.onSurfaceVar);
        y += rowH;
    }
    p.pop();
    p.popClip();
}

bool NavPanel::resolve(const UiEvent& e, NavTarget& out) const {
    if (e.type != UiEvType::Click || kindOf(e.id) != K_ROW) return false;
    uint32_t i = indexOf(e.id); if (i >= m_rows.size()) return false;
    out = m_rows[i]; return true;
}

// ---------------------------------------------------------------- drawer overlay ---------------------------------------
DrawerOverlay::DrawerOverlay(MailApp& a, Id label, int cat, std::function<void(const NavTarget&)> pick)
    : m_app(a), m_gui(a.painter), m_nav(a), m_label(std::move(label)), m_cat(cat), m_pick(std::move(pick)) { Name = "drawer"; }

void DrawerOverlay::update(float dt) {
    m_t = m_closing ? m_t - dt * 8.0f : approach(m_t, 1.0f, 18.0f, dt);
    if (m_t > 0.995f && !m_closing) m_t = 1;
    m_gui.update(dt);
    if (m_closing && m_t <= 0 && !m_done) { m_done = true; m_app.popOverlay(); return; }
    UiEvent ev; NavTarget t;
    while (m_gui.pop(ev)) {
        if (m_closing) continue;
        if (kindOf(ev.id) == K_SCRIM && (ev.type == UiEvType::Click || ev.type == UiEvType::SwipeCommit)) { m_closing = true; continue; }
        if (m_nav.resolve(ev, t)) { m_closing = true; auto cb = m_pick; if (cb) cb(t); }
    }
}
bool DrawerOverlay::handleEvents(SDL_Event& e) {
    if (fw::input::IsBackKey(e) || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) { m_closing = true; return true; }
    m_gui.handle(e); return true;
}
void DrawerOverlay::render(SDL_Renderer*) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    m_gui.beginFrame();
    const float e = easeOutCubic(clampf(m_t, 0, 1)), w = std::min(320.0f, ui.w * 0.86f);
    p.fillRect(ui.screen(), scaleAlpha(th.scrim, e));
    m_gui.region(mk(K_SCRIM), ui.screen(), R_CLICK | R_SWIPE_L, 1);
    Rect panel{-(1 - e) * w, 0, w, ui.h};
    p.shadow(panel, 0, 8, th.dark);
    p.fillRR(Rect{panel.x - 30, panel.y, panel.w + 30, panel.h}, 28, th.dark ? th.surfaceDim : th.surface);
    m_gui.region(mk(K_PANEL), panel, R_BLOCK);
    m_nav.draw(m_gui, panel, m_label, m_cat);
}

} // namespace om
