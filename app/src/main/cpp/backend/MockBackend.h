// backend/MockBackend.h - in-memory MailBackend with demo data. Reference implementation of the contract in
// MailBackend.h: develop and test the UI without a server, and use it as the behavioural spec for the real engine.
#pragma once
#include "backend/MailBackend.h"

namespace om {

class MockBackend : public MailBackend {
public:
    MockBackend();

    uint64_t revision() const override { return m_rev; }
    Account account() const override { return m_acc; }
    std::vector<Group> groups() const override { return m_groups; }
    std::string addressOf(const Id& scope) const override;

    std::vector<ThreadSummary> list(const Id& scope, Folder folder) const override;
    bool getThread(const Id& id, Thread& out) const override;
    int  unread(const Id& scope, Folder folder) const override;
    std::vector<Person> suggest(const std::string& prefix, int max) const override;

    void archive(const Ids&) override;
    void moveToInbox(const Ids&) override;
    void markSpam(const Ids&) override;
    void deleteForever(const Ids&) override;
    void setRead(const Ids&, bool read) override;
    std::vector<Folder> foldersOf(const Ids&) const override;
    void restoreFolders(const Ids&, const std::vector<Folder>&) override;

    Id send(const Draft& d) override;

private:
    Thread* find(const Id& id);
    const Thread* find(const Id& id) const;
    void refresh(Thread& t) const;
    void move(const Ids& ids, Folder to);
    Thread& add(const Id& scope, Folder f, const std::string& subject);
    Message& msg(Thread& t, const Person& from, std::vector<Person> to, int minutesAgo, const std::string& body, bool unread = false);
    void deliver(const Id& scope, const Person& from, const std::vector<Person>& to, const std::string& subject, const std::string& body);
    void seed();

    Account m_acc{"Aria Vale", "aria@ozora.mail"};
    std::vector<Group> m_groups;
    std::vector<Thread> m_threads;
    std::vector<Person> m_contacts;
    uint64_t m_rev = 1;
    int m_next = 1000;
};

} // namespace om
