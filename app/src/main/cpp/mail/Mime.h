// mail/Mime.h - everything about the *format* of mail: RFC 2047 header words, addresses, dates, MIME parsing for display
// and MIME building for sending. Pure functions, no I/O.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "backend/Model.h"

namespace om::mime {

std::string b64decode(const std::string& s);
std::string b64encode(const std::string& s, bool wrap76 = false);
std::string qpdecode(const std::string& s, bool header = false);
std::string toUtf8(const std::string& data, const std::string& charset);        // utf-8 / ascii / latin1 / windows-1252 -> utf-8
std::string decodeWords(const std::string& header);                             // "=?UTF-8?B?...?=" -> UTF-8
std::string encodeWord(const std::string& s);                                   // non-ASCII header text -> "=?UTF-8?B?...?="
std::vector<Person> parseAddresses(const std::string& header);
time::Epoch parseDate(const std::string& rfc2822, time::Epoch fallback = 0);    // "Fri, 4 Dec 2026 10:10:00 +0530"
time::Epoch parseInternalDate(const std::string& imap);                         // "04-Dec-2026 10:10:00 +0530"

struct Headers {
    std::vector<std::pair<std::string, std::string>> v;                         // unfolded, names lower-case
    std::string get(const std::string& name) const;
};
Headers parseHeaders(const std::string& block);

struct Body { std::string text; std::vector<Attachment> attachments; std::vector<std::string> blobs; };   // blobs[i] = decoded bytes of attachments[i]
// Parse a (possibly truncated) raw message into display text and attachment list.
Body parseMessage(const std::string& raw);
std::string htmlToText(const std::string& html);

struct Outgoing {
    Person from; std::vector<Person> to, cc; std::string subject, body, messageId, inReplyTo;
    time::Epoch date = 0;
};
std::string buildMessage(const Outgoing& o);                                    // CRLF-terminated RFC 5322 text/plain message
std::string newMessageId(const std::string& domain);

} // namespace om::mime
