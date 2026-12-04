#include "backend/MockBackend.h"
#include "backend/SearchQuery.h"

namespace om {

// ---- helpers ------------------------------------------------------------------------------------------------------
static std::string snippetOf(const std::string& body) {
    std::string out; bool space = true;
    for (const std::string& line : split(body, '\n')) {
        std::string t = trim(line);
        if (t.empty() || t[0] == '>' || startsWith(t, "On ") && has(t, " wrote:")) { continue; }
        for (char c : t) { if (c == ' ') { if (!space) out += ' '; space = true; } else { out += c; space = false; } }
        if (!space) { out += ' '; space = true; }
        if (out.size() > 140) break;
    }
    if (out.size() > 140) out.resize(140);
    return trim(out);
}
static bool isSystemId(const Id& id) {
    static const char* all[] = {"INBOX", "STARRED", "SNOOZED", "IMPORTANT", "SENT", "SCHEDULED", "OUTBOX", "DRAFT", "ALL", "SPAM", "TRASH"};
    for (auto* a : all) if (id == a) return true;
    return false;
}

MockBackend::MockBackend() {
    m_accounts = {{"Aria Vale", "aria@ozora.mail", hex(0x6C5CE7)}, {"Aria (Studio)", "aria@moonlit.studio", hex(0x00A884)}};
    seed();
}

Thread* MockBackend::find(const Id& id) { for (auto& t : m_threads) if (t.s.id == id) return &t; return nullptr; }
const Thread* MockBackend::find(const Id& id) const { for (auto& t : m_threads) if (t.s.id == id) return &t; return nullptr; }

void MockBackend::refresh(Thread& t) const {
    ThreadSummary& s = t.s;
    s.count = (int)t.messages.size();
    if (t.messages.empty()) return;
    const Message& last = t.messages.back();
    s.subject = t.messages.front().subject;
    s.snippet = snippetOf(last.body);
    s.lastFrom = last.from;                         // avatar: newest sender that is not me (falls back to me)
    for (auto it = t.messages.rbegin(); it != t.messages.rend(); ++it) if (!it->isDraft && it->from.email != m_accounts[m_account].email) { s.lastFrom = it->from; break; }
    s.date = last.date;
    s.unread = false; s.hasAttachment = false; s.hasDraft = false;
    for (const Message& m : t.messages) { s.unread |= m.unread; s.hasAttachment |= !m.attachments.empty(); s.hasDraft |= m.isDraft; }
    // "Priya, me, Daniel" - unique first names in order of appearance, newest conversation participants last
    std::vector<std::string> names; const std::string meEmail = m_accounts[m_account].email;
    for (const Message& m : t.messages) {
        if (m.isDraft) continue;
        std::string n = m.from.email == meEmail ? "me" : m.from.firstName();
        if (std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n);
    }
    if (s.hasDraft) names.push_back("Draft");
    if (names.size() > 3) { names.erase(names.begin() + 1, names.end() - 2); names.insert(names.begin() + 1, ".."); }
    s.senders.clear();
    for (size_t i = 0; i < names.size(); ++i) { if (i) s.senders += (names[i] == ".." || names[i - 1] == "..") ? " " : ", "; s.senders += names[i]; }
    if (s.senders.empty()) s.senders = "(no sender)";
    s.userLabels.clear();
    for (const Id& l : s.labels) if (!isSystemId(l)) s.userLabels.push_back(l);
    if (s.hasDraft) s.labels.insert(sys::DRAFT); else s.labels.erase(sys::DRAFT);
    if (s.snoozedUntil) s.labels.insert(sys::SNOOZED); else s.labels.erase(sys::SNOOZED);
    if (s.starred) s.labels.insert(sys::STARRED); else s.labels.erase(sys::STARRED);
    if (s.important) s.labels.insert(sys::IMPORTANT); else s.labels.erase(sys::IMPORTANT);
}

bool MockBackend::inFolder(const Thread& t, const Id& label) const {
    const auto& L = t.s.labels;
    const bool trash = L.count(sys::TRASH), spam = L.count(sys::SPAM);
    if (label == sys::TRASH) return trash;
    if (label == sys::SPAM) return spam && !trash;
    if (trash || spam) return false;
    if (label == sys::INBOX) return L.count(sys::INBOX) && t.s.snoozedUntil == 0;
    if (label == sys::STARRED) return t.s.starred;
    if (label == sys::SNOOZED) return t.s.snoozedUntil > 0;
    if (label == sys::IMPORTANT) return t.s.important;
    if (label == sys::SENT) return L.count(sys::SENT) > 0;
    if (label == sys::SCHEDULED) return t.s.scheduledAt > 0;
    if (label == sys::OUTBOX) return L.count(sys::OUTBOX) > 0;
    if (label == sys::DRAFT) return t.s.hasDraft;
    if (label == sys::ALL) return true;
    return L.count(label) > 0;
}

// ---- reading ------------------------------------------------------------------------------------------------------
std::vector<Label> MockBackend::labels() const {
    std::vector<Label> out;
    auto sysLabel = [&](const char* id, const char* name) {
        Label l; l.id = id; l.name = name; l.system = true;
        for (auto& t : m_threads) if (inFolder(t, id)) { ++l.total; if (t.s.unread) ++l.unread; }
        if (l.id == sys::DRAFT) l.unread = l.total;
        if (l.id == sys::SPAM || l.id == sys::TRASH || l.id == sys::SENT || l.id == sys::ALL || l.id == sys::SCHEDULED || l.id == sys::SNOOZED || l.id == sys::STARRED) l.unread = (l.id == sys::SPAM) ? l.unread : 0;
        out.push_back(l);
    };
    sysLabel(sys::INBOX, "Inbox"); sysLabel(sys::STARRED, "Starred"); sysLabel(sys::SNOOZED, "Snoozed"); sysLabel(sys::IMPORTANT, "Important");
    sysLabel(sys::SENT, "Sent"); sysLabel(sys::SCHEDULED, "Scheduled"); sysLabel(sys::OUTBOX, "Outbox"); sysLabel(sys::DRAFT, "Drafts");
    sysLabel(sys::ALL, "All mail"); sysLabel(sys::SPAM, "Spam"); sysLabel(sys::TRASH, "Trash");
    for (Label l : m_userLabels) {
        for (auto& t : m_threads) if (inFolder(t, l.id)) { ++l.total; if (t.s.unread) ++l.unread; }
        out.push_back(l);
    }
    return out;
}
Id MockBackend::createLabel(const std::string& name, Color c) {
    Label l; l.id = "L_" + std::to_string(m_nextId++); l.name = name; l.color = c; m_userLabels.push_back(l); touch(); return l.id;
}
void MockBackend::renameLabel(const Id& id, const std::string& n) { for (auto& l : m_userLabels) if (l.id == id) l.name = n; touch(); }
void MockBackend::setLabelColor(const Id& id, Color c) { for (auto& l : m_userLabels) if (l.id == id) l.color = c; touch(); }
void MockBackend::setLabelVisible(const Id& id, bool v) { for (auto& l : m_userLabels) if (l.id == id) l.showInList = v; touch(); }
void MockBackend::deleteLabel(const Id& id) {
    m_userLabels.erase(std::remove_if(m_userLabels.begin(), m_userLabels.end(), [&](const Label& l) { return l.id == id; }), m_userLabels.end());
    for (auto& t : m_threads) { t.s.labels.erase(id); refresh(t); }
    touch();
}
std::vector<Person> MockBackend::suggestContacts(const std::string& prefix, int max) const {
    std::vector<Person> out; std::string p = lower(prefix);
    if (p.empty()) return out;
    for (const Person& c : m_contacts) {
        if (startsWith(lower(c.name), p) || startsWith(lower(c.email), p) || has(lower(c.name), " " + p)) { out.push_back(c); if ((int)out.size() >= max) break; }
    }
    return out;
}

std::vector<ThreadSummary> MockBackend::listThreads(const ListRequest& req) const {
    std::vector<ThreadSummary> out;
    const bool searching = !trim(req.query).empty();
    SearchQuery q; if (searching) q = parseSearch(req.query);
    const std::string meEmail = m_accounts[m_account].email;
    for (const Thread& t : m_threads) {
        if (searching) {
            const bool trashed = t.s.labels.count(sys::TRASH) || t.s.labels.count(sys::SPAM);
            if (trashed && !q.mentionsFolder()) continue;
            if (!matchesSearch(t, q, time::now(), meEmail)) continue;
        } else {
            if (!inFolder(t, req.labelId)) continue;
            if (req.labelId == sys::INBOX && req.category >= 0 && (int)t.s.category != req.category) continue;
        }
        out.push_back(t.s);
        if ((int)out.size() >= req.limit && !searching) break;
    }
    const Id lab = req.labelId;
    if (!searching && lab == sys::SNOOZED) std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.snoozedUntil < b.snoozedUntil; });
    else if (!searching && lab == sys::SCHEDULED) std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.scheduledAt < b.scheduledAt; });
    else std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.date > b.date; });
    return out;
}
bool MockBackend::getThread(const Id& id, Thread& out) const { if (auto* t = find(id)) { out = *t; return true; } return false; }
int MockBackend::unreadCount(const Id& labelId, int category) const {
    int n = 0;
    for (auto& t : m_threads) if (inFolder(t, labelId) && t.s.unread && (category < 0 || (int)t.s.category == category)) ++n;
    return n;
}

// ---- mutations ----------------------------------------------------------------------------------------------------
void MockBackend::foreach(const Ids& ids, const std::function<void(Thread&)>& fn) {
    for (const Id& id : ids) if (Thread* t = find(id)) { fn(*t); refresh(*t); }
    touch();
}
void MockBackend::archive(const Ids& ids) { foreach(ids, [](Thread& t) { t.s.labels.erase(sys::INBOX); }); }
void MockBackend::moveToInbox(const Ids& ids) { foreach(ids, [](Thread& t) { t.s.labels.insert(sys::INBOX); t.s.labels.erase(sys::TRASH); t.s.labels.erase(sys::SPAM); t.s.snoozedUntil = 0; }); }
void MockBackend::trash(const Ids& ids) { foreach(ids, [](Thread& t) { t.s.labels.insert(sys::TRASH); t.s.labels.erase(sys::INBOX); t.s.snoozedUntil = 0; }); }
void MockBackend::deleteForever(const Ids& ids) {
    for (const Id& id : ids) m_threads.erase(std::remove_if(m_threads.begin(), m_threads.end(), [&](const Thread& t) { return t.s.id == id; }), m_threads.end());
    touch();
}
void MockBackend::markSpam(const Ids& ids) { foreach(ids, [](Thread& t) { t.s.labels.insert(sys::SPAM); t.s.labels.erase(sys::INBOX); }); }
void MockBackend::notSpam(const Ids& ids) { foreach(ids, [](Thread& t) { t.s.labels.erase(sys::SPAM); t.s.labels.insert(sys::INBOX); }); }
void MockBackend::setRead(const Ids& ids, bool r) { foreach(ids, [&](Thread& t) { for (auto& m : t.messages) m.unread = !r; }); }
void MockBackend::setStarred(const Ids& ids, bool s) { foreach(ids, [&](Thread& t) { t.s.starred = s; for (auto& m : t.messages) if (!s) m.starred = false; if (s && !t.messages.empty()) t.messages.back().starred = true; }); }
void MockBackend::setImportant(const Ids& ids, bool v) { foreach(ids, [&](Thread& t) { t.s.important = v; }); }
void MockBackend::setMuted(const Ids& ids, bool v) { foreach(ids, [&](Thread& t) { t.s.muted = v; if (v) t.s.labels.erase(sys::INBOX); }); }
void MockBackend::snooze(const Ids& ids, time::Epoch until) { foreach(ids, [&](Thread& t) { t.s.snoozedUntil = until; t.s.labels.erase(sys::INBOX); }); }
void MockBackend::unsnooze(const Ids& ids) { foreach(ids, [](Thread& t) { t.s.snoozedUntil = 0; t.s.labels.insert(sys::INBOX); }); }
void MockBackend::moveToLabel(const Ids& ids, const Id& l) { foreach(ids, [&](Thread& t) { t.s.labels.erase(sys::INBOX); t.s.labels.insert(l); }); }
void MockBackend::applyLabels(const Ids& ids, const std::vector<Id>& add, const std::vector<Id>& rem) {
    foreach(ids, [&](Thread& t) { for (auto& a : add) t.s.labels.insert(a); for (auto& r : rem) t.s.labels.erase(r); });
}
void MockBackend::setMessageStarred(const Id& tid, const Id& mid, bool s) {
    if (Thread* t = find(tid)) { bool any = false; for (auto& m : t->messages) { if (m.id == mid) m.starred = s; any |= m.starred; } t->s.starred = any; refresh(*t); touch(); }
}
void MockBackend::setMessageRead(const Id& tid, const Id& mid, bool r) {
    if (Thread* t = find(tid)) { for (auto& m : t->messages) if (m.id == mid) m.unread = !r; refresh(*t); touch(); }
}
void MockBackend::deleteMessage(const Id& tid, const Id& mid) {
    if (Thread* t = find(tid)) {
        t->messages.erase(std::remove_if(t->messages.begin(), t->messages.end(), [&](const Message& m) { return m.id == mid; }), t->messages.end());
        if (t->messages.empty()) deleteForever({tid}); else { refresh(*t); touch(); }
    }
}
void MockBackend::emptyFolder(const Id& l) {
    m_threads.erase(std::remove_if(m_threads.begin(), m_threads.end(), [&](const Thread& t) { return t.s.labels.count(l) > 0; }), m_threads.end());
    touch();
}
std::vector<ThreadFlags> MockBackend::snapshot(const Ids& ids) const {
    std::vector<ThreadFlags> out;
    for (const Id& id : ids) if (auto* t = find(id)) {
        ThreadFlags f; f.id = id; f.labels = t->s.labels; f.unread = t->s.unread; f.starred = t->s.starred; f.important = t->s.important;
        f.muted = t->s.muted; f.snoozedUntil = t->s.snoozedUntil; f.category = t->s.category; out.push_back(f);
    }
    return out;
}
void MockBackend::restore(const std::vector<ThreadFlags>& fl) {
    for (const ThreadFlags& f : fl) if (Thread* t = find(f.id)) {
        t->s.labels = f.labels; t->s.starred = f.starred; t->s.important = f.important; t->s.muted = f.muted; t->s.snoozedUntil = f.snoozedUntil;
        for (auto& m : t->messages) m.unread = f.unread;
        refresh(*t);
    }
    touch();
}

// ---- compose ------------------------------------------------------------------------------------------------------
Id MockBackend::saveDraft(const Draft& d) {
    Draft x = d;
    if (x.id.empty()) x.id = "D" + std::to_string(m_nextId++);
    bool found = false;
    for (auto& e : m_drafts) if (e.id == x.id) { e = x; found = true; }
    if (!found) m_drafts.push_back(x);
    // a draft shows up as a thread with a single draft message (or as a draft inside the thread being replied to)
    Thread* t = x.threadId.empty() ? find("T" + x.id) : find(x.threadId);
    if (!t) {
        m_threads.push_back(Thread{}); t = &m_threads.back();
        t->s.id = "T" + x.id; t->s.labels.insert(sys::DRAFT);
    }
    t->messages.erase(std::remove_if(t->messages.begin(), t->messages.end(), [&](const Message& m) { return m.id == x.id; }), t->messages.end());
    Message m; m.id = x.id; m.from = x.from; m.to = x.to; m.cc = x.cc; m.bcc = x.bcc; m.isDraft = true;
    m.subject = x.subject.empty() ? "(no subject)" : x.subject; m.body = x.body; m.attachments = x.attachments; m.date = time::now();
    t->messages.push_back(m);
    refresh(*t); touch();
    return x.id;
}
void MockBackend::deleteDraft(const Id& id) {
    m_drafts.erase(std::remove_if(m_drafts.begin(), m_drafts.end(), [&](const Draft& d) { return d.id == id; }), m_drafts.end());
    for (size_t i = 0; i < m_threads.size(); ++i) {
        Thread& t = m_threads[i];
        auto before = t.messages.size();
        t.messages.erase(std::remove_if(t.messages.begin(), t.messages.end(), [&](const Message& m) { return m.id == id; }), t.messages.end());
        if (t.messages.size() != before) {
            if (t.messages.empty()) { m_threads.erase(m_threads.begin() + i); break; }
            refresh(t); break;
        }
    }
    touch();
}
bool MockBackend::getDraft(const Id& id, Draft& out) const { for (auto& d : m_drafts) if (d.id == id) { out = d; return true; } return false; }

Id MockBackend::send(const Draft& d, time::Epoch sendAt) {
    if (!d.id.empty()) deleteDraft(d.id);
    Message m; m.id = "M" + std::to_string(m_nextId++); m.from = d.from.email.empty() ? me() : d.from;
    m.to = d.to; m.cc = d.cc; m.bcc = d.bcc; m.subject = d.subject.empty() ? "(no subject)" : d.subject; m.body = d.body;
    m.attachments = d.attachments; m.date = (sendAt > time::now()) ? sendAt : time::now();
    Thread* t = d.threadId.empty() ? nullptr : find(d.threadId);
    bool isNew = (t == nullptr);
    if (!t) { m_threads.push_back(Thread{}); t = &m_threads.back(); t->s.id = "T" + std::to_string(m_nextId++); }
    t->messages.push_back(m);
    t->s.labels.insert(sys::SENT);
    if (sendAt > time::now()) { t->s.scheduledAt = sendAt; t->s.labels.insert(sys::SCHEDULED); }
    else { t->s.labels.insert(sys::OUTBOX); m_pending.push_back({m.id, t->s.id, (float)std::max(0, m_undoWindow), isNew}); }
    refresh(*t); touch();
    return m.id;
}
bool MockBackend::undoSend(const Id& mid) {
    for (size_t i = 0; i < m_pending.size(); ++i) if (m_pending[i].msgId == mid) {
        Pending p = m_pending[i]; m_pending.erase(m_pending.begin() + i);
        if (Thread* t = find(p.threadId)) {
            t->messages.erase(std::remove_if(t->messages.begin(), t->messages.end(), [&](const Message& m) { return m.id == mid; }), t->messages.end());
            t->s.labels.erase(sys::OUTBOX);
            if (t->messages.empty() || p.newThread) deleteForever({p.threadId}); else refresh(*t);
        }
        touch(); return true;
    }
    return false;
}

void MockBackend::addRecentSearch(const std::string& q) {
    std::string s = trim(q); if (s.empty()) return;
    m_recent.erase(std::remove(m_recent.begin(), m_recent.end(), s), m_recent.end());
    m_recent.insert(m_recent.begin(), s); if (m_recent.size() > 8) m_recent.pop_back();
}

// ---- simulated time -----------------------------------------------------------------------------------------------
void MockBackend::requestSync() { if (m_syncLeft <= 0) { m_syncLeft = 1.4f; touch(); } }

void MockBackend::deliverIncoming() {
    static const char* subjects[] = {"Quick question about the build", "Lunch on Friday?", "Your weekly summary is ready"};
    static const char* bodies[] = {"Hey, did the latest build go out to the testers? I can't see it on my side yet.\n\nThanks!",
                                   "A few of us are thinking of trying the new ramen place on Friday around 12:30. Are you in?",
                                   "Here is everything that happened this week: 14 new sign-ups, 3 resolved issues and 1 milestone reached."};
    int k = m_incoming++ % 3;
    Thread& t = addThread(subjects[k], k == 2 ? Category::Updates : Category::Primary, {"INBOX"});
    static const Person senders[] = {{"Sam Whitfield", "sam@whitfield.dev"}, {"Noor Haddad", "noor@haddad.me"}, {"Weekly Digest", "digest@pulse.app"}};
    addMsg(t, senders[k], {me()}, 0, bodies[k], true);
    t.s.important = k != 2;
    refresh(t);
}

void MockBackend::tick(float dt) {
    bool changed = false;
    const time::Epoch now = time::now();
    if (m_syncLeft > 0) { m_syncLeft -= dt; if (m_syncLeft <= 0) { m_syncLeft = 0; deliverIncoming(); changed = true; } }
    for (size_t i = 0; i < m_pending.size();) {
        m_pending[i].left -= dt;
        if (m_pending[i].left <= 0) {
            if (Thread* t = find(m_pending[i].threadId)) { t->s.labels.erase(sys::OUTBOX); refresh(*t); }
            m_pending.erase(m_pending.begin() + i); changed = true;
        } else ++i;
    }
    for (Thread& t : m_threads) {
        if (t.s.snoozedUntil && t.s.snoozedUntil <= now) {   // snooze wake-up: back to the top of the inbox, unread
            t.s.snoozedUntil = 0; t.s.labels.insert(sys::INBOX);
            for (auto& m : t.messages) m.unread = true;
            if (!t.messages.empty()) t.messages.back().date = now;
            refresh(t); changed = true;
        }
        if (t.s.scheduledAt && t.s.scheduledAt <= now) { t.s.scheduledAt = 0; t.s.labels.erase(sys::SCHEDULED); refresh(t); changed = true; }
    }
    if (changed) touch();
}

} // namespace om
