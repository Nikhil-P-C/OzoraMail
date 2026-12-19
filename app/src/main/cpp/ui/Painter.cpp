#include "ui/Painter.h"
#include <cmath>
#include "platform/Notify.h"

namespace om {

static const char* facePath(Face f) {
    return f == Face::Pixel ? "Fonts/Pixel Game.otf" : f == Face::Body ? "Fonts/Inter-Regular.otf" : "Fonts/Twemoji.Mozilla.ttf";
}

Painter::~Painter() {
    for (auto& kv : m_text) if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    if (m_glow) SDL_DestroyTexture(m_glow);
}

void Painter::beginFrame(SDL_Renderer* r, float pxPerDp, int pw, int ph) {
    if (r != m_r && m_r) {                                   // renderer replaced: every texture died with it
        m_text.clear(); m_widths.clear(); m_glow = nullptr;
    }
    m_r = r; ++m_frame; m_pw = pw; m_ph = ph;
    if (std::fabs(pxPerDp - m_scale) > 0.001f) {             // density changed: cached text is the wrong size now
        m_scale = pxPerDp;
        for (auto& kv : m_text) if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
        m_text.clear(); m_widths.clear();
    }
    m_ox = m_oy = 0; m_offsets.clear(); m_clips.clear(); m_alphas.clear(); m_alpha = 1;
    SDL_SetRenderClipRect(m_r, nullptr);
    if ((m_frame & 63) == 0) trimTextCache();
}

// ---- clip ---------------------------------------------------------------------------------------------------------
void Painter::pushClip(Rect r) {
    Rect a = toAbs(r);
    if (!m_clips.empty()) a = intersect(a, m_clips.back());
    m_clips.push_back(a); applyClip();
}
void Painter::popClip() { if (!m_clips.empty()) m_clips.pop_back(); applyClip(); }
void Painter::applyClip() {
    if (m_clips.empty()) { SDL_SetRenderClipRect(m_r, nullptr); return; }
    const Rect& c = m_clips.back();
    SDL_Rect px{(int)std::floor(c.x * m_scale + 0.001f), (int)std::floor(c.y * m_scale + 0.001f), (int)std::ceil(c.w * m_scale - 0.001f), (int)std::ceil(c.h * m_scale - 0.001f)};
    if (px.w < 0) px.w = 0;
    if (px.h < 0) px.h = 0;
    SDL_SetRenderClipRect(m_r, &px);
}

// ---- shapes -------------------------------------------------------------------------------------------------------
static SDL_FColor fc(Color c) { return SDL_FColor{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f}; }

void Painter::fillRect(Rect r, Color c) {
    c = col(c); if (c.a == 0) return;
    const float x0 = std::round((r.x + m_ox) * m_scale), y0 = std::round((r.y + m_oy) * m_scale);
    const float x1 = std::round((r.x + r.w + m_ox) * m_scale), y1 = std::round((r.y + r.h + m_oy) * m_scale);
    if (x1 <= x0 || y1 <= y0) return;
    SDL_SetRenderDrawBlendMode(m_r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_r, c.r, c.g, c.b, c.a);
    SDL_FRect d{x0, y0, x1 - x0, y1 - y0};
    SDL_RenderFillRect(m_r, &d);
}

void Painter::strokeRect(Rect r, Color c, float t) {
    const float px = std::max(1.0f, std::round(t * m_scale)) / m_scale;       // at least one device pixel
    fillRect(Rect{r.x, r.y, r.w, px}, c);
    fillRect(Rect{r.x, r.y + r.h - px, r.w, px}, c);
    fillRect(Rect{r.x, r.y + px, px, r.h - 2 * px}, c);
    fillRect(Rect{r.x + r.w - px, r.y + px, px, r.h - 2 * px}, c);
}

void Painter::quad(const SDL_FPoint& a, const SDL_FPoint& b, const SDL_FPoint& c, const SDL_FPoint& d, SDL_FColor ca, SDL_FColor cb, SDL_FColor cc, SDL_FColor cd) {
    const SDL_Vertex v[4] = {{a, ca, {0, 0}}, {b, cb, {0, 0}}, {c, cc, {0, 0}}, {d, cd, {0, 0}}};
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(m_r, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(m_r, nullptr, v, 4, idx, 6);
}


void Painter::hfade(Rect r, Color l, Color rr) {
    l = col(l); rr = col(rr);
    const float x0 = (r.x + m_ox) * m_scale, y0 = (r.y + m_oy) * m_scale, x1 = (r.x + r.w + m_ox) * m_scale, y1 = (r.y + r.h + m_oy) * m_scale;
    quad({x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, fc(l), fc(rr), fc(rr), fc(l));
}
void Painter::vfade(Rect r, Color t, Color b) {
    t = col(t); b = col(b);
    const float x0 = (r.x + m_ox) * m_scale, y0 = (r.y + m_oy) * m_scale, x1 = (r.x + r.w + m_ox) * m_scale, y1 = (r.y + r.h + m_oy) * m_scale;
    quad({x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, fc(t), fc(t), fc(b), fc(b));
}

void Painter::line(float x1, float y1, float x2, float y2, float thick, Color c) {
    c = col(c); if (c.a == 0) return;
    const float ax = (x1 + m_ox) * m_scale, ay = (y1 + m_oy) * m_scale, bx = (x2 + m_ox) * m_scale, by = (y2 + m_oy) * m_scale;
    float dx = bx - ax, dy = by - ay; const float len = std::sqrt(dx * dx + dy * dy); if (len < 0.01f) return;
    const float h = std::max(1.0f, thick * m_scale) * 0.5f, nx = -dy / len * h, ny = dx / len * h;
    const SDL_FColor f = fc(c);
    quad({ax + nx, ay + ny}, {bx + nx, by + ny}, {bx - nx, by - ny}, {ax - nx, ay - ny}, f, f, f, f);
}

void Painter::diamond(float cx, float cy, float h, Color c, bool filled) {
    if (filled) {
        c = col(c); if (c.a == 0) return;
        const float x = (cx + m_ox) * m_scale, y = (cy + m_oy) * m_scale, r = h * m_scale; const SDL_FColor f = fc(c);
        quad({x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}, f, f, f, f);
    } else {
        line(cx, cy - h, cx + h, cy, 1, c); line(cx + h, cy, cx, cy + h, 1, c);
        line(cx, cy + h, cx - h, cy, 1, c); line(cx - h, cy, cx, cy - h, 1, c);
    }
}

SDL_Texture* Painter::glowTexture() {
    if (m_glow) return m_glow;
    const int S = 128;
    SDL_Surface* s = SDL_CreateSurface(S, S, SDL_PIXELFORMAT_RGBA32);
    Uint8* px = (Uint8*)s->pixels;
    for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) {
        const float dx = (x + 0.5f) / S * 2 - 1, dy = (y + 0.5f) / S * 2 - 1;     // CSS radial-gradient(closest-side, c, transparent): linear falloff
        const float a = clampf(1.0f - std::sqrt(dx * dx + dy * dy), 0, 1);
        Uint8* p = px + y * s->pitch + x * 4; p[0] = p[1] = p[2] = 255; p[3] = (Uint8)std::lround(a * 255);
    }
    m_glow = SDL_CreateTextureFromSurface(m_r, s); SDL_DestroySurface(s);
    if (m_glow) { SDL_SetTextureScaleMode(m_glow, SDL_SCALEMODE_LINEAR); SDL_SetTextureBlendMode(m_glow, SDL_BLENDMODE_BLEND); }
    return m_glow;
}

void Painter::glow(Rect box, Color core, float alpha) {
    SDL_Texture* t = glowTexture(); if (!t) return;
    const float a = clampf(alpha * m_alpha, 0, 1); if (a <= 0.002f) return;
    SDL_FRect d{(box.x + m_ox) * m_scale, (box.y + m_oy) * m_scale, box.w * m_scale, box.h * m_scale};
    SDL_SetTextureColorMod(t, core.r, core.g, core.b); SDL_SetTextureAlphaMod(t, (Uint8)std::lround(a * 255));
    SDL_RenderTexture(m_r, t, nullptr, &d);
}

// ---- text ---------------------------------------------------------------------------------------------------------
TTF_Font* Painter::fontFor(Font f) {
    const int px = std::max(6, (int)std::lround(f.size * m_scale));
    TTF_Font* t = m_assets.font(facePath(f.face), (float)px);
    if (t && !m_prepared[t]) {
        m_prepared[t] = true;
        TTF_SetFontHinting(t, f.face == Face::Pixel ? TTF_HINTING_NORMAL : TTF_HINTING_LIGHT);
        if (f.face == Face::Emoji) SDL_Log("OzoraMail emoji font loaded, has U+1F600: %d", (int)TTF_FontHasGlyph(t, 0x1F600));
        if (f.face != Face::Emoji) {
            if (f.face == Face::Pixel)                       // glyphs the pixel font lacks (accents, symbols) come from the body face
                if (TTF_Font* body = m_assets.font(facePath(Face::Body), (float)px)) TTF_AddFallbackFont(t, body);
            if (TTF_Font* em = m_assets.font(facePath(Face::Emoji), (float)px)) TTF_AddFallbackFont(t, em);   // so measuring / wrapping know emoji widths
#ifdef __ANDROID__
            static const char* fb[] = {"/system/fonts/NotoSansCJK-Regular.ttc", "/system/fonts/DroidSansFallback.ttf"};
            for (const char* p : fb) {
                SDL_PathInfo info; if (!SDL_GetPathInfo(p, &info)) continue;
                if (TTF_Font* ff = m_assets.font(p, (float)px)) TTF_AddFallbackFont(t, ff);
            }
#endif
        }
    }
    return t;
}
std::string Painter::fontKey(Font f) const { return std::to_string((int)f.face) + ":" + std::to_string((int)std::lround(f.size * m_scale)) + ":"; }

float Painter::lineHeight(Font f) { TTF_Font* t = fontFor(f); return t ? TTF_GetFontHeight(t) / m_scale : f.size * 1.3f; }

float Painter::textWidth(const std::string& s, Font f) {
    if (s.empty()) return 0;
    const std::string k = fontKey(f) + s;
    auto it = m_widths.find(k); if (it != m_widths.end()) return it->second / m_scale;
    TTF_Font* t = fontFor(f); int w = 0, h = 0;
    if (t) TTF_GetStringSize(t, s.c_str(), s.size(), &w, &h);
    if (m_widths.size() > 6000) m_widths.clear();
    m_widths[k] = w; return w / m_scale;
}

Painter::TexEntry* Painter::textTexture(const std::string& s, Font f) {
    const std::string k = fontKey(f) + s;
    auto it = m_text.find(k);
    if (it != m_text.end()) { it->second.used = m_frame; return &it->second; }
    SDL_Surface* surf = nullptr;
    if (f.face == Face::Emoji) {                                                                                  // the phone's own emoji renderer, when it has one
        surf = platform::renderEmoji(s, std::max(6, (int)std::lround(f.size * m_scale)));
        static bool said = false; if (!said) { said = true; SDL_Log("OzoraMail emoji: system renderer %s", surf ? "works" : "unavailable, using the bundled font"); }
    }
    if (!surf) {
        TTF_Font* t = fontFor(f); if (!t) return nullptr;
        surf = TTF_RenderText_Blended(t, s.c_str(), s.size(), SDL_Color{255, 255, 255, 255});
    }
    if (!surf) return nullptr;
    TexEntry e; e.tex = SDL_CreateTextureFromSurface(m_r, surf); e.w = surf->w; e.h = surf->h; e.used = m_frame;
    SDL_DestroySurface(surf);
    if (!e.tex) return nullptr;
    SDL_SetTextureScaleMode(e.tex, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureBlendMode(e.tex, SDL_BLENDMODE_BLEND);
    return &m_text.emplace(k, e).first->second;
}

void Painter::trimTextCache() {
    if (m_text.size() < 500) return;
    for (auto it = m_text.begin(); it != m_text.end();)
        if (it->second.used + 120 < m_frame) { SDL_DestroyTexture(it->second.tex); it = m_text.erase(it); } else ++it;
}

std::string Painter::ellipsize(const std::string& s, Font f, float maxW) {
    if (maxW <= 0 || textWidth(s, f) <= maxW) return s;
    const float ell = textWidth("\xE2\x80\xA6", f);
    std::vector<size_t> ends;                                // byte offset after each character
    for (size_t i = 0; i < s.size(); i = clusterNext(s, i)) ends.push_back(clusterNext(s, i));
    int lo = 0, hi = (int)ends.size();                       // lo = number of characters known to fit
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        if (textWidth(s.substr(0, ends[mid - 1]), f) + ell <= maxW) lo = mid; else hi = mid - 1;
    }
    std::string out = lo > 0 ? s.substr(0, ends[lo - 1]) : "";
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out + "\xE2\x80\xA6";
}

bool Painter::emojiShaping() {
    if (m_shaping >= 0) return m_shaping == 1;
    TTF_Font* t = m_assets.font(facePath(Face::Emoji), 32.0f); int w1 = 0, w2 = 0, h = 0;
    if (t) { TTF_GetStringSize(t, "\xF0\x9F\x87\xAE", 0, &w1, &h); TTF_GetStringSize(t, "\xF0\x9F\x87\xAE\xF0\x9F\x87\xB3", 0, &w2, &h); }
    m_shaping = (w1 > 0 && w2 < w1 * 1.8f) ? 1 : 0; return m_shaping == 1;
}
std::string Painter::emojiRun(const std::string& run) {
    if (emojiShaping()) return run;
    std::string o;                                           // no shaping: skin tones and joiners would show as stray glyphs
    for (size_t i = 0; i < run.size();) {
        size_t n = 0; const uint32_t c = utf8Decode(run, i, &n);
        if (c != 0x200D && c != 0xFE0F && !isEmojiModifier(c) && !(c >= 0xE0020 && c <= 0xE007F) && c != 0x20E3) o += run.substr(i, n);
        i += n;
    }
    return o.empty() ? run : o;
}

float Painter::text(float x, float y, const std::string& s, Font f, Color c, float maxW) {
    if (s.empty()) return 0;
    c = col(c); if (c.a == 0) return 0;
    const std::string shown = maxW > 0 ? ellipsize(s, f, maxW) : s;
    bool plain = true; for (unsigned char ch : shown) if (ch >= 0x80) { plain = false; break; }
    const float dyBase = std::round((y + m_oy) * m_scale);
    if (!plain) {                                            // emoji runs are drawn untinted from the colour font
        std::vector<std::pair<std::string, bool>> runs; size_t i = 0, a = 0;
        while (i < shown.size()) {
            const size_t e = emojiLen(shown, i);
            if (e) { if (i > a) runs.push_back({shown.substr(a, i - a), false}); runs.push_back({emojiRun(shown.substr(i, e)), true}); i += e; a = i; }
            else i = utf8Next(shown, i);
        }
        if (!runs.empty()) {
            if (a < shown.size()) runs.push_back({shown.substr(a), false});
            float cx = std::round((x + m_ox) * m_scale), total = 0; const float lineH = lineHeight(f) * m_scale;
            for (auto& r : runs) {
                if (r.second) {
                    TexEntry* e = textTexture(r.first, Font{Face::Emoji, f.size}); if (!e) continue;
                    const bool shadow = c.r + c.g + c.b < 40;       // the menu's black drop shadow: draw a dark silhouette
                    SDL_FRect d{cx, dyBase + std::round((lineH - e->h) / 2), (float)e->w, (float)e->h};
                    if (shadow) SDL_SetTextureColorMod(e->tex, c.r, c.g, c.b); else SDL_SetTextureColorMod(e->tex, 255, 255, 255);
                    SDL_SetTextureAlphaMod(e->tex, c.a); SDL_RenderTexture(m_r, e->tex, nullptr, &d);
                    cx += e->w; total += e->w;
                } else {
                    TexEntry* e = textTexture(r.first, f); if (!e) continue;
                    SDL_FRect d{cx, dyBase, (float)e->w, (float)e->h};
                    SDL_SetTextureColorMod(e->tex, c.r, c.g, c.b); SDL_SetTextureAlphaMod(e->tex, c.a); SDL_RenderTexture(m_r, e->tex, nullptr, &d);
                    cx += e->w; total += e->w;
                }
            }
            return total / m_scale;
        }
    }
    TexEntry* e = textTexture(shown, f); if (!e) return 0;
    SDL_FRect d{std::round((x + m_ox) * m_scale), dyBase, (float)e->w, (float)e->h};
    SDL_SetTextureColorMod(e->tex, c.r, c.g, c.b); SDL_SetTextureAlphaMod(e->tex, c.a);
    SDL_RenderTexture(m_r, e->tex, nullptr, &d);
    return e->w / m_scale;
}
float Painter::textRight(float xr, float y, const std::string& s, Font f, Color c, float maxW) {
    const std::string shown = maxW > 0 ? ellipsize(s, f, maxW) : s; const float w = textWidth(shown, f); text(xr - w, y, shown, f, c); return w;
}
float Painter::textCenter(float cx, float y, const std::string& s, Font f, Color c, float maxW) {
    const std::string shown = maxW > 0 ? ellipsize(s, f, maxW) : s; const float w = textWidth(shown, f); text(cx - w / 2, y, shown, f, c); return w;
}

float Painter::spacedWidth(const std::string& s, Font f, float em) {
    float w = 0; size_t n = 0;
    for (size_t i = 0; i < s.size(); i = clusterNext(s, i), ++n) w += textWidth(s.substr(i, clusterNext(s, i) - i), f);
    return n ? w + (n - 1) * em * f.size : 0;
}
float Painter::spaced(float x, float y, const std::string& s, Font f, Color c, float em) {
    const float gap = em * f.size; float cx = x;
    for (size_t i = 0; i < s.size(); i = clusterNext(s, i)) {
        const std::string g = s.substr(i, clusterNext(s, i) - i);
        if (g != " ") text(cx, y, g, f, c);
        cx += textWidth(g, f) + gap;
    }
    return cx - x - (s.empty() ? 0 : gap);
}
float Painter::spacedCenter(float cx, float y, const std::string& s, Font f, Color c, float em) {
    const float w = spacedWidth(s, f, em); spaced(cx - w / 2, y, s, f, c, em); return w;
}

float Painter::shadowText(float x, float y, const std::string& s, Font f, Color c, float maxW) {
    text(x + 2, y + 3, s, f, Color{0, 0, 0, 190}, maxW);
    return text(x, y, s, f, c, maxW);
}
float Painter::shadowSpaced(float x, float y, const std::string& s, Font f, Color c, float em) {
    spaced(x + 2, y + 3, s, f, Color{0, 0, 0, 190}, em);
    return spaced(x, y, s, f, c, em);
}

std::vector<std::string> Painter::wrap(const std::string& s, Font f, float maxW, int maxLines) {
    std::vector<std::string> out; TTF_Font* t = fontFor(f);
    const int maxPx = std::max(8, (int)std::lround(maxW * m_scale));
    for (const std::string& para : split(s, '\n')) {
        std::string rest = para;
        if (rest.empty()) { out.push_back(""); continue; }
        while (!rest.empty()) {
            size_t fit = rest.size();
            if (t) { int mw = 0; size_t ml = 0; TTF_MeasureString(t, rest.c_str(), rest.size(), maxPx, &mw, &ml); fit = ml; }
            if (fit >= rest.size()) { out.push_back(rest); break; }
            size_t cut = fit;
            const size_t sp = rest.rfind(' ', fit);              // prefer breaking at a space
            if (sp != std::string::npos && sp > 0) cut = sp;
            else if (cut == 0) cut = clusterNext(rest, 0);
            else if (cut < rest.size()) { const size_t b = clusterPrev(rest, cut); const size_t e = emojiLen(rest, b); if (e && b < cut && cut < b + e) cut = b > 0 ? b : b + e; }
            std::string line = rest.substr(0, cut);
            while (!line.empty() && line.back() == ' ') line.pop_back();
            out.push_back(line);
            size_t nxt = cut; while (nxt < rest.size() && rest[nxt] == ' ') ++nxt;
            rest = rest.substr(nxt);
            if (maxLines > 0 && (int)out.size() >= maxLines) { out.back() = ellipsize(out.back() + (rest.empty() ? "" : " " + rest), f, maxW); return out; }
        }
        if (maxLines > 0 && (int)out.size() >= maxLines) return out;
    }
    return out;
}

size_t Painter::fitBytes(const char* s, size_t len, Font f, float maxW) {
    TTF_Font* t = fontFor(f); if (!t || len == 0) return len;
    int mw = 0; size_t ml = 0;
    TTF_MeasureString(t, s, len, std::max(1, (int)std::lround(maxW * m_scale)), &mw, &ml);
    return ml;
}

size_t Painter::caretIndexAt(const std::string& s, Font f, float xOffset) {
    if (xOffset <= 0 || s.empty()) return 0;
    size_t best = s.size(); float prev = 0;
    for (size_t i = 0; i < s.size();) {
        const size_t n = clusterNext(s, i); const float w = textWidth(s.substr(0, n), f);
        if (xOffset < (prev + w) * 0.5f) { best = i; break; }
        if (xOffset < w) { best = n; break; }
        prev = w; i = n; best = s.size();
    }
    return best;
}

} // namespace om
