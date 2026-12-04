#include "screens/ThreadView.h"

namespace om {

enum : uint32_t { K_SSTAR = 100, K_HDR, K_DET, K_REPLY, K_MORE, K_MSTAR, K_TRIM, K_ATT, K_LINK, K_BTN, K_SMART, K_LABEL, K_DRAFT };
static const Font kBody{Face::Regular, 15};
static const Font kSubject{Face::Regular, 22};

void ThreadView::open(const Id& id) {
    m_id = id; m_open = true; m_gone = false; m_expanded.clear(); m_details.clear(); m_quotedShown.clear(); m_layouts.clear();
    scroll = ScrollView{};
    if (!m_app.backend->getThread(id, m_thread)) { m_gone = true; return; }
    if (m_thread.s.unread) m_app.backend->setRead({id}, true);
    // expand the newest message and anything that was unread; a single message is always expanded
    for (size_t i = 0; i < m_thread.messages.size(); ++i) {
        const Message& m = m_thread.messages[i];
        if (i + 1 == m_thread.messages.size() || m.unread) m_expanded.insert(m.id);
    }
    m_rev = m_app.backend->revision();
    reload();
    // reading must not instantly collapse what was unread: expansion was decided from the pre-read state above
}
void ThreadView::reload() {
    Thread t;
    if (!m_app.backend->getThread(m_id, t)) { m_gone = true; return; }
    m_thread = t;
    m_smart = m_thread.messages.empty() ? std::vector<std::string>{} : smartReplies(m_thread.messages.back());
}
void ThreadView::update(float dt) {
    (void)dt;
    if (!m_open) return;
    if (m_app.backend->revision() != m_rev) { m_rev = m_app.backend->revision(); reload(); }
}

std::string ThreadView::toLine(const Message& m) const {
    const std::string me = lower(m_app.backend->accounts()[m_app.backend->currentAccount()].email);
    std::vector<std::string> names;
    for (auto& p : m.to) names.push_back(lower(p.email) == me ? "me" : p.display());
    for (auto& p : m.cc) names.push_back(lower(p.email) == me ? "me" : p.display());
    if (names.empty()) return "to undisclosed recipients";
    std::string s = "to ";
    for (size_t i = 0; i < names.size() && i < 2; ++i) s += (i ? ", " : "") + names[i];
    if (names.size() > 2) s += " +" + std::to_string(names.size() - 2);
    return s;
}

static void splitQuoted(const std::string& body, std::string& mainPart, std::string& quoted) {
    auto lines = split(body, '\n'); size_t q = lines.size();
    for (size_t i = 0; i < lines.size(); ++i) {
        std::string t = trim(lines[i]);
        if ((startsWith(t, "On ") && t.size() > 8 && t.compare(t.size() - 6, 6, "wrote:") == 0) || (!t.empty() && t[0] == '>')) { q = i; break; }
    }
    mainPart.clear(); quoted.clear();
    for (size_t i = 0; i < lines.size(); ++i) { std::string& dst = i < q ? mainPart : quoted; dst += lines[i]; if (i + 1 < lines.size()) dst += '\n'; }
    while (!mainPart.empty() && (mainPart.back() == '\n' || mainPart.back() == ' ')) mainPart.pop_back();
    while (!quoted.empty() && quoted.back() == '\n') quoted.pop_back();
}

std::vector<std::string> ThreadView::smartReplies(const Message& last) const {
    if (!m_app.prefs.smartReply || last.isDraft) return {};
    const std::string me = lower(m_app.backend->accounts()[m_app.backend->currentAccount()].email);
    if (lower(last.from.email) == me) return {};
    std::string fresh, quotedPart; splitQuoted(last.body, fresh, quotedPart);          // only the new text, never the quoted history
    const std::string b = lower(fresh);
    if (has(b, "no-reply") || has(last.from.email, "noreply") || has(last.from.email, "notify") || has(last.from.email, "alerts") || has(last.from.email, "offers") || has(last.from.email, "digest")) return {};
    if (has(b, "thank")) return {"You're welcome!", "Happy to help.", "Anytime!"};
    if (has(b, "?")) return {"Yes, that works.", "Sounds good!", "Let me check and get back to you."};
    if (has(b, "attached") || has(b, "attachment")) return {"Thanks, got it!", "Received, will review.", "Thanks!"};
    return {"Thanks!", "Got it.", "Will do."};
}

ThreadView::MsgLayout& ThreadView::layoutFor(const Message& m, float width) {
    MsgLayout& L = m_layouts[m.id];
    uint32_t h = fnv1a(m.body);
    if (L.w != width || L.hash != h) {
        std::string a, b; splitQuoted(m.body, a, b);
        L.w = width; L.hash = h;
        L.main = a.empty() ? std::vector<std::string>{} : m_app.painter.wrap(a, kBody, width);
        L.quoted = b.empty() ? std::vector<std::string>{} : m_app.painter.wrap(b, kBody, width);
    }
    return L;
}

float ThreadView::measure(const Message& m, size_t, float cw) {
    Painter& p = m_app.painter; const float lh = p.lineHeight(kBody) + 4;
    if (!m_expanded.count(m.id)) return 72;
    const float bw = cw - 32 - 36;                                    // body is inset to align under the name
    MsgLayout& L = layoutFor(m, bw);
    float h = 72;
    if (m_details.count(m.id)) { int n = 3 + (m.cc.empty() ? 0 : 1); h += n * (p.lineHeight(font::caption) + 5) + 24; }
    h += 4 + L.main.size() * lh;
    if (!L.quoted.empty()) { h += 40; if (m_quotedShown.count(m.id)) h += L.quoted.size() * lh + 8; }
    if (!m.attachments.empty()) { int per = std::max(1, (int)((cw - 32) / 208)); int rows = ((int)m.attachments.size() + per - 1) / per; h += 12 + rows * 64; }
    return h + 20;
}

float ThreadView::drawRichLine(Gui& gui, const std::string& line, float x, float y, Color c) {
    Painter& p = m_app.painter; const Theme& th = m_app.ui.th; float cx = x; size_t pos = 0;
    while (pos < line.size()) {
        size_t a = line.find("http", pos); size_t s = std::string::npos;
        while (a != std::string::npos) { if (line.compare(a, 7, "http://") == 0 || line.compare(a, 8, "https://") == 0) { s = a; break; } a = line.find("http", a + 4); }
        if (s == std::string::npos) { cx += p.text(cx, y, line.substr(pos), kBody, c); break; }
        if (s > pos) cx += p.text(cx, y, line.substr(pos, s - pos), kBody, c);
        size_t e = s; while (e < line.size() && line[e] != ' ' && line[e] != ')' && line[e] != '>' && line[e] != '"') ++e;
        while (e > s && (line[e - 1] == '.' || line[e - 1] == ',' || line[e - 1] == ';')) --e;
        std::string url = line.substr(s, e - s); float w = p.textWidth(url, kBody);
        gui.region(mk(K_LINK, (uint32_t)m_links.size()), Rect{cx, y, w, p.lineHeight(kBody)}, R_CLICK);
        m_links.push_back(url);
        p.text(cx, y, url, kBody, th.link); p.fillRect(Rect{cx, y + p.lineHeight(kBody) - 2, w, 1}, th.link);
        cx += w; pos = e;
    }
    return 0;
}

float ThreadView::drawBody(Gui& gui, const std::vector<std::string>& lines, float x, float y, Color c) {
    Painter& p = m_app.painter; const float lh = p.lineHeight(kBody) + 4;
    const Rect clip = p.currentClip(); const float top = clip.y - p.originY() - lh, bottom = clip.y + clip.h - p.originY();
    for (size_t i = 0; i < lines.size(); ++i) {
        float ly = y + i * lh;
        if (ly < top || ly > bottom) continue;
        if (!lines[i].empty()) drawRichLine(gui, lines[i], x, ly, c);
    }
    return lines.size() * lh;
}

void ThreadView::drawMessage(Gui& gui, const Message& m, size_t i, float x, float y, float cw) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    const bool exp = m_expanded.count(m.id) > 0;
    const std::string meEmail = lower(m_app.backend->accounts()[m_app.backend->currentAccount()].email);
    const bool fromMe = lower(m.from.email) == meEmail;
    const std::string name = fromMe ? "me" : m.from.display();
    const uint32_t mi = (uint32_t)i;

    // ---- header row (tap to expand / collapse; draft -> edit)
    Rect hdr{x, y, cw, 72};
    gui.region(mk(m.isDraft ? K_DRAFT : K_HDR, mi), hdr, R_CLICK);
    wd::tint(ui, gui, mk(m.isDraft ? K_DRAFT : K_HDR, mi), hdr, 0, th.onSurface);
    wd::avatar(ui, x + 36, y + 36, 20, m.from, false);
    if (!exp) {
        float tr = x + cw - 16; std::string d = time::listTime(m.date, ui.now);
        float dw = p.textRight(tr, y + 16, d, font::caption, th.onSurfaceVar);
        float nx = x + 68; std::string label = m.isDraft ? "Draft" : name;
        p.text(nx, y + 14, label, m.unread ? font::bodyM : font::body, m.isDraft ? th.error : th.onSurface, cw - 68 - dw - 32);
        std::string sn; bool sp = true;                                  // one-line preview: collapse every whitespace run
        for (char ch : m.body) { if (ch == '\n' || ch == ' ') { if (!sp) sn += ' '; sp = true; } else { sn += ch; sp = false; } }
        p.text(nx, y + 38, sn, font::body, th.onSurfaceVar, cw - 68 - 16);
        return;
    }
    // expanded header
    const float right = x + cw;
    wd::iconButton(ui, gui, mk(K_MORE, mi), right - 28, y + 28, icon::more, th.onSurfaceVar, 22, 40);
    wd::iconButton(ui, gui, mk(K_REPLY, mi), right - 68, y + 28, icon::reply, th.onSurfaceVar, 22, 40);
    wd::iconButton(ui, gui, mk(K_MSTAR, mi), right - 108, y + 28, m.starred ? icon::star : icon::star_border, m.starred ? th.star : th.onSurfaceVar, 22, 40);
    float dateW = p.textWidth(time::listTime(m.date, ui.now), font::caption);
    p.text(x + 68, y + 14, name, font::bodyM, th.onSurface, right - 108 - 24 - 68 - dateW);
    p.textRight(right - 120 - 8, y + 18, time::listTime(m.date, ui.now), font::caption, th.onSurfaceVar);
    // "to me v" opens the details
    std::string to = toLine(m); float tw = p.textWidth(to, font::caption);
    Rect tr{x + 64, y + 38, tw + 32, 28};
    gui.region(mk(K_DET, mi), tr, R_CLICK);
    p.text(x + 68, y + 41, to, font::caption, th.onSurfaceVar, cw - 68 - 130);
    p.icon(m_details.count(m.id) ? icon::expand_less : icon::expand_more, x + 68 + std::min(tw, cw - 68 - 130) + 12, y + 52, 16, th.onSurfaceVar);
    float cy = y + 72;
    if (m_details.count(m.id)) {
        std::vector<std::pair<std::string, std::string>> rows;
        rows.push_back({"from", m.from.full()});
        { std::string s; for (size_t k = 0; k < m.to.size(); ++k) s += (k ? ", " : "") + m.to[k].full(); rows.push_back({"to", s}); }
        if (!m.cc.empty()) { std::string s; for (size_t k = 0; k < m.cc.size(); ++k) s += (k ? ", " : "") + m.cc[k].full(); rows.push_back({"cc", s}); }
        rows.push_back({"date", time::fullDate(m.date)});
        float rowH = p.lineHeight(font::caption) + 5, bh = rows.size() * rowH + 16;
        p.fillRR(Rect{x + 68, cy - 4, cw - 84, bh}, 8, th.surfaceDim);
        float ry = cy + 4;
        for (auto& r : rows) { p.text(x + 80, ry, r.first, font::caption, th.onSurfaceVar); p.text(x + 120, ry, r.second, font::caption, th.onSurface, cw - 84 - 64); ry += rowH; }
        cy += bh + 4;
    }
    cy += 4;
    const float bx = x + 68, bw = cw - 68 - 16;
    MsgLayout& L = layoutFor(m, bw);
    cy += drawBody(gui, L.main, bx, cy, th.onSurface);
    if (!L.quoted.empty()) {
        Rect b{bx, cy + 6, 40, 24}; gui.region(mk(K_TRIM, mi), b, R_CLICK);
        p.fillRR(b, 12, th.chip); wd::tint(ui, gui, mk(K_TRIM, mi), b, 12, th.onSurface);
        p.icon(icon::more, b.x + 20, b.y + 12, 16, th.onSurfaceVar);
        cy += 40;
        if (m_quotedShown.count(m.id)) { cy += drawBody(gui, L.quoted, bx, cy, th.onSurfaceVar) + 8; }
    }
    if (!m.attachments.empty()) {
        cy += 12; const int per = std::max(1, (int)((cw - 32) / 208)); int k = 0;
        for (size_t a = 0; a < m.attachments.size(); ++a, ++k) {
            const Attachment& at = m.attachments[a]; int row = k / per, col = k % per;
            Rect r{x + 16 + col * 208, cy + row * 64, 200, 56}; UiId id = mk(K_ATT, mi * 16 + (uint32_t)a);
            gui.region(id, r, R_CLICK);
            p.strokeRR(r, 12, 1, th.outlineVar, th.surface); wd::tint(ui, gui, id, r, 12, th.onSurface);
            uint32_t ic; Color col2; wd::fileTypeIcon(at.mime, at.name, ic, col2);
            p.fillRR(Rect{r.x + 8, r.y + 8, 40, 40}, 8, withAlpha(col2, 0.14f)); p.icon(ic, r.x + 28, r.y + 28, 24, col2);
            p.text(r.x + 58, r.y + 10, at.name, font::bodyM, th.onSurface, r.w - 66);
            p.text(r.x + 58, r.y + 30, time::shortSize(at.size), font::caption, th.onSurfaceVar);
        }
    }
}

void ThreadView::draw(Gui& gui, Rect area) {
    if (!m_open) return;
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    m_links.clear();
    const float cw = std::min(area.w, 760.0f), x = area.x + (area.w - cw) / 2;
    m_cw = cw;
    const ThreadSummary& s = m_thread.s;
    // ---- header: subject + star + labels
    auto subjLines = p.wrap(s.subject.empty() ? "(no subject)" : s.subject, kSubject, cw - 32 - 56, 4);
    float headH = 16 + subjLines.size() * (p.lineHeight(kSubject) + 2) + 12;
    std::vector<std::pair<std::string, Color>> chips;
    if (s.labels.count(sys::INBOX)) chips.push_back({"Inbox", th.onSurfaceVar});
    { auto all = m_app.backend->labels(); for (auto& id : s.userLabels) for (auto& l : all) if (l.id == id) chips.push_back({l.name, l.color}); }
    if (s.muted) chips.push_back({"Muted", th.onSurfaceVar});
    if (s.snoozedUntil) chips.push_back({"Snoozed until " + time::snoozeLabel(s.snoozedUntil, ui.now), th.warn});
    if (!chips.empty()) headH += 28;
    // ---- messages
    std::vector<float> hs; float total = headH + 8;
    for (size_t i = 0; i < m_thread.messages.size(); ++i) { hs.push_back(measure(m_thread.messages[i], i, cw)); total += hs.back() + 1; }
    const bool showSmart = !m_smart.empty();
    total += (showSmart ? 56 : 0) + 24 + 40 + 40 + ui.safe.bottom + 24;
    scroll.setSizes(total, area.h);
    gui.scrollRegion(mk(K_SSTAR, 0xFFFFF), area, scroll);
    p.pushClip(area);
    p.push(0, area.y - scroll.offset - 0);       // content origin: y = 0 at the top of the scroll content (x stays absolute)
    float y = 0;
    for (size_t i = 0; i < subjLines.size(); ++i) p.text(x + 16, y + 16 + i * (p.lineHeight(kSubject) + 2), subjLines[i], kSubject, th.onSurface);
    wd::iconButton(ui, gui, mk(K_SSTAR), x + cw - 32, y + 28, s.starred ? icon::star : icon::star_border, s.starred ? th.star : th.onSurfaceVar, 24, 44);
    y = headH - (chips.empty() ? 0 : 28);
    if (!chips.empty()) {
        float cx = x + 16; int k = 0;
        for (auto& c : chips) { Rect r{cx, y + 4, wd::labelPill(ui, cx, y + 4, c.first, c.second, cw - 48), 18}; gui.region(mk(K_LABEL, k++), Rect{r.x, r.y - 6, r.w, 30}, R_CLICK); cx += r.w + 6; }
        y += 28;
    }
    y += 8; wd::divider(ui, x, y - 1, cw);
    const Rect vis = p.currentClip(); const float vTop = vis.y - p.originY() - 40, vBot = vis.y + vis.h - p.originY() + 40;
    for (size_t i = 0; i < m_thread.messages.size(); ++i) {
        if (y + hs[i] >= vTop && y <= vBot) drawMessage(gui, m_thread.messages[i], i, x, y, cw);
        y += hs[i]; wd::divider(ui, x, y, cw); y += 1;
    }
    y += 12;
    if (showSmart) {
        float cx = x + 16;
        for (size_t k = 0; k < m_smart.size(); ++k) {
            float w = wd::chipWidth(ui, m_smart[k], 0, 0);
            if (cx + w > x + cw - 8 && k > 0) break;
            wd::chip(ui, gui, mk(K_SMART, (uint32_t)k), cx, y, m_smart[k], false, 0, 0, 36); cx += w + 8;
        }
        y += 56;
    }
    float bx = x + 16;
    const bool many = !m_thread.messages.empty() && (m_thread.messages.back().to.size() + m_thread.messages.back().cc.size() > 1);
    bx += wd::button(ui, gui, mk(K_BTN, 0), Rect{bx, y, 0, 40}, "Reply", wd::BtnStyle::Outlined, icon::reply) + 8;
    if (many) bx += wd::button(ui, gui, mk(K_BTN, 1), Rect{bx, y, 0, 40}, "Reply all", wd::BtnStyle::Outlined, icon::reply_all) + 8;
    wd::button(ui, gui, mk(K_BTN, 2), Rect{bx, y, 0, 40}, "Forward", wd::BtnStyle::Outlined, icon::forward);
    p.pop();
    p.popClip();
}

bool ThreadView::onEvent(const UiEvent& e) {
    if (!m_open || e.type != UiEvType::Click) return false;
    const uint32_t k = kindOf(e.id), i = indexOf(e.id);
    if (k < K_SSTAR || k > K_DRAFT) return false;
    auto msgAt = [&](uint32_t idx) -> const Message* { return idx < m_thread.messages.size() ? &m_thread.messages[idx] : nullptr; };
    switch (k) {
        case K_SSTAR: m_app.backend->setStarred({m_id}, !m_thread.s.starred); break;
        case K_HDR: if (auto* m = msgAt(i)) { if (!m_expanded.erase(m->id)) m_expanded.insert(m->id); } break;
        case K_DRAFT: if (auto* m = msgAt(i)) m_app.editDraft(m->id); break;
        case K_DET: if (auto* m = msgAt(i)) { if (!m_details.erase(m->id)) m_details.insert(m->id); } break;
        case K_TRIM: if (auto* m = msgAt(i)) { if (!m_quotedShown.erase(m->id)) m_quotedShown.insert(m->id); } break;
        case K_MSTAR: if (auto* m = msgAt(i)) m_app.backend->setMessageStarred(m_id, m->id, !m->starred); break;
        case K_REPLY: if (auto* m = msgAt(i)) m_app.composeReply(m_id, m->id, m_app.prefs.replyDefault ? ReplyKind::ReplyAll : ReplyKind::Reply); break;
        case K_LINK: if (i < m_links.size()) SDL_OpenURL(m_links[i].c_str()); break;
        case K_LABEL: showLabelPicker(m_app, {m_id}); break;
        case K_BTN: if (!m_thread.messages.empty()) m_app.composeReply(m_id, m_thread.messages.back().id, i == 0 ? ReplyKind::Reply : i == 1 ? ReplyKind::ReplyAll : ReplyKind::Forward); break;
        case K_SMART: if (i < m_smart.size() && !m_thread.messages.empty()) {
            Draft d = m_app.makeReply(m_thread, m_thread.messages.back(), ReplyKind::Reply); d.body = m_smart[i] + d.body; m_app.compose(d, true);
        } break;
        case K_MORE: if (auto* m = msgAt(i)) {
            const Id mid = m->id; const bool starred = m->starred;
            std::vector<MenuItem> items(6);
            items[0].icon = icon::reply; items[0].label = "Reply"; items[1].icon = icon::reply_all; items[1].label = "Reply all"; items[2].icon = icon::forward; items[2].label = "Forward";
            items[3].icon = starred ? icon::star_border : icon::star; items[3].label = starred ? "Remove star" : "Add star";
            items[4].icon = icon::mark_unread; items[4].label = "Mark unread from here"; items[5].icon = icon::trash; items[5].label = "Delete this message"; items[5].danger = true;
            auto menu = std::make_unique<MenuModal>(m_app, items, [this, mid, starred](int c) {
                if (c == 0) m_app.composeReply(m_id, mid, ReplyKind::Reply); else if (c == 1) m_app.composeReply(m_id, mid, ReplyKind::ReplyAll);
                else if (c == 2) m_app.composeReply(m_id, mid, ReplyKind::Forward); else if (c == 3) m_app.backend->setMessageStarred(m_id, mid, !starred);
                else if (c == 4) { m_app.backend->setMessageRead(m_id, mid, false); m_app.snack("Marked as unread"); }
                else { m_app.backend->deleteMessage(m_id, mid); m_app.snack("Message deleted"); }
            });
            menu->anchor(e.x + 8, e.y - 8); m_app.showModal(std::move(menu));
        } break;
        case K_ATT: if (auto* m = msgAt(i / 16)) {
            if ((i % 16) < m->attachments.size()) {
                const Attachment at = m->attachments[i % 16];
                std::vector<MenuItem> items(3); items[0].icon = icon::visible; items[0].label = "Preview"; items[1].icon = icon::download; items[1].label = "Download"; items[2].icon = icon::cloud; items[2].label = "Save to cloud";
                m_app.showModal(std::make_unique<ListModal>(m_app, at.name, items, ListModal::Mode::Actions, [this, at](int c) {
                    m_app.snack(c == 0 ? "Preview: " + at.name + " (" + time::shortSize(at.size) + ")" : c == 1 ? "Downloaded " + at.name : "Saved " + at.name);
                }));
            }
        } break;
        default: return false;
    }
    return true;
}

} // namespace om
