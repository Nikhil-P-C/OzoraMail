#include "mail/Imap.h"
#include <algorithm>
#include <cstdlib>
#include "core/Util.h"
#include "mail/Mime.h"

namespace om::imap {

// ---- tokenizer for server responses ------------------------------------------------------------------------------
// Literals ("{n}\r\n<bytes>") were replaced by \x01<index>\x02 while reading, so a response is one logical line.
struct Tok { enum K { Atom, Str, List } k = Atom; std::string s; std::vector<Tok> l; };
struct Cur { const std::string& s; size_t i; const std::vector<std::string>& lits; };

static void ws(Cur& c) { while (c.i < c.s.size() && c.s[c.i] == ' ') ++c.i; }
static Tok parseTok(Cur& c) {
    Tok t; ws(c);
    if (c.i >= c.s.size()) return t;
    const char ch = c.s[c.i];
    if (ch == '(') {
        t.k = Tok::List; ++c.i;
        for (;;) { ws(c); if (c.i >= c.s.size()) break; if (c.s[c.i] == ')') { ++c.i; break; } t.l.push_back(parseTok(c)); }
    } else if (ch == '"') {
        t.k = Tok::Str; ++c.i;
        while (c.i < c.s.size() && c.s[c.i] != '"') { if (c.s[c.i] == '\\' && c.i + 1 < c.s.size()) ++c.i; t.s += c.s[c.i++]; }
        ++c.i;
    } else if (ch == '\x01') {
        t.k = Tok::Str; ++c.i; const size_t idx = (size_t)std::atoi(c.s.c_str() + c.i);
        while (c.i < c.s.size() && c.s[c.i] != '\x02') ++c.i;
        ++c.i; if (idx < c.lits.size()) t.s = c.lits[idx];
    } else {
        while (c.i < c.s.size() && c.s[c.i] != ' ' && c.s[c.i] != ')' && c.s[c.i] != '(') {
            if (c.s[c.i] == '[') { int d = 0; while (c.i < c.s.size()) { if (c.s[c.i] == '[') ++d; if (c.s[c.i] == ']' && --d == 0) { t.s += c.s[c.i++]; break; } t.s += c.s[c.i++]; } }
            else if (c.s[c.i] == '<') { while (c.i < c.s.size() && c.s[c.i] != '>') t.s += c.s[c.i++]; if (c.i < c.s.size()) t.s += c.s[c.i++]; }
            else t.s += c.s[c.i++];
        }
    }
    return t;
}

std::string Client::quote(const std::string& s) {
    std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o + "\"";
}

bool Client::hasCap(const std::string& c) const { return (" " + m_caps + " ").find(" " + c + " ") != std::string::npos; }

// ---- transport ------------------------------------------------------------------------------------------------------
bool Client::readResponse(const std::string& tag, Resp& r) {
    std::string line;
    for (;;) {
        if (!m_c.readLine(line)) return fail("connection lost: " + m_c.lastError());
        if (startsWith(line, tag + " ")) {
            r.status = line.substr(tag.size() + 1); r.ok = startsWith(r.status, "OK");
            return true;
        }
        std::string logical = line;                                  // untagged: absorb literals into the line
        for (;;) {
            const size_t ob = logical.rfind('{');
            if (ob == std::string::npos || logical.back() != '}' ) break;
            const size_t n = (size_t)std::strtoull(logical.c_str() + ob + 1, nullptr, 10);
            std::string lit; if (!m_c.readBytes(n, lit)) return fail("connection lost in literal");
            r.lits.push_back(lit);
            logical = logical.substr(0, ob) + "\x01" + std::to_string(r.lits.size() - 1) + "\x02";
            std::string more; if (!m_c.readLine(more)) return fail("connection lost: " + m_c.lastError());
            logical += more;
        }
        r.lines.push_back(logical);
    }
}

bool Client::exec(const std::string& cmd, Resp& r) {
    r = Resp{};
    const std::string tag = "A" + std::to_string(++m_tag);
    if (!m_c.write(tag + " " + cmd + "\r\n")) return fail("write failed: " + m_c.lastError());
    if (!readResponse(tag, r)) return false;
    if (!r.ok) return fail(cmd.substr(0, cmd.find(' ')) + " failed: " + r.status);
    return true;
}

// ---- session ----------------------------------------------------------------------------------------------------------
bool Client::connect(const std::string& host, int port, const net::Opts& o) {
    std::string err;
    if (!m_c.open(host, port, true, o, err)) return fail(err);
    std::string greet; if (!m_c.readLine(greet)) return fail("no greeting from server");
    if (!startsWith(greet, "* OK") && !startsWith(greet, "* PREAUTH")) return fail("unexpected greeting: " + greet);
    Resp r; if (!exec("CAPABILITY", r)) return false;
    for (const std::string& l : r.lines) if (startsWith(l, "* CAPABILITY")) m_caps = l.substr(12);
    return true;
}

bool Client::login(const std::string& user, const std::string& pass) {
    Resp r;
    if (!exec("LOGIN " + quote(user) + " " + quote(pass), r)) return fail("login rejected - check the address and password");
    m_caps.clear();
    if (!exec("CAPABILITY", r)) return false;
    for (const std::string& l : r.lines) if (startsWith(l, "* CAPABILITY")) m_caps = l.substr(12);
    return true;
}

bool Client::list(std::vector<Folder>& out) {
    Resp r; if (!exec("LIST \"\" \"*\"", r)) return false;
    out.clear();
    for (const std::string& l : r.lines) {
        if (!startsWith(l, "* LIST")) continue;
        Cur c{l, 6, r.lits}; Tok attrs = parseTok(c); parseTok(c); Tok name = parseTok(c);
        Folder f; f.name = name.s; for (const Tok& a : attrs.l) f.attrs += lower(a.s) + " ";
        out.push_back(f);
    }
    return true;
}

bool Client::select(const std::string& folder, SelectInfo& info) {
    Resp r; if (!exec("SELECT " + quote(folder), r)) return false;
    info = SelectInfo{};
    for (const std::string& l : r.lines) {
        const size_t uv = l.find("[UIDVALIDITY "), un = l.find("[UIDNEXT "), ex = l.find(" EXISTS");
        if (uv != std::string::npos) info.uidValidity = (uint32_t)std::strtoul(l.c_str() + uv + 13, nullptr, 10);
        if (un != std::string::npos) info.uidNext = (uint32_t)std::strtoul(l.c_str() + un + 9, nullptr, 10);
        if (ex != std::string::npos && startsWith(l, "* ")) info.exists = (uint32_t)std::strtoul(l.c_str() + 2, nullptr, 10);
    }
    return true;
}

bool Client::searchAll(std::vector<uint32_t>& uids) {
    Resp r; if (!exec("UID SEARCH ALL", r)) return false;
    uids.clear();
    for (const std::string& l : r.lines) if (startsWith(l, "* SEARCH")) for (const std::string& n : split(l.substr(8), ' ')) if (!trim(n).empty()) uids.push_back((uint32_t)std::strtoul(n.c_str(), nullptr, 10));
    return true;
}

static void parseFetchLine(const std::string& line, const std::vector<std::string>& lits, std::vector<Msg>& out) {
    const size_t fp = line.find(" FETCH ("); if (fp == std::string::npos) return;
    Cur c{line, fp + 7, lits}; const Tok list = parseTok(c);
    Msg m;
    for (size_t i = 0; i + 1 < list.l.size(); i += 2) {
        const std::string k = list.l[i].s, K = [&] { std::string u = k; for (char& ch : u) ch = (char)std::toupper((unsigned char)ch); return u; }();
        const Tok& v = list.l[i + 1];
        if (K == "UID") m.uid = (uint32_t)std::strtoul(v.s.c_str(), nullptr, 10);
        else if (K == "FLAGS") for (const Tok& f : v.l) { const std::string fl = lower(f.s); if (fl == "\\seen") m.seen = true; else if (fl == "\\flagged") m.flagged = true; else if (fl == "\\answered") m.answered = true; }
        else if (K == "INTERNALDATE") m.internalDate = v.s;
        else if (K == "RFC822.SIZE") m.size = std::strtoll(v.s.c_str(), nullptr, 10);
        else if (startsWith(K, "BODY[HEADER")) m.header = v.s;
        else if (startsWith(K, "BODY[TEXT]")) m.text = v.s;
        else if (startsWith(K, "BODY[]")) m.full = v.s;
    }
    if (m.uid) out.push_back(m);
}

static std::string uidSet(const std::vector<uint32_t>& u, size_t a, size_t b) { std::string s; for (size_t i = a; i < b; ++i) s += (s.empty() ? "" : ",") + std::to_string(u[i]); return s; }

bool Client::fetchHeaders(const std::vector<uint32_t>& uids, std::vector<Msg>& out, int snippet) {
    for (size_t i = 0; i < uids.size(); i += 25) {
        Resp r;
        const std::string cmd = "UID FETCH " + uidSet(uids, i, std::min(uids.size(), i + 25)) +
            " (UID FLAGS INTERNALDATE RFC822.SIZE BODY.PEEK[HEADER.FIELDS (FROM TO CC SUBJECT DATE MESSAGE-ID IN-REPLY-TO CONTENT-TYPE CONTENT-TRANSFER-ENCODING)] BODY.PEEK[TEXT]<0." + std::to_string(snippet) + ">)";
        if (!exec(cmd, r)) return false;
        for (const std::string& l : r.lines) parseFetchLine(l, r.lits, out);
    }
    return true;
}

bool Client::fetchFlags(std::vector<Msg>& out) {
    Resp r; if (!exec("UID FETCH 1:* (UID FLAGS)", r)) return false;
    for (const std::string& l : r.lines) parseFetchLine(l, r.lits, out);
    return true;
}

bool Client::fetchFull(uint32_t uid, std::string& raw) {
    Resp r; if (!exec("UID FETCH " + std::to_string(uid) + " (UID BODY.PEEK[])", r)) return false;
    std::vector<Msg> v; for (const std::string& l : r.lines) parseFetchLine(l, r.lits, v);
    if (v.empty()) return fail("message not found on the server");
    raw = v[0].full; return true;
}

bool Client::setFlag(uint32_t uid, const std::string& flag, bool on) {
    Resp r; return exec("UID STORE " + std::to_string(uid) + (on ? " +FLAGS.SILENT (" : " -FLAGS.SILENT (") + flag + ")", r);
}

bool Client::remove(uint32_t uid) {
    if (!setFlag(uid, "\\Deleted", true)) return false;
    Resp r; return hasCap("UIDPLUS") ? exec("UID EXPUNGE " + std::to_string(uid), r) : exec("EXPUNGE", r);
}

bool Client::moveTo(uint32_t uid, const std::string& dest) {
    Resp r;
    if (hasCap("MOVE")) return exec("UID MOVE " + std::to_string(uid) + " " + quote(dest), r);
    if (!exec("UID COPY " + std::to_string(uid) + " " + quote(dest), r)) return false;
    return remove(uid);
}

bool Client::append(const std::string& folder, const std::string& flags, const std::string& data) {
    const std::string tag = "A" + std::to_string(++m_tag);
    if (!m_c.write(tag + " APPEND " + quote(folder) + (flags.empty() ? "" : " (" + flags + ")") + " {" + std::to_string(data.size()) + "}\r\n")) return fail("write failed");
    std::string line; if (!m_c.readLine(line)) return fail("connection lost: " + m_c.lastError());
    if (line.empty() || line[0] != '+') return fail("APPEND refused: " + line);
    if (!m_c.write(data + "\r\n")) return fail("write failed");
    Resp r; if (!readResponse(tag, r)) return false;
    return r.ok ? true : fail("APPEND failed: " + r.status);
}

bool Client::create(const std::string& folder) {
    Resp r; if (!exec("CREATE " + quote(folder), r)) return false;
    Resp s; exec("SUBSCRIBE " + quote(folder), s);
    return true;
}

bool Client::noop() { Resp r; return exec("NOOP", r); }

bool Client::idleBegin() {
    m_idleTag = "A" + std::to_string(++m_tag);
    m_c.setReadTimeout(15000);
    if (!m_c.write(m_idleTag + " IDLE\r\n")) return fail("write failed: " + m_c.lastError());
    std::string line;
    for (;;) {
        if (!m_c.readLine(line)) return fail("IDLE: no answer: " + m_c.lastError());
        if (!line.empty() && line[0] == '+') return true;                        // "+ idling": the server is now pushing
        if (startsWith(line, m_idleTag + " ")) return fail("IDLE refused: " + line.substr(m_idleTag.size() + 1));
    }                                                                            // other untagged lines before the "+" are ignored
}

int Client::idleWait(int sliceMs) {
    m_c.setReadTimeout(sliceMs);
    std::string line;
    if (!m_c.readLine(line)) { if (m_c.timedOut()) return 0; m_err = "connection lost: " + m_c.lastError(); return -1; }
    if (startsWith(line, "* ") && (has(line, " EXISTS") || has(line, " EXPUNGE") || has(line, " FETCH") || has(line, " RECENT"))) return 1;
    return 0;                                                                    // e.g. "* OK Still here" keep-alives
}

bool Client::idleEnd() {
    m_c.setReadTimeout(15000);
    if (!m_c.write("DONE\r\n")) return fail("write failed: " + m_c.lastError());
    std::string line;
    for (;;) {
        if (!m_c.readLine(line)) return fail("IDLE: no completion: " + m_c.lastError());
        if (startsWith(line, m_idleTag + " ")) { m_c.setReadTimeout(25000); return startsWith(line.substr(m_idleTag.size() + 1), "OK") || fail("IDLE ended badly: " + line); }
    }
}

} // namespace om::imap
