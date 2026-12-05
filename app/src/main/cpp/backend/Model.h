// backend/Model.h - the data the front-end shows. Plain structs, no behaviour: the C++ mail engine you write later
// fills these in; the UI never sees IMAP/SMTP/MIME.
//
// Two mailboxes exist side by side:
//   * PERSONAL  - mail addressed to you                      (scope id == "")
//   * GROUP     - shared mail of a team / alias, e.g. studio@  (scope id == Group::id)
// Each mailbox has the same three folders the UI shows: Inbox, Archive, Spam.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "core/Time.h"
#include "core/Util.h"

namespace om {

using Id = std::string;
inline const Id PERSONAL = "";                          // scope id of the personal mailbox

enum class Folder { Inbox = 0, Archive, Spam, Sent };
inline const char* folderName(Folder f) {
    switch (f) { case Folder::Inbox: return "INBOX"; case Folder::Archive: return "ARCHIVE"; case Folder::Spam: return "SPAM"; default: return "SENT"; }
}

struct Person {
    std::string name, email;
    std::string display() const { return name.empty() ? email : name; }
    std::string full() const { return name.empty() ? email : name + " <" + email + ">"; }
};

struct Attachment { std::string name; int64_t size = 0; };

struct Message {
    Id id;
    Person from;
    std::vector<Person> to, cc;
    std::string subject, body;                 // plain text (HTML -> text is the engine's job)
    time::Epoch date = 0;
    std::vector<Attachment> attachments;
    bool unread = false;
};

struct Account { std::string name, email; };
struct Group   { Id id; std::string name, address; int members = 1; };

struct ThreadSummary {
    Id id, scope, subject, snippet;
    std::string senders;                       // "Priya, me, Daniel" - precomputed for the list row
    Person lastFrom;
    time::Epoch date = 0;
    int count = 1;
    bool unread = false, hasAttachment = false;
    Folder folder = Folder::Inbox;
};

struct Thread { ThreadSummary s; std::vector<Message> messages; };

struct Draft {
    Id scope = PERSONAL;                       // which mailbox it is sent from (personal or a group address)
    Id replyToThread;                          // non-empty: append to that thread
    Person from;
    std::vector<Person> to, cc;
    std::string subject, body;
};

} // namespace om
