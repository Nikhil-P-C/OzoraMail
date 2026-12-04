#include "screens/SettingsState.h"

namespace om {

enum : uint32_t { K_BACK = 160, K_ROW, K_LIST };

SettingsState::SettingsState(MailApp& app, int page) : m_app(app), m_gui(app.painter) { Name = "settings"; m_stack.push_back(page); }

std::string SettingsState::pageTitle(int p) const {
    static const char* t[] = {"Settings", "General settings", "Inbox", "Notifications", "Compose & reply", "Labels", "Vacation responder", "Storage", "About"};
    return t[p];
}

void SettingsState::choose(const std::string& title, std::vector<std::string> options, int current, std::function<void(int)> onPick) {
    std::vector<MenuItem> items; for (auto& o : options) { MenuItem it; it.label = o; items.push_back(it); }
    m_app.showModal(std::make_unique<ListModal>(m_app, title, items, ListModal::Mode::Radio, [this, onPick](int i) { onPick(i); save(); }, current));
}
void SettingsState::edit(const std::string& title, const std::string& hint, const std::string& cur, bool multi, std::function<void(const std::string&)> done) {
    m_app.showModal(std::make_unique<PromptModal>(m_app, title, hint, cur, "Save", [this, done](const std::string& v) { done(v); save(); }, multi));
}

std::vector<SettingsState::Row> SettingsState::rows(int page) {
    Prefs& pr = m_app.prefs; std::vector<Row> r; MailBackend& be = *m_app.backend;
    auto nav = [&](uint32_t ic, const char* t, const char* sub, int target) { Row x; x.t = Row::Nav; x.icon = ic; x.title = t; x.sub = sub; x.act = [this, target] { m_stack.push_back(target); m_scroll.scrollTo(0, false); m_pageAnim = 0; }; r.push_back(x); };
    auto toggle = [&](const char* t, const char* sub, bool* v) { Row x; x.t = Row::Toggle; x.title = t; x.sub = sub; x.on = *v; x.act = [this, v] { *v = !*v; save(); }; r.push_back(x); };
    auto value = [&](const char* t, const std::string& cur, std::function<void()> act) { Row x; x.t = Row::Value; x.title = t; x.sub = cur; x.act = std::move(act); r.push_back(x); };
    auto header = [&](const char* t) { Row x; x.t = Row::Header; x.title = t; r.push_back(x); };
    auto div = [&] { Row x; x.t = Row::Divider; r.push_back(x); };
    static const char* swipes[] = {"Archive", "Delete", "Mark as read/unread", "Snooze", "None"};
    switch (page) {
        case ROOT: {
            Row a; a.t = Row::Account; a.title = be.accounts()[be.currentAccount()].name; a.sub = be.accounts()[be.currentAccount()].email; a.color = be.accounts()[be.currentAccount()].color; r.push_back(a);
            div();
            nav(icon::settings, "General settings", "Theme, density, swipe actions", GENERAL);
            nav(icon::inbox, "Inbox", "Inbox type and categories", INBOX);
            nav(icon::notif, "Notifications", "Alerts and sounds", NOTIF);
            nav(icon::edit, "Compose & reply", "Signature, default reply, undo send", COMPOSE);
            nav(icon::label, "Labels", "Create, rename, colour and hide labels", LABELS);
            nav(icon::beach, "Vacation responder", pr.vacationOn ? "On" : "Off", VACATION);
            div();
            nav(icon::storage, "Storage", "", STORAGE);
            nav(icon::info, "About Ozora Mail", "", ABOUT);
            break;
        }
        case GENERAL: {
            static const char* themes[] = {"System default", "Light", "Dark"};
            value("Theme", themes[pr.themeMode], [this, &pr] { choose("Theme", {"System default", "Light", "Dark"}, pr.themeMode, [&pr](int i) { pr.themeMode = i; }); });
            value("List density", pr.density ? "Compact" : "Default", [this, &pr] { choose("List density", {"Default", "Compact"}, pr.density, [&pr](int i) { pr.density = i; }); });
            header("Swipe actions");
            value("Right swipe", swipes[pr.swipeRight], [this, &pr] { choose("Right swipe", {swipes[0], swipes[1], swipes[2], swipes[3], swipes[4]}, pr.swipeRight, [&pr](int i) { pr.swipeRight = i; }); });
            value("Left swipe", swipes[pr.swipeLeft], [this, &pr] { choose("Left swipe", {swipes[0], swipes[1], swipes[2], swipes[3], swipes[4]}, pr.swipeLeft, [&pr](int i) { pr.swipeLeft = i; }); });
            header("Conversations");
            toggle("Sender images", "Show coloured avatars in the message list", &pr.senderAvatars);
            toggle("Smart reply", "Suggest quick replies", &pr.smartReply);
            static const char* adv[] = {"Newer conversation", "Older conversation", "Conversation list"};
            value("Auto-advance", adv[pr.autoAdvance], [this, &pr] { choose("After archiving or deleting, go to", {adv[0], adv[1], adv[2]}, pr.autoAdvance, [&pr](int i) { pr.autoAdvance = i; }); });
            break;
        }
        case INBOX: {
            static const char* types[] = {"Default", "Important first", "Unread first", "Starred first"};
            value("Inbox type", types[pr.inboxType], [this, &pr] { choose("Inbox type", {types[0], types[1], types[2], types[3]}, pr.inboxType, [&pr](int i) { pr.inboxType = i; }); });
            toggle("Category tabs", "Show Primary, Promotions, Social and Updates tabs", &pr.categoryTabs);
            header("Categories");
            toggle("Social", "Messages from social networks", &pr.catSocial);
            toggle("Promotions", "Deals, offers and marketing", &pr.catPromotions);
            toggle("Updates", "Confirmations, receipts and statements", &pr.catUpdates);
            toggle("Forums", "Mailing lists and online groups", &pr.catForums);
            break;
        }
        case NOTIF: {
            toggle("Notifications", "Notify me about new mail", &pr.notifications);
            toggle("Sound", "Play a sound for new mail", &pr.notifySound);
            { Row x; x.t = Row::Info; x.title = "Delivery of notifications is handled by the mail engine; these switches are stored for it to read."; r.push_back(x); }
            break;
        }
        case COMPOSE: {
            static const char* rep[] = {"Reply", "Reply all"};
            value("Default reply action", rep[pr.replyDefault], [this, &pr] { choose("Default reply action", {rep[0], rep[1]}, pr.replyDefault, [&pr](int i) { pr.replyDefault = i; }); });
            header("Signature");
            toggle("Mobile signature", "Add a signature to new messages", &pr.signatureOn);
            { std::string s = pr.signature; for (auto& c : s) if (c == '\n') c = ' '; value("Edit signature", s.empty() ? "Not set" : s, [this, &pr] { edit("Signature", "Signature", pr.signature, true, [&pr](const std::string& v) { pr.signature = v; }); }); }
            header("Sending");
            value("Undo send", std::to_string(pr.undoSeconds) + " seconds", [this, &pr] {
                static const int v[] = {0, 5, 10, 20, 30}; int cur = 1; for (int i = 0; i < 5; ++i) if (v[i] == pr.undoSeconds) cur = i;
                choose("Undo send cancellation period", {"Off", "5 seconds", "10 seconds", "20 seconds", "30 seconds"}, cur, [this, &pr](int i) { pr.undoSeconds = v[i]; m_app.backend->setUndoWindow(pr.undoSeconds); });
            });
            header("Confirmations");
            toggle("Confirm before deleting", "", &pr.confirmDelete);
            toggle("Confirm before archiving", "", &pr.confirmArchive);
            toggle("Confirm before sending", "", &pr.confirmSend);
            break;
        }
        case LABELS: {
            for (auto& l : be.labels()) if (!l.system) {
                Row x; x.t = Row::Toggle; x.icon = icon::label; x.color = l.color; x.title = l.name; x.sub = std::to_string(l.total) + (l.total == 1 ? " conversation" : " conversations"); x.on = l.showInList;
                const Id id = l.id; const std::string name = l.name; const bool vis = l.showInList;
                x.act = [this, id, name, vis] {
                    std::vector<MenuItem> items(4); items[0].icon = icon::visible; items[0].label = vis ? "Hide in label list" : "Show in label list"; items[1].icon = icon::edit; items[1].label = "Rename";
                    items[2].icon = icon::palette; items[2].label = "Change colour"; items[3].icon = icon::trash; items[3].label = "Delete label"; items[3].danger = true;
                    m_app.showModal(std::make_unique<ListModal>(m_app, name, items, ListModal::Mode::Actions, [this, id, name, vis](int c) {
                        if (c == 0) m_app.backend->setLabelVisible(id, !vis);
                        else if (c == 1) edit("Rename label", "Label name", name, false, [this, id](const std::string& v) { m_app.backend->renameLabel(id, v); });
                        else if (c == 2) { static const uint32_t pal[] = {0x4285F4, 0x0F9D58, 0xF4B400, 0xE91E63, 0x9C27B0, 0x00ACC1, 0xFF7043}; static int n = 0; m_app.backend->setLabelColor(id, hex(pal[(n++) % 7])); }
                        else m_app.showModal(std::make_unique<AlertModal>(m_app, "Delete label?", "The label \"" + name + "\" will be removed from all conversations. The conversations themselves are not deleted.", "Delete", [this, id] { m_app.backend->deleteLabel(id); }, "Cancel", true));
                    }));
                };
                r.push_back(x);
            }
            Row c; c.t = Row::Nav; c.icon = icon::add; c.title = "Create new label"; c.act = [this] { edit("New label", "Label name", "", false, [this](const std::string& v) { static const uint32_t pal[] = {0x4285F4, 0x0F9D58, 0xF4B400, 0xE91E63, 0x9C27B0, 0x00ACC1, 0xFF7043}; m_app.backend->createLabel(v, hex(pal[fnv1a(v) % 7])); }); }; r.push_back(c);
            break;
        }
        case VACATION: {
            toggle("Vacation responder", "Automatically reply to incoming mail", &pr.vacationOn);
            value("Subject", pr.vacationSubject, [this, &pr] { edit("Subject", "Subject", pr.vacationSubject, false, [&pr](const std::string& v) { pr.vacationSubject = v; }); });
            { std::string s = pr.vacationBody; for (auto& c : s) if (c == '\n') c = ' '; value("Message", s, [this, &pr] { edit("Message", "Message", pr.vacationBody, true, [&pr](const std::string& v) { pr.vacationBody = v; }); }); }
            value("First day", pr.vacationFirst ? time::fullDate(pr.vacationFirst) : "Not set", [this, &pr] { m_app.showModal(std::make_unique<DateTimeModal>(m_app, "First day", m_app.ui.now + 3600, [this, &pr](time::Epoch t) { pr.vacationFirst = (int)t; save(); })); });
            value("Last day", pr.vacationLast ? time::fullDate(pr.vacationLast) : "Not set", [this, &pr] { m_app.showModal(std::make_unique<DateTimeModal>(m_app, "Last day", m_app.ui.now + 86400 * 7, [this, &pr](time::Epoch t) { pr.vacationLast = (int)t; save(); })); });
            break;
        }
        case STORAGE: { Row x; x.t = Row::Storage; r.push_back(x); break; }
        case ABOUT: {
            { Row x; x.t = Row::Info; x.title = "Ozora Mail 1.0"; r.push_back(x); }
            { Row x; x.t = Row::Info; x.title = "Front-end built with the Ozora 2D framework (SDL3). Mail engine plugs in through the MailBackend interface."; r.push_back(x); }
            div();
            { Row x; x.t = Row::Info; x.title = "Fonts: Inter (SIL OFL 1.1). Icons: Material Icons (Apache 2.0)."; r.push_back(x); }
            break;
        }
    }
    return r;
}

void SettingsState::update(float dt) {
    m_in = approach(m_in, 1.0f, 20.0f, dt); m_pageAnim = approach(m_pageAnim, 1.0f, 22.0f, dt); m_gui.update(dt);
    UiEvent ev;
    while (m_gui.pop(ev)) {
        if (ev.type != UiEvType::Click) continue;
        if (kindOf(ev.id) == K_BACK) { if (m_stack.size() > 1) { m_stack.pop_back(); m_scroll.scrollTo(0, false); } else { m_app.prefs.save(); m_app.popState(); return; } }
        else if (kindOf(ev.id) == K_ROW && indexOf(ev.id) < m_rows.size()) { auto act = m_rows[indexOf(ev.id)].act; if (act) act(); }
    }
}
bool SettingsState::handleEvents(SDL_Event& e) {
    if (fw::input::IsBackKey(e) || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) {
        if (m_stack.size() > 1) { m_stack.pop_back(); m_scroll.scrollTo(0, false); } else { m_app.prefs.save(); m_app.popState(); }
        return true;
    }
    m_gui.handle(e); return true;
}

void SettingsState::render(SDL_Renderer*) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    m_gui.beginFrame();
    const float e = easeOutCubic(m_in);
    p.push((1 - e) * 48, 0); p.pushAlpha(0.2f + 0.8f * e);
    p.fillRect(ui.screen(), th.surface);
    const float cw = ui.wide() ? std::min(ui.w, 680.0f) : ui.w, x0 = (ui.w - cw) / 2, top = ui.safe.top + 56;
    m_rows = rows(m_stack.back());
    float total = 8;
    auto heightOf = [&](const Row& r) { switch (r.t) { case Row::Header: return 44.0f; case Row::Divider: return 17.0f; case Row::Account: return 104.0f; case Row::Storage: return 160.0f; case Row::Info: return 24.0f + p.wrap(r.title, font::body, cw - 48).size() * 20.0f;
                                                      default: return r.sub.empty() || r.t == Row::Nav ? (r.sub.empty() ? 56.0f : 72.0f) : 72.0f; } };
    for (auto& r : m_rows) total += heightOf(r);
    Rect area{x0, top, cw, ui.h - top};
    m_scroll.setSizes(total + ui.safe.bottom + 24, area.h);
    m_gui.scrollRegion(mk(K_LIST), area, m_scroll);
    p.pushClip(area); p.push(x0 + (1 - m_pageAnim) * 24, top - m_scroll.offset);
    float y = 8;
    for (size_t i = 0; i < m_rows.size(); ++i) {
        const Row& r = m_rows[i]; const float h = heightOf(r); const UiId id = mk(K_ROW, (uint32_t)i);
        switch (r.t) {
            case Row::Header: p.text(24, y + 20, r.title, font::label, th.primary); break;
            case Row::Divider: wd::divider(ui, 16, y + 8, cw - 32); break;
            case Row::Info: { auto ls = p.wrap(r.title, font::body, cw - 48); for (size_t k = 0; k < ls.size(); ++k) p.text(24, y + 12 + k * 20, ls[k], font::body, th.onSurfaceVar); break; }
            case Row::Account: {
                wd::avatarLetter(ui, 56, y + 52, 32, upperGlyph(firstGlyph(r.title)), r.color);
                p.text(104, y + 30, r.title, font::titleL, th.onSurface, cw - 120); p.text(104, y + 60, r.sub, font::bodyL, th.onSurfaceVar, cw - 120); break; }
            case Row::Storage: {
                const double used = (double)m_app.backend->storageUsed(), quota = std::max(1.0, (double)m_app.backend->storageQuota());
                p.text(24, y + 16, time::shortSize((int64_t)used) + " of " + time::shortSize((int64_t)quota) + " used", font::titleL, th.onSurface);
                Rect bar{24, y + 64, cw - 48, 10}; p.fillRR(bar, 5, th.containerHigh); p.fillRR(Rect{bar.x, bar.y, (float)(bar.w * used / quota), bar.h}, 5, th.primary);
                p.text(24, y + 90, "Shared across mail, files and backups on this account.", font::body, th.onSurfaceVar, cw - 48); break; }
            default: {
                Rect row{0, y, cw, h}; m_gui.region(id, row, R_CLICK); wd::tint(ui, m_gui, id, row, 0, th.onSurface);
                float tx = 24;
                if (r.icon) { p.icon(r.icon, 40, y + h / 2, 24, r.color.a ? r.color : th.onSurfaceVar); tx = 72; }
                const float rightPad = r.t == Row::Toggle ? 88 : (r.t == Row::Nav ? 48 : 24);
                if (r.sub.empty()) p.text(tx, y + (h - p.lineHeight(font::bodyL)) / 2, r.title, font::bodyL, th.onSurface, cw - tx - rightPad);
                else { p.text(tx, y + 14, r.title, font::bodyL, th.onSurface, cw - tx - rightPad); p.text(tx, y + 14 + p.lineHeight(font::bodyL) + 2, r.sub, font::body, th.onSurfaceVar, cw - tx - rightPad); }
                if (r.t == Row::Toggle) wd::toggle(ui, cw - 20, y + h / 2, r.on);
                else if (r.t == Row::Nav) p.icon(icon::chevron_right, cw - 28, y + h / 2, 22, th.onSurfaceVar);
            }
        }
        y += h;
    }
    p.pop(); p.popClip();
    // app bar
    p.fillRect(Rect{0, 0, ui.w, top}, th.surface);
    wd::iconButton(ui, m_gui, mk(K_BACK), x0 + 28, ui.safe.top + 28, icon::back, th.onSurface);
    p.text(x0 + 64, ui.safe.top + (56 - p.lineHeight(font::titleL)) / 2, pageTitle(m_stack.back()), font::titleL, th.onSurface, cw - 80);
    wd::divider(ui, 0, top - 1, ui.w);
    p.popAlpha(); p.pop();
}

} // namespace om
