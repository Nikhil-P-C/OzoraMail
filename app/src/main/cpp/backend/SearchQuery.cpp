#include "backend/SearchQuery.h"
#include <cstdlib>

namespace om {

static std::vector<std::string> tokenize(const std::string& s) {
    std::vector<std::string> out; std::string cur; bool q = false;
    for (char c : s) {
        if (c == '"') { q = !q; cur += c; continue; }
        if ((c == ' ' || c == '\t') && !q) { if (!cur.empty()) out.push_back(cur); cur.clear(); continue; }
        if ((c == '(' || c == ')') && !q) continue;
        cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}
static std::string unquote(std::string v) { v.erase(std::remove(v.begin(), v.end(), '"'), v.end()); return v; }

SearchQuery parseSearch(const std::string& text) {
    SearchQuery q; std::vector<SearchTerm> group;
    for (const std::string& tok : tokenize(text)) {
        if (tok == "OR" || tok == "or") { if (!group.empty()) { q.anyOf.push_back(group); group.clear(); } continue; }
        SearchTerm t; std::string s = tok;
        if (s.size() > 1 && s[0] == '-') { t.negate = true; s = s.substr(1); }
        size_t c = s.find(':');
        if (c != std::string::npos && c > 0 && c + 1 < s.size() && s.find('"') > c) { t.field = lower(s.substr(0, c)); t.value = lower(unquote(s.substr(c + 1))); }
        else if (c != std::string::npos && c > 0 && c + 1 < s.size() && s[c + 1] == '"') { t.field = lower(s.substr(0, c)); t.value = lower(unquote(s.substr(c + 1))); }
        else t.value = lower(unquote(s));
        if (t.value.empty()) continue;
        group.push_back(t);
    }
    if (!group.empty()) q.anyOf.push_back(group);
    return q;
}
bool SearchQuery::mentionsField(const std::string& f) const { for (auto& g : anyOf) for (auto& t : g) if (t.field == f) return true; return false; }
bool SearchQuery::mentionsFolder() const { return mentionsField("in"); }

static bool personHas(const Person& p, const std::string& v) { return has(lower(p.name), v) || has(lower(p.email), v); }
static bool anyPerson(const std::vector<Person>& ps, const std::string& v) { for (auto& p : ps) if (personHas(p, v)) return true; return false; }

static time::Epoch parseDate(const std::string& v) {
    int y = 0, m = 0, d = 0;
    if (std::sscanf(v.c_str(), "%d/%d/%d", &y, &m, &d) == 3 || std::sscanf(v.c_str(), "%d-%d-%d", &y, &m, &d) == 3) return time::fromLocal(y, m, d);
    return 0;
}
static int64_t parseSpan(const std::string& v) {    // 7d 2w 3m 1y -> seconds
    if (v.empty()) return 0;
    int64_t n = std::atoll(v.c_str()); char u = v.back();
    switch (u) { case 'd': return n * 86400; case 'w': return n * 7 * 86400; case 'm': return n * 30 * 86400; case 'y': return n * 365 * 86400; default: return n * 86400; }
}
static int64_t parseBytes(const std::string& v) {
    if (v.empty()) return 0;
    int64_t n = std::atoll(v.c_str()); char u = v.back();
    if (u == 'k') return n * 1024; if (u == 'm') return n * 1024 * 1024; if (u == 'g') return n * 1024 * 1024 * 1024; return n;
}

static bool matchTerm(const Thread& t, const SearchTerm& term, time::Epoch now, const std::string& me) {
    const std::string& v = term.value; const std::string& f = term.field;
    auto anyMsg = [&](auto pred) { for (const Message& m : t.messages) if (pred(m)) return true; return false; };
    if (f.empty()) {
        if (has(lower(t.s.subject), v)) return true;
        return anyMsg([&](const Message& m) { return has(lower(m.body), v) || personHas(m.from, v) || anyPerson(m.to, v) || anyPerson(m.cc, v); });
    }
    if (f == "from") return anyMsg([&](const Message& m) { return personHas(m.from, v == "me" ? me : v); });
    if (f == "to") return anyMsg([&](const Message& m) { return anyPerson(m.to, v == "me" ? me : v); });
    if (f == "cc") return anyMsg([&](const Message& m) { return anyPerson(m.cc, v); });
    if (f == "bcc") return anyMsg([&](const Message& m) { return anyPerson(m.bcc, v); });
    if (f == "subject") return has(lower(t.s.subject), v);
    if (f == "label") { for (auto& l : t.s.labels) if (lower(l) == v || lower(l) == "l_" + v) return true; return false; }
    if (f == "category") { std::string c = lower(categoryName(t.s.category)); return c == v; }
    if (f == "in") {
        if (v == "anywhere") return true;
        if (v == "inbox") return t.s.labels.count(sys::INBOX) > 0;
        if (v == "sent") return t.s.labels.count(sys::SENT) > 0;
        if (v == "drafts" || v == "draft") return t.s.hasDraft;
        if (v == "trash") return t.s.labels.count(sys::TRASH) > 0;
        if (v == "spam") return t.s.labels.count(sys::SPAM) > 0;
        if (v == "starred") return t.s.starred;
        if (v == "snoozed") return t.s.snoozedUntil > 0;
        return false;
    }
    if (f == "is") {
        if (v == "unread") return t.s.unread;
        if (v == "read") return !t.s.unread;
        if (v == "starred") return t.s.starred;
        if (v == "important") return t.s.important;
        if (v == "snoozed") return t.s.snoozedUntil > 0;
        if (v == "muted") return t.s.muted;
        return false;
    }
    if (f == "has") { if (v == "attachment" || v == "attachments") return t.s.hasAttachment; return false; }
    if (f == "filename") return anyMsg([&](const Message& m) { for (auto& a : m.attachments) if (has(lower(a.name), v)) return true; return false; });
    if (f == "before") { time::Epoch e = parseDate(v); return e && t.s.date < e; }
    if (f == "after") { time::Epoch e = parseDate(v); return e && t.s.date >= e; }
    if (f == "older_than") return t.s.date < now - parseSpan(v);
    if (f == "newer_than") return t.s.date >= now - parseSpan(v);
    if (f == "larger") { int64_t b = parseBytes(v); return anyMsg([&](const Message& m) { int64_t s = (int64_t)m.body.size(); for (auto& a : m.attachments) s += a.size; return s > b; }); }
    if (f == "smaller") { int64_t b = parseBytes(v); return anyMsg([&](const Message& m) { int64_t s = (int64_t)m.body.size(); for (auto& a : m.attachments) s += a.size; return s < b; }); }
    return has(lower(t.s.subject), f + ":" + v);   // unknown operator: treat as text
}

bool matchesSearch(const Thread& t, const SearchQuery& q, time::Epoch now, const std::string& me) {
    if (q.anyOf.empty()) return true;
    for (auto& group : q.anyOf) {
        bool all = true;
        for (auto& term : group) { bool m = matchTerm(t, term, now, me); if (term.negate) m = !m; if (!m) { all = false; break; } }
        if (all) return true;
    }
    return false;
}

bool queryHasToken(const std::string& text, const std::string& token) { for (auto& t : tokenize(text)) if (lower(t) == lower(token)) return true; return false; }
std::string queryToggleToken(const std::string& text, const std::string& token) {
    std::string out; bool found = false;
    for (auto& t : tokenize(text)) { if (lower(t) == lower(token)) { found = true; continue; } if (!out.empty()) out += ' '; out += t; }
    if (!found) { if (!out.empty()) out += ' '; out += token; }
    return out;
}

} // namespace om
