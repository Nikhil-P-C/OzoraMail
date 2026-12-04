// backend/Model.h - the data the front-end shows. Plain structs, no behaviour: the C++ mail engine you write later
// fills these in; the UI never sees IMAP/SMTP/MIME.
#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include "core/Time.h"
#include "core/Util.h"

namespace om {

using Id = std::string;

// ---- well-known system label ids (what the drawer lists) ------------------------------------------------------------
namespace sys {
inline const char* INBOX = "INBOX";       inline const char* STARRED = "STARRED";   inline const char* SNOOZED = "SNOOZED";
inline const char* IMPORTANT = "IMPORTANT"; inline const char* SENT = "SENT";       inline const char* SCHEDULED = "SCHEDULED";
inline const char* OUTBOX = "OUTBOX";     inline const char* DRAFT = "DRAFT";       inline const char* ALL = "ALL";
inline const char* SPAM = "SPAM";         inline const char* TRASH = "TRASH";
inline const char* UNREAD = "UNREAD";     // virtual: only used by "Unread" filters
}

enum class Category { Primary = 0, Social, Promotions, Updates, Forums };
inline const char* categoryName(Category c) {
    switch (c) { case Category::Primary: return "Primary"; case Category::Social: return "Social"; case Category::Promotions: return "Promotions";
                 case Category::Updates: return "Updates"; default: return "Forums"; }
}

struct Person {
    std::string name, email;
    std::string display() const { return name.empty() ? email : name; }
    std::string firstName() const { std::string d = display(); size_t p = d.find(' '); return p == std::string::npos ? d : d.substr(0, p); }
    std::string full() const { return name.empty() ? email : name + " <" + email + ">"; }
};

struct Attachment { std::string name, mime; int64_t size = 0; };

struct Message {
    Id id;
    Person from;
    std::vector<Person> to, cc, bcc;
    std::string subject;
    time::Epoch date = 0;
    std::string body;                 // plain text (HTML -> text conversion is the engine's job)
    std::vector<Attachment> attachments;
    bool unread = false, starred = false, isDraft = false;
};

struct Label {
    Id id, name;
    bool system = false;
    Color color{102, 102, 102, 255};
    bool showInList = true;           // "Show in label list" setting
    int unread = 0, total = 0;
};

struct Account { std::string name, email; Color color{79, 70, 229, 255}; };

struct ThreadSummary {
    Id id, subject, snippet;
    std::string senders;              // "Priya, me, Daniel" - precomputed for the list row
    Person lastFrom;
    time::Epoch date = 0;
    int count = 1;
    bool unread = false, starred = false, important = false, hasAttachment = false, muted = false, hasDraft = false;
    Category category = Category::Primary;
    std::vector<Id> userLabels;       // label chips (system labels excluded)
    std::set<Id> labels;              // every label id, system ones included
    time::Epoch snoozedUntil = 0, scheduledAt = 0;
};

struct Thread { ThreadSummary s; std::vector<Message> messages; };

// A thread's mutable state - enough to undo any bulk action (archive, trash, snooze, move ...).
struct ThreadFlags {
    Id id; std::set<Id> labels; bool unread = false, starred = false, important = false, muted = false;
    time::Epoch snoozedUntil = 0; Category category = Category::Primary;
};

struct Draft {
    Id id, threadId, inReplyToMessage;
    Person from;
    std::vector<Person> to, cc, bcc;
    std::string subject, body;
    std::vector<Attachment> attachments;
    time::Epoch scheduleAt = 0;
};

struct ListRequest {
    Id labelId = sys::INBOX;          // system or user label id
    int category = -1;                // -1 = ignore, else (int)Category (only meaningful with INBOX)
    std::string query;                // Gmail search syntax; when non-empty `labelId` is ignored
    int limit = 500;
};

enum class SyncState { Idle, Syncing, Offline };

} // namespace om
