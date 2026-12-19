// backend/MailBackend.h - THE seam between the front-end and your mail engine.
//
// The UI is written against this interface only. Implement it with your own C++ IMAP/SMTP/SQLite engine and hand an
// instance to MailApp; nothing else in the UI changes. MockBackend (in-memory demo data) is the reference implementation.
//
// Threading contract (deliberately simple): every call is made on the UI thread and must return quickly - serve reads
// from your local cache. Network work happens on your own threads; when anything changes, bump revision() and the UI
// re-queries on its next frame. Mutations are optimistic: apply them to the cache now, sync later.
#pragma once
#include <functional>
#include "backend/Model.h"

namespace om {

// One message that arrived after the first sync (unread, in an Inbox). Drives the in-app banner and the Android notification.
struct Arrival { Id scope, id; std::string box, from, subject; };

class MailBackend {
public:
    virtual ~MailBackend() = default;
    using Ids = std::vector<Id>;

    virtual uint64_t revision() const = 0;                       // increases whenever any visible data changed

    // ---- who am I / which group mailboxes do I belong to ----
    virtual Account            account() const = 0;
    virtual std::vector<Group> groups() const = 0;
    virtual std::string        addressOf(const Id& scope) const = 0;   // personal address or the group's address

    // ---- reading ----
    virtual std::vector<ThreadSummary> list(const Id& scope, Folder folder) const = 0;   // newest first
    virtual bool getThread(const Id& id, Thread& out) const = 0;
    virtual int  unread(const Id& scope, Folder folder) const = 0;
    virtual std::vector<Person> suggest(const std::string& prefix, int max) const = 0;   // address-book lookup for the To field

    // ---- actions (all optimistic) ----
    virtual void archive(const Ids&) = 0;                        // Inbox  -> Archive
    virtual void moveToInbox(const Ids&) = 0;                    // Archive/Spam -> Inbox
    virtual void markSpam(const Ids&) = 0;                       // any -> Spam
    virtual void deleteForever(const Ids&) = 0;
    virtual void setRead(const Ids&, bool read) = 0;
    virtual std::vector<Folder> foldersOf(const Ids&) const = 0; // for Undo: remember where each thread was
    virtual void restoreFolders(const Ids&, const std::vector<Folder>&) = 0;

    // ---- connection feedback (optional; the mock has none) ----
    // Bytes of one attachment of a message (false while the body is still downloading).
    virtual bool attachmentData(const Id&, int, std::string& /*name*/, std::string& /*data*/) const { return false; }
    // Ask the server for news now (pull-to-refresh, REFRESH button, app back in the foreground). `reconnect` also drops the
    // connection first, because after the phone slept it may be dead without anyone having noticed.
    virtual void refresh(bool /*reconnect*/ = false) {}
    virtual std::string status() const { return ""; }          // "" when idle, else "SYNCING" / "OFFLINE" - shown next to the mailbox info line
    virtual std::string takeNotice() { return ""; }            // one pending message for a toast ("SEND FAILED: ..."), or ""

    // New mail since the app started. takeArrivals() is polled by the UI thread (in-app banner). The hook is called on a worker
    // thread as soon as mail lands; return true when it was handled elsewhere (system notification while in the background),
    // which keeps it out of the banner queue.
    virtual std::vector<Arrival> takeArrivals() { return {}; }
    virtual void setArrivalHook(std::function<bool(const std::vector<Arrival>&)>) {}

    // ---- composing ----
    virtual Id send(const Draft& d) = 0;                         // returns the new message id
};

} // namespace om
