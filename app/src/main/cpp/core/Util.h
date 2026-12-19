// core/Util.h - small helpers shared by every layer of OzoraMail (strings, UTF-8, colours, easing, rectangles).
#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace om {

using Color = SDL_Color;
using Rect  = SDL_FRect;

constexpr Color rgb(int r, int g, int b, int a = 255) { return Color{(Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a}; }
constexpr Color hex(uint32_t v, int a = 255) { return rgb((v >> 16) & 255, (v >> 8) & 255, v & 255, a); }
inline Color withAlpha(Color c, float a) { c.a = (Uint8)std::clamp((int)std::lround(a * 255.0f), 0, 255); return c; }
inline Color scaleAlpha(Color c, float a) { c.a = (Uint8)std::clamp((int)std::lround(c.a * a), 0, 255); return c; }
inline Color mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto m = [&](int x, int y) { return (Uint8)std::lround(x + (y - x) * t); };
    return Color{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float easeOutCubic(float t) { t = clampf(t, 0, 1); float u = 1 - t; return 1 - u * u * u; }
inline float easeInOut(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
// frame-rate independent exponential approach: value moves toward target, k = how fast (per second)
inline float approach(float v, float target, float k, float dt) { return v + (target - v) * (1.0f - std::exp(-k * dt)); }

inline bool hit(const Rect& r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
inline Rect inset(const Rect& r, float l, float t, float rt, float b) { return Rect{r.x + l, r.y + t, std::max(0.0f, r.w - l - rt), std::max(0.0f, r.h - t - b)}; }
inline Rect inset(const Rect& r, float d) { return inset(r, d, d, d, d); }
inline Rect intersect(const Rect& a, const Rect& b) {
    float x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y), x1 = std::min(a.x + a.w, b.x + b.w), y1 = std::min(a.y + a.h, b.y + b.h);
    return Rect{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
}

// ---- strings -----------------------------------------------------------------------------------------------------
inline std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; }
inline std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ') ++a;
    while (b > a && (unsigned char)s[b - 1] <= ' ') --b;
    return s.substr(a, b - a);
}
inline bool startsWith(const std::string& s, const std::string& p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }
inline bool has(const std::string& s, const std::string& needle) { return s.find(needle) != std::string::npos; }
inline std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out; size_t a = 0;
    for (size_t i = 0; i <= s.size(); ++i) if (i == s.size() || s[i] == sep) { out.push_back(s.substr(a, i - a)); a = i + 1; }
    return out;
}
inline uint32_t fnv1a(const std::string& s, uint32_t h = 2166136261u) { for (unsigned char c : s) { h ^= c; h *= 16777619u; } return h; }
inline uint32_t hashCombine(uint32_t a, uint32_t b) { return (a ^ (b + 0x9e3779b9u + (a << 6) + (a >> 2))); }

// ---- UTF-8 -------------------------------------------------------------------------------------------------------
inline size_t utf8Next(const std::string& s, size_t i) { if (i >= s.size()) return s.size(); ++i; while (i < s.size() && ((unsigned char)s[i] & 0xC0) == 0x80) ++i; return i; }
inline size_t utf8Prev(const std::string& s, size_t i) { if (i == 0) return 0; --i; while (i > 0 && ((unsigned char)s[i] & 0xC0) == 0x80) --i; return i; }
inline std::string utf8Encode(uint32_t cp) {
    std::string o;
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 63)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 63)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    return o;
}
inline std::string firstGlyph(const std::string& s) { size_t i = 0; while (i < s.size() && !((unsigned char)s[i] > 32)) ++i; if (i >= s.size()) return "?"; return s.substr(i, utf8Next(s, i) - i); }
inline std::string upperGlyph(std::string g) { if (g.size() == 1 && g[0] >= 'a' && g[0] <= 'z') g[0] = (char)(g[0] - 32); return g; }

// ---- emoji -------------------------------------------------------------------------------------------------------
// The text stack draws emoji from a bundled colour font (Twemoji, COLR) and treats a whole emoji sequence (flag, family,
// skin tone, keycap, text-presentation + VS16) as one cluster for caret movement, backspace and letter-spacing.
inline uint32_t utf8Decode(const std::string& s, size_t i, size_t* len = nullptr) {
    const unsigned char c = (unsigned char)s[i]; uint32_t cp = c; size_t n = 1;
    if (c >= 0xF0 && i + 3 < s.size() + 0) { cp = c & 7; n = 4; }
    else if (c >= 0xE0) { cp = c & 15; n = 3; }
    else if (c >= 0xC0) { cp = c & 31; n = 2; }
    if (i + n > s.size()) { if (len) *len = 1; return c; }
    for (size_t k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 63);
    if (len) *len = n; return cp;
}
inline bool isEmojiModifier(uint32_t c) { return c >= 0x1F3FB && c <= 0x1F3FF; }
inline bool isRegionalIndicator(uint32_t c) { return c >= 0x1F1E6 && c <= 0x1F1FF; }
// code points that are emoji by default (Emoji_Presentation); others only count when followed by U+FE0F
inline bool isEmojiDefault(uint32_t c) {
    if (c >= 0x1F300 && c <= 0x1FAFF) return !(c >= 0x1F1E6 && c <= 0x1F1FF) && !isEmojiModifier(c) ? true : false;
    switch (c) {
        case 0x231A: case 0x231B: case 0x23F0: case 0x23F3: case 0x25FD: case 0x25FE: case 0x2614: case 0x2615: case 0x267F: case 0x2693:
        case 0x26A1: case 0x26AA: case 0x26AB: case 0x26BD: case 0x26BE: case 0x26C4: case 0x26C5: case 0x26CE: case 0x26D4: case 0x26EA:
        case 0x26F2: case 0x26F3: case 0x26F5: case 0x26FA: case 0x26FD: case 0x2705: case 0x270A: case 0x270B: case 0x2728: case 0x274C:
        case 0x274E: case 0x2753: case 0x2754: case 0x2755: case 0x2757: case 0x2795: case 0x2796: case 0x2797: case 0x27B0: case 0x27BF:
        case 0x2B1B: case 0x2B1C: case 0x2B50: case 0x2B55: return true;
    }
    return (c >= 0x23E9 && c <= 0x23EC) || (c >= 0x2648 && c <= 0x2653);
}
// byte length of the emoji cluster that starts at s[i], 0 when s[i] is not the start of one
inline size_t emojiLen(const std::string& s, size_t i) {
    if (i >= s.size() || (unsigned char)s[i] < 0x80) {                          // keycap: 1 / # / * + FE0F? + 20E3
        if (i < s.size()) { const char ch = s[i]; if ((ch >= '0' && ch <= '9') || ch == '#' || ch == '*') {
            size_t j = i + 1; if (s.compare(j, 3, "\xEF\xB8\x8F") == 0) j += 3;
            if (s.compare(j, 3, "\xE2\x83\xA3") == 0) return j + 3 - i; } }
        return 0;
    }
    size_t n = 0; uint32_t c = utf8Decode(s, i, &n); size_t j = i + n;
    if (isRegionalIndicator(c)) {                                                // flag = two regional indicators
        if (j < s.size()) { size_t n2 = 0; if (isRegionalIndicator(utf8Decode(s, j, &n2))) return j + n2 - i; }
        return n;
    }
    bool vs = false;
    if (j + 2 < s.size() + 0 && s.compare(j, 3, "\xEF\xB8\x8F") == 0) vs = true;
    if (!isEmojiDefault(c) && !vs) return 0;
    for (;;) {                                                                   // base [FE0F] [tone] [tags] (ZWJ base ...)*
        if (s.compare(j, 3, "\xEF\xB8\x8F") == 0) j += 3;
        size_t m = 0;
        if (j < s.size() && (unsigned char)s[j] >= 0xF0) {
            uint32_t d = utf8Decode(s, j, &m);
            if (isEmojiModifier(d)) j += m;
            else if (d >= 0xE0020 && d <= 0xE007F) { while (j < s.size() && (unsigned char)s[j] >= 0xF0) { d = utf8Decode(s, j, &m); if (d < 0xE0020 || d > 0xE007F) break; j += m; } }
        }
        if (s.compare(j, 3, "\xE2\x80\x8D") == 0 && j + 3 < s.size()) {         // ZWJ followed by another emoji
            size_t m2 = 0; uint32_t d = utf8Decode(s, j + 3, &m2);
            const bool more = isEmojiDefault(d) || (j + 3 + m2 + 2 < s.size() + 0 && s.compare(j + 3 + m2, 3, "\xEF\xB8\x8F") == 0);
            if (more) { j += 3 + m2; continue; }
        }
        break;
    }
    return j - i;
}
// next / previous caret position that treats an emoji sequence as one character
inline size_t clusterNext(const std::string& s, size_t i) { const size_t e = emojiLen(s, i); return e ? i + e : utf8Next(s, i); }
inline size_t clusterPrev(const std::string& s, size_t i) {
    if (i == 0) return 0;
    const size_t p = utf8Prev(s, i);
    for (size_t k = (p > 40 ? p - 40 : 0); k < p; k = utf8Next(s, k)) { const size_t e = emojiLen(s, k); if (e && k + e >= i && k < i) return k; }
    return p;
}

} // namespace om
