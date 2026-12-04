// backend/MockBackend.h - in-memory MailBackend with realistic demo data. Reference implementation of the contract in
// MailBackend.h: use it to develop/test the UI without a server, and as a behavioural spec for the real engine.
#pragma once
#include <functional>
#include <map>
#include "backend/MailBackend.h"

namespace om {

class MockBackend : public MailBackend {
public:
    MockBackend();

    uint64_t  revision() const override { return m_rev; }
    SyncState syncState() const override { return m_syncLeft > 0 ? SyncState::Syncing : SyncState::Idle; }
    void      requestSync() override;
    void      tick(float dt) override;

    std::vector<Account> accounts() const override { return m_accounts; }
    int  currentAccount() const override { return m_account; }
    void switchAccount(int i) override { if (i >= 0 && i < (int)m_accounts.size()) { m_account = i; touch(); } }
    std::vector<Label> labels() const override;
    Id   createLabel(const std::string& name, Color color) override;
    void renameLabel(const Id& id, const std::string& name) override;
    void setLabelColor(const Id& id, Color c) override;
    void setLabelVisible(const Id& id, bool v) override;
    void deleteLabel(const Id& id) override;
    std::vector<Person> suggestContacts(const std::string& prefix, int max) const override;

    std::vector<ThreadSummary> listThreads(const ListRequest& req) const override;
    bool getThread(const Id& id, Thread& out) const override;
    int  unreadCount(const Id& labelId, int category = -1) const override;

    void archive(const Ids&) override;           void moveToInbox(const Ids&) override;
    void trash(const Ids&) override;             void deleteForever(const Ids&) override;
    void markSpam(const Ids&) override;          void notSpam(const Ids&) override;
    void setRead(const Ids&, bool) override;     void setStarred(const Ids&, bool) override;
    void setImportant(const Ids&, bool) override; void setMuted(const Ids&, bool) override;
    void snooze(const Ids&, time::Epoch) override; void unsnooze(const Ids&) override;
    void moveToLabel(const Ids&, const Id&) override;
    void applyLabels(const Ids&, const std::vector<Id>&, const std::vector<Id>&) override;
    void setMessageStarred(const Id&, const Id&, bool) override;
    void setMessageRead(const Id&, const Id&, bool) override;
    void deleteMessage(const Id&, const Id&) override;
    void emptyFolder(const Id& labelId) override;
    std::vector<ThreadFlags> snapshot(const Ids&) const override;
    void restore(const std::vector<ThreadFlags>&) override;

    Id   saveDraft(const Draft& d) override;
    void deleteDraft(const Id& id) override;
    bool getDraft(const Id& id, Draft& out) const override;
    Id   send(const Draft& d, time::Epoch sendAt) override;
    bool undoSend(const Id& messageId) override;
    void setUndoWindow(int s) override { m_undoWindow = s; }

    std::vector<std::string> recentSearches() const override { return m_recent; }
    void addRecentSearch(const std::string& q) override;
    void clearRecentSearches() override { m_recent.clear(); }
    int64_t storageUsed() const override { return 4'600'000'000LL; }
    int64_t storageQuota() const override { return 15'000'000'000LL; }

private:
    struct Pending { Id msgId, threadId; float left; bool newThread; };

    void touch() { ++m_rev; }
    Thread* find(const Id& id);
    const Thread* find(const Id& id) const;
    void refresh(Thread& t) const;                        // recompute summary from messages
    bool inFolder(const Thread& t, const Id& label) const;
    void seed();
    Thread& addThread(const std::string& subject, Category cat, std::initializer_list<const char*> labels);
    Message& addMsg(Thread& t, const Person& from, std::vector<Person> to, int minutesAgo, const std::string& body, bool unread = false);
    void foreach(const Ids& ids, const std::function<void(Thread&)>& fn);
    Person me() const { return Person{m_accounts[m_account].name, m_accounts[m_account].email}; }
    void deliverIncoming();

    std::vector<Account> m_accounts;
    int m_account = 0;
    std::vector<Thread> m_threads;
    std::vector<Label> m_userLabels;
    std::vector<Draft> m_drafts;
    std::vector<Pending> m_pending;
    std::vector<std::string> m_recent;
    std::vector<Person> m_contacts;
    uint64_t m_rev = 1;
    float m_syncLeft = 0;
    int m_undoWindow = 5, m_nextId = 1000, m_incoming = 0;
};

} // namespace om
