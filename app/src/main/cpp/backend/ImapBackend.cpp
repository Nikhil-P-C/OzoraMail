#include <atomic>
#include "backend/ImapBackend.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include "mail/Mime.h"
#include "mail/Smtp.h"

namespace om {

struct ImapBackend::Session {
    MailboxCfg cfg; imap::Client cl;
    std::thread th; std::mutex qmu; std::condition_variable cv; std::deque<Job> q; bool stop = false;
    std::map<Folder, std::string> names; bool online = false; bool reportedOffline = false;
    std::atomic<bool> reconnect{false}, force{false};      // set by refresh(): drop the connection / re-read everything on the next pass
    std::map<Folder, std::pair<uint32_t, uint32_t>> sig;   // (uidNext, exists) of each folder at the last full sync: unchanged = nothing to fetch
    int cycle = 0; std::string err;
    bool noIdle = false;                                    // this connection cannot IDLE (refused / failed): poll instead
    uint32_t inHi = 0, inVal = 0; bool inBase = false;     // Inbox watermark: UIDs above it that arrive unread are "new mail"
};

static const Folder SYNCED[4] = {Folder::Inbox, Folder::Archive, Folder::Spam, Folder::Sent};

ImapBackend::ImapBackend(MailConfig cfg) : m_cfg(std::move(cfg)) {
    for (const MailboxCfg& b : m_cfg.boxes) {
        auto s = std::make_unique<Session>(); s->cfg = b;
        if (!m_cfg.watchState.empty()) {                                           // watcher: resume from the watermark of the last run
            size_t n = 0; if (char* d = (char*)SDL_LoadFile(m_cfg.watchState.c_str(), &n)) {
                for (const std::string& line : split(std::string(d, n), '\n')) { const auto f = split(line, '\t');
                    if (f.size() >= 3 && f[0] == b.scope) { s->inVal = (uint32_t)std::strtoul(f[1].c_str(), nullptr, 10); s->inHi = (uint32_t)std::strtoul(f[2].c_str(), nullptr, 10); s->inBase = s->inHi > 0; } }
                SDL_free(d); }
        }
        m_sessions.push_back(std::move(s));
    }
    for (auto& s : m_sessions) { Session* raw = s.get(); raw->th = std::thread([this, raw] { loop(*raw); }); }   // start only once the list is complete
}
ImapBackend::~ImapBackend() {
    for (auto& s : m_sessions) { { std::lock_guard<std::mutex> l(s->qmu); s->stop = true; } s->cv.notify_all(); }
    for (auto& s : m_sessions) if (s->th.joinable()) s->th.join();
}

// ---- small helpers ----------------------------------------------------------------------------------------------
ImapBackend::Session* ImapBackend::sessionFor(const Id& scope) const { for (auto& s : m_sessions) if (s->cfg.scope == scope) return s.get(); return nullptr; }
ImapBackend::Entry* ImapBackend::findLocked(const Id& id) { auto it = m_entries.find(id); return it == m_entries.end() ? nullptr : &it->second; }
void ImapBackend::note(const std::string& m) { std::lock_guard<std::mutex> l(m_mu); if (m_notices.empty() || m_notices.back() != m) m_notices.push_back(m); }
void ImapBackend::refresh(bool reconnect) {
    for (auto& sp : m_sessions) {
        Session& s = *sp;
        if (reconnect) s.reconnect = true;
        s.force = true;
        bool queued = false;
        { std::lock_guard<std::mutex> l(s.qmu); for (const Job& j : s.q) if (j.kind == Job::Sync) queued = true; }
        if (!queued) { Job j; j.kind = Job::Sync; push(s, j); }
        else s.cv.notify_one();
    }
}

void ImapBackend::push(Session& s, Job j) { { std::lock_guard<std::mutex> l(s.qmu); s.q.push_back(std::move(j)); } s.cv.notify_one(); }

Account ImapBackend::account() const {
    const std::string e = m_cfg.boxes.empty() ? "" : m_cfg.boxes[0].email;
    return Account{m_cfg.displayName.empty() ? e.substr(0, e.find('@')) : m_cfg.displayName, e};
}
std::vector<Group> ImapBackend::groups() const {
    std::vector<Group> g;
    for (size_t i = 1; i < m_cfg.boxes.size(); ++i) g.push_back(Group{m_cfg.boxes[i].scope, m_cfg.boxes[i].name, m_cfg.boxes[i].email, 0});
    return g;
}
std::string ImapBackend::addressOf(const Id& scope) const { for (const auto& b : m_cfg.boxes) if (b.scope == scope) return b.email; return account().email; }
std::string ImapBackend::status() const { return m_offline > 0 ? "OFFLINE" : (m_busy > 0 ? "SYNCING" : ""); }
std::string ImapBackend::takeNotice() { std::lock_guard<std::mutex> l(m_mu); if (m_notices.empty()) return ""; std::string s = m_notices.front(); m_notices.pop_front(); return s; }

// ---- reading (cache only) -----------------------------------------------------------------------------------------
std::vector<ThreadSummary> ImapBackend::list(const Id& scope, Folder folder) const {
    std::vector<ThreadSummary> out; std::lock_guard<std::mutex> l(m_mu);
    for (const auto& kv : m_entries) if (kv.second.t.s.scope == scope && kv.second.t.s.folder == folder) out.push_back(kv.second.t.s);
    std::sort(out.begin(), out.end(), [](const ThreadSummary& a, const ThreadSummary& b) { return a.date > b.date; });
    return out;
}
int ImapBackend::unread(const Id& scope, Folder folder) const {
    int n = 0; std::lock_guard<std::mutex> l(m_mu);
    for (const auto& kv : m_entries) if (kv.second.t.s.scope == scope && kv.second.t.s.folder == folder && kv.second.t.s.unread) ++n;
    return n;
}
bool ImapBackend::attachmentData(const Id& id, int index, std::string& name, std::string& data) const {
    std::lock_guard<std::mutex> l(m_mu);
    auto it = m_entries.find(id);
    if (it == m_entries.end() || it->second.t.messages.empty()) return false;
    const Entry& e = it->second;
    if (index < 0 || index >= (int)e.blobs.size() || index >= (int)e.t.messages[0].attachments.size()) return false;
    name = e.t.messages[0].attachments[index].name; data = e.blobs[index]; return true;
}
bool ImapBackend::getThread(const Id& id, Thread& out) const {
    ImapBackend* self = const_cast<ImapBackend*>(this);
    Session* ses = nullptr; Job job; bool request = false;
    {
        std::lock_guard<std::mutex> l(m_mu);
        auto it = m_entries.find(id); if (it == m_entries.end()) return false;
        const Entry& e = it->second; out = e.t;
        if (!e.bodyLoaded && !e.bodyRequested && e.uid) {                       // full body is fetched on demand
            e.bodyRequested = true; request = true; ses = sessionFor(e.t.s.scope);
            job.kind = Job::Body; job.id = id; job.uid = e.uid; job.from = e.t.s.folder;
        }
    }
    if (request && ses) self->push(*ses, job);
    return true;
}
std::vector<Person> ImapBackend::suggest(const std::string& prefix, int max) const {
    std::vector<Person> out; const std::string p = lower(prefix); if (p.empty()) return out;
    std::lock_guard<std::mutex> l(m_mu);
    auto consider = [&](const Person& c) {
        if (c.email.empty() || !(has(lower(c.name), p) || startsWith(lower(c.email), p))) return;
        for (const Person& o : out) if (lower(o.email) == lower(c.email)) return;
        if ((int)out.size() < max) out.push_back(c);
    };
    for (const auto& kv : m_entries) for (const Message& m : kv.second.t.messages) { consider(m.from); for (const Person& t : m.to) consider(t); }
    return out;
}
std::vector<Folder> ImapBackend::foldersOf(const Ids& ids) const {
    std::vector<Folder> out; std::lock_guard<std::mutex> l(m_mu);
    for (const Id& id : ids) { auto it = m_entries.find(id); out.push_back(it == m_entries.end() ? Folder::Inbox : it->second.t.s.folder); }
    return out;
}

// ---- actions (optimistic cache change, then a job) ------------------------------------------------------------------
void ImapBackend::moveEntries(const Ids& ids, Folder dest) {
    for (const Id& id : ids) {
        Session* ses = nullptr; Job j;
        {
            std::lock_guard<std::mutex> l(m_mu);
            Entry* e = findLocked(id); if (!e || e->t.s.folder == dest) continue;
            j.kind = Job::Move; j.id = id; j.uid = e->uid; j.from = e->t.s.folder; j.to = dest;
            e->t.s.folder = dest; ++e->pending; ses = sessionFor(e->t.s.scope);
            if (!e->uid) { --e->pending; ses = nullptr; }                      // not on the server yet (just moved): next sync reconciles
        }
        if (ses) push(*ses, j);
    }
    ++m_rev;
}
void ImapBackend::restoreFolders(const Ids& ids, const std::vector<Folder>& f) {
    for (size_t i = 0; i < ids.size() && i < f.size(); ++i) moveEntries({ids[i]}, f[i]);
}
void ImapBackend::deleteForever(const Ids& ids) {
    for (const Id& id : ids) {
        Session* ses = nullptr; Job j;
        { std::lock_guard<std::mutex> l(m_mu); Entry* e = findLocked(id); if (!e) continue;
          j.kind = Job::Delete; j.uid = e->uid; j.from = e->t.s.folder; ses = sessionFor(e->t.s.scope); m_entries.erase(id); }
        if (ses && j.uid) push(*ses, j);
    }
    ++m_rev;
}
void ImapBackend::setRead(const Ids& ids, bool read) {
    for (const Id& id : ids) {
        Session* ses = nullptr; Job j;
        {
            std::lock_guard<std::mutex> l(m_mu); Entry* e = findLocked(id); if (!e) continue;
            if (e->t.s.unread == !read) continue;
            e->t.s.unread = !read; for (Message& m : e->t.messages) m.unread = !read;
            j.kind = Job::Flag; j.uid = e->uid; j.from = e->t.s.folder; j.on = read; ses = sessionFor(e->t.s.scope);
        }
        if (ses && j.uid) push(*ses, j);
    }
    ++m_rev;
}

Id ImapBackend::send(const Draft& d) {
    Session* ses = sessionFor(d.scope); if (!ses) ses = m_sessions.empty() ? nullptr : m_sessions[0].get();
    if (!ses) return "";
    mime::Outgoing o;
    o.from = Person{d.scope == PERSONAL ? account().name : ses->cfg.name.substr(0, 1) + lower(ses->cfg.name.substr(1)), ses->cfg.email};
    o.to = d.to; o.cc = d.cc; o.subject = d.subject; o.body = d.body;
    o.messageId = mime::newMessageId(ses->cfg.email.substr(ses->cfg.email.find('@') + 1));
    if (!d.replyToThread.empty()) { std::lock_guard<std::mutex> l(m_mu); if (Entry* e = findLocked(d.replyToThread)) o.inReplyTo = e->messageId; }
    Job j; j.kind = Job::Send; j.raw = mime::buildMessage(o); j.envFrom = ses->cfg.email;
    for (const Person& p : d.to) j.rcpts.push_back(p.email);
    for (const Person& p : d.cc) j.rcpts.push_back(p.email);
    push(*ses, j);
    return o.messageId;
}

// ---- worker -------------------------------------------------------------------------------------------------------
bool ImapBackend::ensure(Session& s) {
    if (s.cl.connected() && s.online) return true;
    s.cl.close(); s.online = false;
    net::Opts no; no.caFile = m_cfg.caFile;
    if (!s.cl.connect(m_cfg.imapHost, m_cfg.imapPort, no) || !s.cl.login(s.cfg.email, s.cfg.password)) {
        if (!s.reportedOffline) { s.reportedOffline = true; ++m_offline; }
        note("CANNOT CONNECT: " + s.cl.error()); return false;
    }
    std::vector<imap::Folder> fl; if (!s.cl.list(fl)) { note("FOLDER LIST FAILED: " + s.cl.error()); return false; }
    auto find = [&](const char* attr, std::initializer_list<const char*> names) -> std::string {
        for (const auto& f : fl) if (has(f.attrs, attr)) return f.name;
        for (const char* n : names) for (const auto& f : fl) if (lower(f.name) == n) return f.name;
        return "";
    };
    s.names[Folder::Inbox] = "INBOX";
    struct Want { Folder f; const char* attr; std::initializer_list<const char*> alt; const char* make; };
    const Want wants[] = {{Folder::Archive, "\\archive", {"archive", "archives"}, "Archive"}, {Folder::Spam, "\\junk", {"junk", "spam", "junk e-mail"}, "Junk"}, {Folder::Sent, "\\sent", {"sent", "sent items", "sent mail"}, "Sent"}};
    for (const Want& w : wants) {
        std::string n = find(w.attr, w.alt);
        if (n.empty() && m_cfg.watchOnly) continue;                                // the watcher only needs the Inbox
        if (n.empty()) { if (!s.cl.create(w.make)) { note(std::string("CANNOT CREATE FOLDER ") + w.make + ": " + s.cl.error()); return false; } n = w.make; }
        s.names[w.f] = n;
    }
    s.online = true; s.noIdle = false; if (s.reportedOffline) { s.reportedOffline = false; --m_offline; }
    return true;
}

// false = the connection (or the folder) did not answer; the caller reconnects and tries once more.
bool ImapBackend::syncFolder(Session& s, Folder f, bool force) {
    imap::SelectInfo info; if (!s.cl.select(s.names[f], info)) { s.err = s.cl.error(); return false; }
    const auto sig = std::make_pair(info.uidNext, info.exists);
    {   // nothing new and nothing gone since the last full pass: skip the heavy part (flag changes are caught every 5th poll)
        auto it = s.sig.find(f);
        if (!force && it != s.sig.end() && it->second == sig && (s.cycle % 5) != 0) return true;
    }
    std::vector<uint32_t> uids; if (!s.cl.searchAll(uids)) { s.err = s.cl.error(); return false; }
    std::sort(uids.begin(), uids.end());
    if ((int)uids.size() > m_cfg.maxPerFolder) uids.erase(uids.begin(), uids.end() - m_cfg.maxPerFolder);

    std::vector<uint32_t> known;
    {
        std::lock_guard<std::mutex> l(m_mu);
        for (auto it = m_entries.begin(); it != m_entries.end();) {                       // UIDVALIDITY changed: every UID is stale
            Entry& e = it->second;
            if (e.t.s.scope == s.cfg.scope && e.t.s.folder == f && e.uid && e.uidValidity && e.uidValidity != info.uidValidity && !e.pending) it = m_entries.erase(it);
            else { if (e.t.s.scope == s.cfg.scope && e.t.s.folder == f && e.uid) known.push_back(e.uid); ++it; }
        }
    }
    std::vector<uint32_t> fresh; for (uint32_t u : uids) if (!std::binary_search(known.begin(), known.end(), u) && !std::count(known.begin(), known.end(), u)) fresh.push_back(u);
    std::vector<imap::Msg> got, flags;
    if (!fresh.empty() && !s.cl.fetchHeaders(fresh, got)) { s.err = s.cl.error(); return false; }
    if (!s.cl.fetchFlags(flags)) { s.err = s.cl.error(); return false; }

    std::unique_lock<std::mutex> l(m_mu);
    for (const imap::Msg& m : got) {
        const mime::Headers h = mime::parseHeaders(m.header);
        std::string mid = h.get("message-id");
        Entry e; e.uid = m.uid; e.uidValidity = info.uidValidity; e.messageId = mid;
        ThreadSummary& t = e.t.s;
        t.id = s.cfg.scope + ":" + (mid.empty() ? std::string("u") + std::to_string(f == Folder::Inbox ? 0 : (int)f) + "-" + std::to_string(m.uid) : [&] { char b[16]; std::snprintf(b, sizeof b, "%08x", fnv1a(mid)); return std::string(b) + (f == Folder::Sent ? "s" : ""); }());   // a copy mailed to yourself must not collide with its Sent copy
        t.scope = s.cfg.scope; t.folder = f;
        t.subject = mime::decodeWords(h.get("subject")); if (t.subject.empty()) t.subject = "(no subject)";
        t.date = mime::parseDate(h.get("date"), mime::parseInternalDate(m.internalDate));
        const auto from = mime::parseAddresses(h.get("from"));
        t.lastFrom = from.empty() ? Person{"", "unknown"} : from[0]; t.senders = t.lastFrom.display();
        if (f == Folder::Sent) { const auto to = mime::parseAddresses(h.get("to")); t.senders = "TO  "; for (size_t i = 0; i < to.size(); ++i) t.senders += (i ? ", " : "") + to[i].display(); if (to.empty()) t.senders += "(NO RECIPIENT)"; }
        t.unread = !m.seen; t.count = 1;
        const mime::Body b = mime::parseMessage(m.header + "\r\n\r\n" + m.text);
        std::string sn; for (char c : b.text) { if (c == '\n' || c == '\r') c = ' '; if (c == ' ' && !sn.empty() && sn.back() == ' ') continue; sn += c; if (sn.size() > 140) break; }
        t.snippet = trim(sn);
        t.hasAttachment = !b.attachments.empty() || has(lower(h.get("content-type")), "multipart/mixed");
        Message msg; msg.id = t.id; msg.from = t.lastFrom; msg.to = mime::parseAddresses(h.get("to")); msg.cc = mime::parseAddresses(h.get("cc"));
        msg.subject = t.subject; msg.date = t.date; msg.body = b.text; msg.attachments = b.attachments; msg.unread = t.unread;
        e.t.messages = {msg};
        auto it = m_entries.find(t.id);
        if (it != m_entries.end() && it->second.pending > 0) continue;                  // an optimistic move is in flight: keep local state
        if (it != m_entries.end() && it->second.t.s.folder == f && it->second.bodyLoaded) { it->second.uid = m.uid; it->second.uidValidity = info.uidValidity; continue; }
        m_entries[t.id] = e;
    }
    std::map<uint32_t, bool> seen; for (const imap::Msg& m : flags) seen[m.uid] = m.seen;
    for (auto it = m_entries.begin(); it != m_entries.end();) {
        Entry& e = it->second;
        if (e.t.s.scope != s.cfg.scope || e.t.s.folder != f || e.pending) { ++it; continue; }
        const bool onServer = e.uid && std::binary_search(uids.begin(), uids.end(), e.uid);
        if (!onServer) { it = m_entries.erase(it); continue; }                          // gone from the server (or a stale optimistic ghost)
        auto fl = seen.find(e.uid);
        if (fl != seen.end()) { e.t.s.unread = !fl->second; for (Message& m : e.t.messages) m.unread = !fl->second; }
        ++it;
    }
    s.sig[f] = sig;
    ++m_rev;
    std::vector<Arrival> arrived;
    if (f == Folder::Inbox) {                                                           // new mail = unread, unseen UID above the watermark
        const bool reset = !s.inBase || s.inVal != info.uidValidity;                    // first pass / UIDVALIDITY change: just learn the baseline
        if (!reset) for (const imap::Msg& m : got) {
            if (m.uid <= s.inHi || m.seen) continue;
            for (auto& kv : m_entries) if (kv.second.uid == m.uid && kv.second.t.s.scope == s.cfg.scope && kv.second.t.s.folder == f) {
                const ThreadSummary& t = kv.second.t.s;
                arrived.push_back(Arrival{s.cfg.scope, t.id, s.cfg.scope.empty() ? "PERSONAL" : s.cfg.name, t.lastFrom.display(), t.subject}); break; }
        }
        if (!uids.empty()) s.inHi = std::max(s.inHi, uids.back());
        s.inVal = info.uidValidity; s.inBase = true;
        if (!m_cfg.watchState.empty()) saveWatchState();
    }
    l.unlock();
    if (!arrived.empty()) {
        std::function<bool(const std::vector<Arrival>&)> hook; { std::lock_guard<std::mutex> g(m_mu); hook = m_hook; }
        const bool handled = hook && hook(arrived);
        if (!handled) { std::lock_guard<std::mutex> g(m_mu); for (auto& a : arrived) m_arrivals.push_back(a); while (m_arrivals.size() > 20) m_arrivals.pop_front(); }
    }
    return true;
}
void ImapBackend::saveWatchState() {
    std::lock_guard<std::mutex> g(m_wsMu); std::string t;
    for (auto& s : m_sessions) t += s->cfg.scope + "\t" + std::to_string(s->inVal) + "\t" + std::to_string(s->inHi) + "\n";
    SDL_SaveFile(m_cfg.watchState.c_str(), t.data(), t.size());
}
std::vector<Arrival> ImapBackend::takeArrivals() {
    std::lock_guard<std::mutex> l(m_mu); std::vector<Arrival> v(m_arrivals.begin(), m_arrivals.end()); m_arrivals.clear(); return v;
}
void ImapBackend::setArrivalHook(std::function<bool(const std::vector<Arrival>&)> h) { std::lock_guard<std::mutex> l(m_mu); m_hook = std::move(h); }

bool ImapBackend::syncAll(Session& s, bool force, bool inboxOnly) {
    ++s.cycle;
    for (int attempt = 0; attempt < 2; ++attempt) {
        bool ok = true;
        for (int i = 0; i < (m_cfg.watchOnly || inboxOnly ? 1 : 4); ++i) if (!syncFolder(s, SYNCED[i], force)) { ok = false; break; }
        if (ok) return true;
        s.cl.close(); s.online = false;                                   // dead or confused connection: start over once
        if (attempt == 0 && ensure(s)) { force = true; continue; }
        break;
    }
    note("SYNC FAILED: " + s.err); return false;
}

void ImapBackend::runJob(Session& s, Job& j) {
    switch (j.kind) {
        case Job::Sync: syncAll(s, s.force.exchange(false)); break;
        case Job::Move: {
            imap::SelectInfo info;
            bool ok = s.cl.select(s.names[j.from], info) && s.cl.moveTo(j.uid, s.names[j.to]);
            { std::lock_guard<std::mutex> l(m_mu); if (Entry* e = findLocked(j.id)) { if (e->pending > 0) --e->pending; } }
            if (!ok) note("MOVE FAILED: " + s.cl.error());
            syncFolder(s, j.from, true); syncFolder(s, j.to, true); break;
        }
        case Job::Delete: { imap::SelectInfo info; if (!(s.cl.select(s.names[j.from], info) && s.cl.remove(j.uid))) { note("DELETE FAILED: " + s.cl.error()); syncFolder(s, j.from, true); } break; }
        case Job::Flag: { imap::SelectInfo info; if (!(s.cl.select(s.names[j.from], info) && s.cl.setFlag(j.uid, "\\Seen", j.on))) note("COULD NOT UPDATE READ STATE: " + s.cl.error()); break; }
        case Job::Body: {
            imap::SelectInfo info; std::string raw;
            if (!(s.cl.select(s.names[j.from], info) && s.cl.fetchFull(j.uid, raw))) { note("COULD NOT LOAD MESSAGE: " + s.cl.error()); std::lock_guard<std::mutex> l(m_mu); if (Entry* e = findLocked(j.id)) e->bodyRequested = false; break; }
            const mime::Body b = mime::parseMessage(raw);
            const size_t sp = raw.find("\r\n\r\n"); const mime::Headers h = mime::parseHeaders(sp == std::string::npos ? raw : raw.substr(0, sp));
            std::lock_guard<std::mutex> l(m_mu);
            if (Entry* e = findLocked(j.id)) {
                if (!e->t.messages.empty()) { Message& m = e->t.messages[0]; m.body = b.text; m.attachments = b.attachments; e->blobs = b.blobs; const auto to = mime::parseAddresses(h.get("to")), cc = mime::parseAddresses(h.get("cc")); if (!to.empty()) m.to = to; m.cc = cc; }
                e->bodyLoaded = true; e->t.s.hasAttachment = e->t.s.hasAttachment || !b.attachments.empty();
            }
            ++m_rev; break;
        }
        case Job::Send: {
            net::Opts no; no.caFile = m_cfg.caFile; std::string err;
            if (!smtp::send(m_cfg.smtpHost, m_cfg.smtpPort, no, s.cfg.email, s.cfg.password, j.envFrom, j.rcpts, j.raw, err)) { note("SEND FAILED: " + err); break; }
            if (!s.cl.append(s.names[Folder::Sent], "\\Seen", j.raw)) note("SENT, BUT COULD NOT SAVE A COPY: " + s.cl.error());   // Postfix does not file Sent copies
            break;
        }
    }
}

// Push: sit in IDLE on the Inbox. The server answers the moment a message arrives, is removed or changes, so new mail shows up in
// about a second and nothing is polled. The wait is cut into 1 s slices so the worker still notices a queued action, a refresh
// or shutdown quickly; every ~8 minutes it re-issues IDLE (servers and NATs drop silent connections). Returns false when the
// connection is gone (the loop reconnects); an IDLE the server refuses just turns push off for this connection.
bool ImapBackend::idleCycle(Session& s) {
    imap::SelectInfo info;
    if (!s.cl.select("INBOX", info)) { s.cl.close(); s.online = false; return false; }
    if (!s.cl.idleBegin()) { if (!s.cl.connected()) { s.online = false; return false; } s.noIdle = true; return false; }
    const auto t0 = std::chrono::steady_clock::now();
    bool change = false, dead = false;
    for (;;) {
        { std::lock_guard<std::mutex> l(s.qmu); if (s.stop || !s.q.empty() || s.reconnect) break; }
        const int r = s.cl.idleWait(1000);
        if (r < 0) { dead = true; break; }
        if (r > 0) { change = true; break; }
        if (std::chrono::steady_clock::now() - t0 > std::chrono::minutes(8)) break;
    }
    if (dead || !s.cl.idleEnd()) { s.cl.close(); s.online = false; return false; }
    if (change) syncAll(s, true, true);                                                // only the Inbox changed: fetch just that
    return true;
}

void ImapBackend::loop(Session& s) {
    bool first = true;
    for (;;) {
        Job j; bool have = false; bool pushed = false;
        if (!first && m_cfg.useIdle && !s.noIdle && s.online && s.cl.connected() && s.cl.hasCap("IDLE")) {
            bool quiet; { std::lock_guard<std::mutex> l(s.qmu); quiet = !s.stop && s.q.empty() && !s.reconnect; }
            if (quiet) pushed = idleCycle(s);                    // returns on a change, a queued job, a refresh, shutdown or the 8 min renewal
        }
        {
            std::unique_lock<std::mutex> l(s.qmu);
            if (!s.stop && s.q.empty() && !first && !pushed) s.cv.wait_for(l, std::chrono::seconds(s.online ? m_cfg.pollSeconds : 12), [&] { return s.stop || !s.q.empty(); });
            if (s.stop) break;
            if (!s.q.empty() && !first) { j = std::move(s.q.front()); s.q.pop_front(); have = true; }
        }
        ++m_busy;
        if (s.reconnect.exchange(false)) { s.cl.close(); s.online = false; }             // the app came back from the background
        if (!ensure(s)) { --m_busy; first = false; if (have) push(s, j); continue; }       // keep the job, retry after the back-off wait
        if (first || !have) { syncAll(s, first || s.force.exchange(false)); first = false; }
        else runJob(s, j);
        if (!s.cl.connected()) s.online = false;
        --m_busy;
    }
    s.cl.close();
}

} // namespace om
