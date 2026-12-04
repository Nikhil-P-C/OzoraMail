// backend/SearchQuery.h - Gmail search syntax: parser + matcher. The UI uses the parser for filter chips and
// suggestions; MockBackend uses the matcher. A real engine can reuse it or translate the parsed terms into SQL.
//
//   from:x to:x cc:x bcc:x subject:x label:x in:inbox|sent|drafts|trash|spam|starred|snoozed|anywhere
//   is:unread|read|starred|important|snoozed|muted   has:attachment   filename:x   category:social|promotions|updates|forums
//   before:2026/12/01 after:2026/11/01 older_than:7d newer_than:2w   larger:5M smaller:1M
//   "exact phrase"   -negated   a OR b
#pragma once
#include <string>
#include <vector>
#include "backend/Model.h"

namespace om {

struct SearchTerm {
    std::string field;       // "" = free text
    std::string value;       // lower-case
    bool negate = false;
};

struct SearchQuery {
    std::vector<std::vector<SearchTerm>> anyOf;   // OR of AND-groups
    bool empty() const { return anyOf.empty(); }
    bool mentionsFolder() const;                  // has an in: term (then trash/spam are searchable)
    bool mentionsField(const std::string& f) const;
};

SearchQuery parseSearch(const std::string& text);
bool matchesSearch(const Thread& t, const SearchQuery& q, time::Epoch now, const std::string& myEmail);

// Operator helpers for the filter chips: toggles "has:attachment" etc. in the query text.
bool        queryHasToken(const std::string& text, const std::string& token);
std::string queryToggleToken(const std::string& text, const std::string& token);

} // namespace om
