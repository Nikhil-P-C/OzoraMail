// backend/ImapBackend.h - the real MailBackend: IMAP over TLS (993) for reading and actions, SMTP submission with STARTTLS
// (587) for sending, talking to Dovecot/Postfix on the Ozora server.
//
//   * One worker thread + one IMAP connection per mailbox (PERSONAL and every GROUP are separate server accounts).
//   * The UI only ever reads an in-memory cache (fast, lock-protected); the workers fill it and bump revision().
//   * Actions are optimistic: the cache changes immediately, the server operation (UID MOVE / STORE / EXPUNGE) follows,
//     then the affected folders are re-synchronised so the cache converges on the server's truth.
//   * Folders are discovered with LIST special-use attributes; Archive / Junk / Sent are created when missing.
#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include "backend/MailBackend.h"
#include "mail/Imap.h"

namespace om {

struct MailboxCfg { Id scope; std::string name, email, password; };       // scope "" = personal
struct MailConfig {
    std::string imapHost = "mail.ozorastudio.in", smtpHost = "mail.ozorastudio.in";
    int imapPort = 993, smtpPort = 587;
    std::string displayName, caFile;                                       // caFile: extra trusted CA (tests / private CA)
    std::vector<MailboxCfg> boxes;                                         // [0] is the personal mailbox
    int maxPerFolder = 150;                                                // newest N messages cached per folder
    int pollSeconds = 10;
    bool watchOnly = false;                                                // background watcher: Inbox only, no folder creation, no UI
    std::string watchState;                                                // file that remembers the Inbox watermark across restarts (watcher only)
    bool useIdle = true;                                                   // push through IMAP IDLE when the server offers it; polling is the fallback
    bool notify = true;                                                    // in-app banner + system notification for new mail (and, on Android, the background service)
};

class ImapBackend : public MailBackend {
public:
    explicit ImapBackend(MailConfig cfg);
    ~ImapBackend() override;

    uint64_t revision() const override { return m_rev; }
    Account account() const override;
    std::vector<Group> groups() const override;
    std::string addressOf(const Id& scope) const override;
    std::vector<ThreadSummary> list(const Id& scope, Folder folder) const override;
    bool getThread(const Id& id, Thread& out) const override;
    int  unread(const Id& scope, Folder folder) const override;
    std::vector<Person> suggest(const std::string& prefix, int max) const override;
    void archive(const Ids& ids) override { moveEntries(ids, Folder::Archive); }
    void moveToInbox(const Ids& ids) override { moveEntries(ids, Folder::Inbox); }
    void markSpam(const Ids& ids) override { moveEntries(ids, Folder::Spam); }
    void deleteForever(const Ids&) override;
    void setRead(const Ids&, bool read) override;
    std::vector<Folder> foldersOf(const Ids&) const override;
    void restoreFolders(const Ids& ids, const std::vector<Folder>& f) override;
    Id send(const Draft& d) override;
    void refresh(bool reconnect) override;
    bool attachmentData(const Id& id, int index, std::string& name, std::string& data) const override;
    std::string status() const override;
    std::string takeNotice() override;
    std::vector<Arrival> takeArrivals() override;
    void setArrivalHook(std::function<bool(const std::vector<Arrival>&)> h) override;

private:
    struct Entry { Thread t; uint32_t uid = 0, uidValidity = 0; int pending = 0; bool bodyLoaded = false; mutable bool bodyRequested = false; std::string messageId; std::vector<std::string> blobs; };
    struct Job { enum Kind { Sync, Move, Delete, Flag, Body, Send } kind = Sync; Id id; uint32_t uid = 0; Folder from = Folder::Inbox, to = Folder::Inbox; bool on = false;
                 std::string raw, envFrom; std::vector<std::string> rcpts; };
    struct Session;

    Session* sessionFor(const Id& scope) const;
    void moveEntries(const Ids& ids, Folder dest);
    void push(Session& s, Job j);
    void loop(Session& s);
    bool ensure(Session& s);
    bool syncFolder(Session& s, Folder f, bool force);
    bool syncAll(Session& s, bool force, bool inboxOnly = false);
    bool idleCycle(Session& s);
    void runJob(Session& s, Job& j);
    void note(const std::string& m);
    void saveWatchState();
    Entry* findLocked(const Id& id);

    MailConfig m_cfg;
    mutable std::mutex m_mu;
    std::map<Id, Entry> m_entries;
    std::vector<std::unique_ptr<Session>> m_sessions;
    std::deque<std::string> m_notices;
    std::deque<Arrival> m_arrivals;
    std::mutex m_wsMu;
    std::function<bool(const std::vector<Arrival>&)> m_hook;      // guarded by m_mu
    std::atomic<uint64_t> m_rev{1};
    std::atomic<int> m_busy{0}, m_offline{0};
};

} // namespace om
