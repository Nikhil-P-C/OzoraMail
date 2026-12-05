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

} // namespace om
