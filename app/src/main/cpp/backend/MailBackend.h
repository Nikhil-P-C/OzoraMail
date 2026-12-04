// backend/MailBackend.h - THE seam between the front-end and your mail engine.
//
// The UI is written against this interface only. Implement it with your own C++ IMAP/SMTP/SQLite engine and hand an
// instance to MailApp; nothing else in the UI changes. MockBackend (in-memory demo data) is the reference implementation.
//
// Threading contract (kept deliberately simple): every call is made on the UI thread and must return quickly - serve
// reads from your local cache. Network work happens on your own threads; when anything changes, bump revision() and the
// UI re-queries on its next frame. Mutations are optimistic: apply them to the cache immediately, sync later.
#pragma once
#include <memory>
#include "backend/Model.h"

namespace om {

class MailBackend {
public:
    virtual ~MailBackend() = default;

    // ---- change tracking / sync ---------------------------------------------------------------------------------------
    virtual uint64_t  revision() const = 0;               // increases whenever any visible data changed
    virtual SyncState syncState() const = 0;
    virtual void      requestSync() = 0;                  // pull-to-refresh
    virtual void      tick(float dt) { (void)dt; }        // called every frame: run snooze wake-ups, scheduled sends, undo-send timers

    // ---- accounts / labels / contacts ---------------------------------------------------------------------------------
    virtual std::vector<Account> accounts() const = 0;
    virtual int  currentAccount() const = 0;
    virtual void switchAccount(int index) = 0;
    virtual std::vector<Label> labels() const = 0;        // system labels first, then user labels; counts filled in
    virtual Id   createLabel(const std::string& name, Color color) = 0;
    virtual void renameLabel(const Id& id, const std::string& name) = 0;
    virtual void setLabelColor(const Id& id, Color color) = 0;
    virtual void setLabelVisible(const Id& id, bool visible) = 0;
    virtual void deleteLabel(const Id& id) = 0;
    virtual std::vector<Person> suggestContacts(const std::string& prefix, int max) const = 0;

    // ---- reading ------------------------------------------------------------------------------------------------------
    virtual std::vector<ThreadSummary> listThreads(const ListRequest& req) const = 0;
    virtual bool getThread(const Id& id, Thread& out) const = 0;
    virtual int  unreadCount(const Id& labelId, int category = -1) const = 0;

    // ---- bulk thread actions (all optimistic) -------------------------------------------------------------------------
    using Ids = std::vector<Id>;
    virtual void archive(const Ids&) = 0;                 // remove INBOX
    virtual void moveToInbox(const Ids&) = 0;
    virtual void trash(const Ids&) = 0;
    virtual void deleteForever(const Ids&) = 0;
    virtual void markSpam(const Ids&) = 0;
    virtual void notSpam(const Ids&) = 0;
    virtual void setRead(const Ids&, bool read) = 0;
    virtual void setStarred(const Ids&, bool starred) = 0;
    virtual void setImportant(const Ids&, bool important) = 0;
    virtual void setMuted(const Ids&, bool muted) = 0;
    virtual void snooze(const Ids&, time::Epoch until) = 0;
    virtual void unsnooze(const Ids&) = 0;
    virtual void moveToLabel(const Ids&, const Id& labelId) = 0;       // removes INBOX, adds label
    virtual void applyLabels(const Ids&, const std::vector<Id>& add, const std::vector<Id>& remove) = 0;
    virtual void setMessageStarred(const Id& threadId, const Id& messageId, bool starred) = 0;
    virtual void setMessageRead(const Id& threadId, const Id& messageId, bool read) = 0;
    virtual void deleteMessage(const Id& threadId, const Id& messageId) = 0;
    virtual void emptyFolder(const Id& labelId) = 0;                    // Trash / Spam
    virtual std::vector<ThreadFlags> snapshot(const Ids&) const = 0;    // for Undo
    virtual void restore(const std::vector<ThreadFlags>&) = 0;

    // ---- composing ----------------------------------------------------------------------------------------------------
    virtual Id   saveDraft(const Draft& d) = 0;                         // returns draft id (new or same)
    virtual void deleteDraft(const Id& draftId) = 0;
    virtual bool getDraft(const Id& draftId, Draft& out) const = 0;
    virtual Id   send(const Draft& d, time::Epoch sendAt) = 0;            // sendAt 0 = now (after the undo window). Returns message id.
    virtual bool undoSend(const Id& messageId) = 0;                     // true if it was still cancellable
    virtual void setUndoWindow(int seconds) = 0;

    // ---- search history -----------------------------------------------------------------------------------------------
    virtual std::vector<std::string> recentSearches() const = 0;
    virtual void addRecentSearch(const std::string& q) = 0;
    virtual void clearRecentSearches() = 0;

    // ---- storage usage (bytes) for Settings ---------------------------------------------------------------------------
    virtual int64_t storageUsed() const { return 0; }
    virtual int64_t storageQuota() const { return 0; }
};

} // namespace om
