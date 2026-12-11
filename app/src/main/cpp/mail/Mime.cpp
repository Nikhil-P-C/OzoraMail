#include <cctype>
#include "mail/Mime.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>

namespace om::mime {

static const char* B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string b64decode(const std::string& s) {
    std::string out; int val = 0, bits = -8;
    for (unsigned char c : s) {
        const char* p = c ? std::strchr(B64, c) : nullptr;
        if (!p) { if (c == '=') break; continue; }
        val = (val << 6) + (int)(p - B64); bits += 6;
        if (bits >= 0) { out += (char)((val >> bits) & 0xFF); bits -= 8; }
    }
    return out;
}
std::string b64encode(const std::string& s, bool wrap) {
    std::string out; size_t i = 0, col = 0;
    auto put = [&](char c) { if (wrap && col == 76) { out += "\r\n"; col = 0; } out += c; ++col; };
    for (; i + 2 < s.size(); i += 3) {
        const unsigned v = ((unsigned char)s[i] << 16) | ((unsigned char)s[i + 1] << 8) | (unsigned char)s[i + 2];
        put(B64[v >> 18]); put(B64[(v >> 12) & 63]); put(B64[(v >> 6) & 63]); put(B64[v & 63]);
    }
    if (i + 1 == s.size()) { const unsigned v = (unsigned char)s[i] << 16; put(B64[v >> 18]); put(B64[(v >> 12) & 63]); put('='); put('='); }
    else if (i + 2 == s.size()) { const unsigned v = ((unsigned char)s[i] << 16) | ((unsigned char)s[i + 1] << 8); put(B64[v >> 18]); put(B64[(v >> 12) & 63]); put(B64[(v >> 6) & 63]); put('='); }
    return out;
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
std::string qpdecode(const std::string& s, bool header) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '=' && i + 1 < s.size() && (s[i + 1] == '\r' || s[i + 1] == '\n')) { i += (s[i + 1] == '\r' && i + 2 < s.size() && s[i + 2] == '\n') ? 2 : 1; continue; }   // soft break
        if (c == '=' && i + 2 < s.size() && hexv(s[i + 1]) >= 0 && hexv(s[i + 2]) >= 0) { out += (char)(hexv(s[i + 1]) * 16 + hexv(s[i + 2])); i += 2; }
        else if (header && c == '_') out += ' ';
        else out += c;
    }
    return out;
}

std::string toUtf8(const std::string& d, const std::string& charsetIn) {
    const std::string cs = lower(charsetIn);
    if (cs.empty() || cs == "utf-8" || cs == "utf8" || cs == "us-ascii" || cs == "ascii") return d;
    if (cs == "iso-8859-1" || cs == "latin1" || cs == "windows-1252" || cs == "cp1252" || cs == "iso-8859-15") {
        static const uint16_t w1252[32] = {0x20AC, 0x81, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x8D, 0x017D, 0x8F,
                                           0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D, 0x017E, 0x0178};
        std::string out;
        for (unsigned char c : d) out += utf8Encode(c >= 0x80 && c < 0xA0 && cs != "iso-8859-1" ? w1252[c - 0x80] : c);
        return out;
    }
    return d;                                   // unknown charset: show as is rather than fail
}

std::string decodeWords(const std::string& h) {
    std::string out; size_t i = 0; bool lastWord = false;
    while (i < h.size()) {
        if (h.compare(i, 2, "=?") == 0) {
            const size_t q1 = h.find('?', i + 2), q2 = q1 == std::string::npos ? q1 : h.find('?', q1 + 1);
            const size_t end = q2 == std::string::npos ? q2 : h.find("?=", q2 + 1);
            if (end != std::string::npos) {
                std::string cs = h.substr(i + 2, q1 - i - 2); const size_t star = cs.find('*'); if (star != std::string::npos) cs = cs.substr(0, star);
                const char enc = (char)std::tolower((unsigned char)h[q1 + 1]);
                const std::string data = h.substr(q2 + 1, end - q2 - 1);
                out += toUtf8(enc == 'b' ? b64decode(data) : qpdecode(data, true), cs);
                i = end + 2; lastWord = true; continue;
            }
        }
        if (lastWord && (h[i] == ' ' || h[i] == '\t')) {                  // whitespace between two encoded words is dropped
            size_t j = i; while (j < h.size() && (h[j] == ' ' || h[j] == '\t')) ++j;
            if (h.compare(j, 2, "=?") == 0) { i = j; continue; }
        }
        lastWord = false; out += h[i++];
    }
    return out;
}

static bool ascii(const std::string& s) { for (unsigned char c : s) if (c >= 0x80 || c < 0x20) return false; return true; }
std::string encodeWord(const std::string& s) {
    if (ascii(s)) return s;
    std::string out, chunk;                                                // each encoded word <= 75 chars: split on character borders
    size_t i = 0;
    while (i < s.size()) {
        chunk.clear();
        while (i < s.size() && chunk.size() < 36) { const size_t n = utf8Next(s, i); chunk += s.substr(i, n - i); i = n; }
        out += (out.empty() ? "" : "\r\n ") + std::string("=?UTF-8?B?") + b64encode(chunk) + "?=";
    }
    return out;
}

// ---- addresses / dates ------------------------------------------------------------------------------------------
std::vector<Person> parseAddresses(const std::string& hdr) {
    std::vector<Person> out; const std::string h = decodeWords(hdr);
    std::string cur; bool q = false; int angle = 0; std::vector<std::string> parts;
    for (char c : h) {
        if (c == '"') q = !q;
        if (!q && c == '<') ++angle;
        if (!q && c == '>') --angle;
        if (!q && angle <= 0 && (c == ',' || c == ';')) { parts.push_back(cur); cur.clear(); } else cur += c;
    }
    parts.push_back(cur);
    for (std::string p : parts) {
        p = trim(p); if (p.empty()) continue;
        Person a; const size_t lt = p.rfind('<'), gt = p.rfind('>');
        if (lt != std::string::npos && gt != std::string::npos && gt > lt) { a.email = trim(p.substr(lt + 1, gt - lt - 1)); a.name = trim(p.substr(0, lt)); }
        else a.email = p;
        if (a.name.size() >= 2 && a.name.front() == '"' && a.name.back() == '"') a.name = a.name.substr(1, a.name.size() - 2);
        std::string clean; for (size_t i = 0; i < a.name.size(); ++i) { if (a.name[i] == '\\' && i + 1 < a.name.size()) ++i; clean += a.name[i]; }
        a.name = clean;
        if (a.email.find('@') != std::string::npos) out.push_back(a);
    }
    return out;
}

static int64_t daysFromCivil(int y, int m, int d) {
    y -= m <= 2; const int64_t era = (y >= 0 ? y : y - 399) / 400; const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}
static int monthIdx(const std::string& s) {
    static const char* M[] = {"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
    const std::string l = lower(s.substr(0, 3)); for (int i = 0; i < 12; ++i) if (l == M[i]) return i + 1; return 0;
}
static time::Epoch zoneShift(const std::string& z) {
    if (z.size() >= 5 && (z[0] == '+' || z[0] == '-')) { const int hh = std::atoi(z.substr(1, 2).c_str()), mm = std::atoi(z.substr(3, 2).c_str()); return (z[0] == '-' ? -1 : 1) * (hh * 3600 + mm * 60); }
    return 0;
}
time::Epoch parseDate(const std::string& s0, time::Epoch fb) {
    std::string s = s0; const size_t comma = s.find(','); if (comma != std::string::npos) s = s.substr(comma + 1);
    const size_t par = s.find('('); if (par != std::string::npos) s = s.substr(0, par);
    char mon[16] = {0}, zone[16] = {0}; int d = 0, y = 0, hh = 0, mm = 0, ss = 0;
    int n = std::sscanf(s.c_str(), " %d %15s %d %d:%d:%d %15s", &d, mon, &y, &hh, &mm, &ss, zone);
    if (n < 5) return fb;
    if (n == 5) { ss = 0; std::sscanf(s.c_str(), " %*d %*15s %*d %*d:%*d %15s", zone); }
    if (y < 100) y += y < 70 ? 2000 : 1900;
    const int m = monthIdx(mon); if (!m) return fb;
    return daysFromCivil(y, m, d) * 86400 + hh * 3600 + mm * 60 + ss - zoneShift(zone);
}
time::Epoch parseInternalDate(const std::string& s) {
    char mon[16] = {0}, zone[16] = {0}; int d = 0, y = 0, hh = 0, mm = 0, ss = 0;
    std::string t = s; for (char& c : t) if (c == '-') c = ' ';
    if (std::sscanf(t.c_str(), " %d %15s %d %d:%d:%d %15s", &d, mon, &y, &hh, &mm, &ss, zone) < 6) return 0;
    const int m = monthIdx(mon); if (!m) return 0;
    return daysFromCivil(y, m, d) * 86400 + hh * 3600 + mm * 60 + ss - zoneShift(zone);
}

// ---- headers / bodies ---------------------------------------------------------------------------------------------
Headers parseHeaders(const std::string& block) {
    Headers h; std::string line, name, val;
    auto flush = [&] { if (!name.empty()) h.v.push_back({name, trim(val)}); name.clear(); val.clear(); };
    for (const std::string& raw : split(block, '\n')) {
        line = raw; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;
        if ((line[0] == ' ' || line[0] == '\t') && !name.empty()) { val += " " + trim(line); continue; }
        flush();
        const size_t c = line.find(':'); if (c == std::string::npos) continue;
        name = lower(line.substr(0, c)); val = trim(line.substr(c + 1));
    }
    flush();
    return h;
}
std::string Headers::get(const std::string& n) const { for (auto& p : v) if (p.first == n) return p.second; return ""; }

static std::string param(const std::string& value, const std::string& key) {          // Content-Type: text/plain; charset="utf-8"
    const std::string l = lower(value); size_t p = 0;
    while ((p = l.find(key, p)) != std::string::npos) {
        const bool boundary = p == 0 || l[p - 1] == ';' || l[p - 1] == ' ' || l[p - 1] == '\t';
        size_t e = p + key.size(); while (e < l.size() && l[e] == ' ') ++e;
        if (boundary && e < l.size() && (l[e] == '=' || l[e] == '*')) {
            if (l[e] == '*') { while (e < l.size() && l[e] != '=') ++e; }
            ++e; while (e < value.size() && value[e] == ' ') ++e;
            std::string out;
            if (e < value.size() && value[e] == '"') { ++e; while (e < value.size() && value[e] != '"') out += value[e++]; }
            else while (e < value.size() && value[e] != ';' && value[e] != ' ') out += value[e++];
            return out;
        }
        p += key.size();
    }
    return "";
}

static size_t ciFind(const std::string& h, const char* needle, size_t from) {
    const size_t n = std::strlen(needle);
    for (size_t i = from; i + n <= h.size(); ++i) {
        size_t k = 0; while (k < n && (h[i + k] | 0x20) == needle[k]) ++k;
        if (k == n) return i;
    }
    return std::string::npos;
}
static void putUtf8(std::string& o, unsigned cp) {
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | cp >> 6); o += (char)(0x80 | (cp & 63)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | cp >> 12); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    else { o += (char)(0xF0 | cp >> 18); o += (char)(0x80 | ((cp >> 12) & 63)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
}
// One linear pass, no copies of the input: style / script / head / comments are skipped, whitespace collapses like a browser.
std::string htmlToText(const std::string& html) {
    static const char* ENT[][2] = {{"nbsp", " "}, {"amp", "&"}, {"lt", "<"}, {"gt", ">"}, {"quot", "\""}, {"apos", "'"}, {"rsquo", "'"}, {"lsquo", "'"}, {"ldquo", "\""}, {"rdquo", "\""},
                                   {"ndash", "-"}, {"mdash", "-"}, {"hellip", "..."}, {"copy", "(c)"}, {"bull", "*"}, {"middot", "*"}, {"zwnj", ""}, {"zwj", ""}};
    std::string out; out.reserve(std::min<size_t>(html.size(), 200000));
    const size_t n = html.size(); bool space = false;
    auto flushNl = [&] { while (!out.empty() && out.back() == ' ') out.pop_back(); if (!out.empty() && out.back() != '\n') out += '\n'; space = false; };
    auto blank = [&] { flushNl(); if (out.size() < 2 || out[out.size() - 2] != '\n') out += '\n'; };
    for (size_t i = 0; i < n && out.size() < 300000; ++i) {
        const char c = html[i];
        if (c == '<') {
            if (html.compare(i, 4, "<!--") == 0) { const size_t e = html.find("-->", i + 4); if (e == std::string::npos) break; i = e + 2; continue; }
            size_t j = i + 1; const bool closing = j < n && html[j] == '/'; if (closing) ++j;
            if (j >= n || !std::isalpha((unsigned char)html[j])) { if (j < n && (html[j] == '!' || html[j] == '?')) { const size_t e = html.find('>', j); if (e == std::string::npos) break; i = e; continue; } out += '<'; continue; }
            size_t k = j; while (k < n && (std::isalnum((unsigned char)html[k]))) ++k;
            std::string t = html.substr(j, k - j); for (char& ch : t) ch = (char)std::tolower((unsigned char)ch);
            size_t e = k; char q = 0; while (e < n && (q || html[e] != '>')) { if (q) { if (html[e] == q) q = 0; } else if (html[e] == '"' || html[e] == '\'') q = html[e]; ++e; }
            i = e;                                                                               // now on '>'
            if (!closing && (t == "style" || t == "script" || t == "head" || t == "title")) {
                const std::string endTag = "</" + t; const size_t x = ciFind(html, endTag.c_str(), i); if (x == std::string::npos) break;
                const size_t y = html.find('>', x); if (y == std::string::npos) break; i = y; continue;
            }
            if (t == "br" || t == "hr") flushNl();
            else if (t == "p" || t == "div" || t == "table" || t == "ul" || t == "ol" || t == "h1" || t == "h2" || t == "h3" || t == "h4" || t == "blockquote") { if (closing) blank(); else flushNl(); }
            else if (t == "tr" ) { if (closing) flushNl(); }
            else if (t == "li") { if (!closing) { flushNl(); out += "- "; } }
            else if ((t == "td" || t == "th") && closing) { if (!out.empty() && out.back() != '\n') space = true; }
            continue;
        }
        if (c == '&') {
            const size_t e = html.find(';', i); const size_t len = e == std::string::npos ? 0 : e - i;
            if (len > 1 && len < 10) {
                if (html[i + 1] == '#') {
                    const bool hex = html[i + 2] == 'x' || html[i + 2] == 'X';
                    const unsigned cp = (unsigned)std::strtoul(html.c_str() + i + (hex ? 3 : 2), nullptr, hex ? 16 : 10);
                    if (cp) { if (space && !out.empty() && out.back() != '\n') out += ' '; space = false; if (cp == 160) out += ' '; else putUtf8(out, cp); i = e; continue; }
                } else {
                    const std::string name = html.substr(i + 1, len - 1); bool done = false;
                    for (auto& en : ENT) if (name == en[0]) { if (space && !out.empty() && out.back() != '\n') out += ' '; space = false; out += en[1]; done = true; break; }
                    if (done) { i = e; continue; }
                }
            }
        }
        if (c == ' ' || c == '\n' || c == '\t' || c == '\r') { space = true; continue; }
        if (space && !out.empty() && out.back() != '\n') out += ' ';
        space = false; out += c;
    }
    std::string res; res.reserve(out.size()); int nl = 0;
    for (char ch : out) { if (ch == '\n') { if (++nl <= 2) res += ch; } else { nl = 0; res += ch; } }
    return trim(res);
}

static void walk(const std::string& raw, Body& body, std::string& plain, std::string& html, int depth) {
    if (depth > 8) return;
    size_t split = raw.find("\r\n\r\n"), skipLen = 4; const size_t lf = raw.find("\n\n");
    if (split == std::string::npos || (lf != std::string::npos && lf < split)) { split = lf; skipLen = 2; }
    const std::string hdrBlock = split == std::string::npos ? raw : raw.substr(0, split);
    const std::string content = split == std::string::npos ? "" : raw.substr(split + skipLen);
    const Headers h = parseHeaders(hdrBlock);
    std::string ct = h.get("content-type"); if (ct.empty()) ct = "text/plain";
    const std::string type = lower(trim(ct.substr(0, ct.find(';'))));
    const std::string cte = lower(h.get("content-transfer-encoding")), disp = lower(h.get("content-disposition"));

    if (startsWith(type, "multipart/")) {
        const std::string b = param(ct, "boundary"); if (b.empty()) return;
        const std::string delim = "--" + b; size_t pos = content.find(delim);
        while (pos != std::string::npos) {
            size_t start = content.find('\n', pos); if (start == std::string::npos) break; ++start;
            if (content.compare(pos, delim.size() + 2, delim + "--") == 0) break;
            size_t next = content.find("\n" + delim, start - 1);
            std::string part = content.substr(start, next == std::string::npos ? std::string::npos : next - start + 1);
            walk(part, body, plain, html, depth + 1);
            if (next == std::string::npos) break;
            pos = next + 1;
        }
        return;
    }
    std::string name = param(h.get("content-disposition"), "filename"); if (name.empty()) name = param(ct, "name");
    const bool isAttachment = startsWith(disp, "attachment") || (!name.empty() && !startsWith(type, "text/")) || (!name.empty() && startsWith(disp, "attachment"));
    std::string data = content;
    if (cte == "base64") data = b64decode(content); else if (cte == "quoted-printable") data = qpdecode(content);
    if (isAttachment) { body.attachments.push_back({decodeWords(name.empty() ? "attachment" : name), (int64_t)data.size()}); body.blobs.push_back(std::move(data)); return; }
    if (type == "text/plain") { if (plain.empty()) plain = toUtf8(data, param(ct, "charset")); }
    else if (type == "text/html") { if (html.empty()) html = toUtf8(data, param(ct, "charset")); }
}

Body parseMessage(const std::string& raw) {
    Body b; std::string plain, html;
    walk(raw, b, plain, html, 0);
    b.text = !trim(plain).empty() ? plain : htmlToText(html);
    std::string t; for (char c : b.text) if (c != '\r') t += c;           // display text uses plain \n
    while (!t.empty() && (t.back() == '\n' || t.back() == ' ')) t.pop_back();
    if (t.size() > 60000) {                                                // keep huge mails light: show the first part only
        size_t cut = 60000; while (cut > 0 && ((unsigned char)t[cut] & 0xC0) == 0x80) --cut;
        t = t.substr(0, cut) + "\n\n[ ... MESSAGE TRUNCATED - IT IS TOO LONG TO SHOW HERE ... ]";
    }
    b.text = t;
    return b;
}

// ---- building ---------------------------------------------------------------------------------------------------
std::string newMessageId(const std::string& domain) {
    static std::mt19937_64 rng{std::random_device{}()};
    char buf[64]; std::snprintf(buf, sizeof buf, "%llx.%llx", (unsigned long long)time::now(), (unsigned long long)rng());
    return std::string("<") + buf + "@" + domain + ">";
}
static std::string addrLine(const std::vector<Person>& v) {
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ",\r\n ";
        if (v[i].name.empty()) s += v[i].email;
        else s += (ascii(v[i].name) ? "\"" + v[i].name + "\"" : encodeWord(v[i].name)) + " <" + v[i].email + ">";
    }
    return s;
}
std::string buildMessage(const Outgoing& o) {
    const time::Epoch t = o.date ? o.date : time::now();
    const int64_t days = t / 86400; const int64_t secs = t % 86400;
    // civil from days
    int64_t z = days + 719468; const int64_t era = (z >= 0 ? z : z - 146096) / 146097; const unsigned doe = (unsigned)(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; const int64_t y = (int64_t)yoe + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    static const char* WD[] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"}; static const char* MN[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char date[64]; std::snprintf(date, sizeof date, "%s, %u %s %lld %02d:%02d:%02d +0000", WD[((days % 7) + 7) % 7], d, MN[m - 1], (long long)(y + (m <= 2)), (int)(secs / 3600), (int)(secs / 60 % 60), (int)(secs % 60));
    std::string body; for (size_t i = 0; i < o.body.size(); ++i) { if (o.body[i] == '\r') continue; if (o.body[i] == '\n') body += "\r\n"; else body += o.body[i]; }
    std::string m2;
    m2 += "From: " + addrLine({o.from}) + "\r\n";
    m2 += "To: " + addrLine(o.to) + "\r\n";
    if (!o.cc.empty()) m2 += "Cc: " + addrLine(o.cc) + "\r\n";
    m2 += "Subject: " + encodeWord(o.subject) + "\r\n";
    m2 += std::string("Date: ") + date + "\r\n";
    m2 += "Message-ID: " + o.messageId + "\r\n";
    if (!o.inReplyTo.empty()) m2 += "In-Reply-To: " + o.inReplyTo + "\r\nReferences: " + o.inReplyTo + "\r\n";
    m2 += "MIME-Version: 1.0\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\nX-Mailer: Ozora Mail\r\n\r\n";
    m2 += b64encode(body, true) + "\r\n";
    return m2;
}

} // namespace om::mime
