#include "ui/Painter.h"
#include <cmath>
#include <cstring>

namespace om {

static const char* facePath(Face f) {
    switch (f) {
        case Face::Regular:  return "Fonts/Inter-Regular.otf";
        case Face::Medium:   return "Fonts/Inter-Medium.otf";
        case Face::SemiBold: return "Fonts/Inter-SemiBold.otf";
        default:             return "Fonts/MaterialIcons-Regular.ttf";
    }
}

Painter::~Painter() {
    for (auto& kv : m_text) if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    for (auto& kv : m_rr) SDL_DestroyTexture(kv.second);
    for (auto& kv : m_shadow) SDL_DestroyTexture(kv.second);
}

void Painter::beginFrame(SDL_Renderer* r, float pxPerDp, int pw, int ph) {
    m_r = r; ++m_frame; m_pw = pw; m_ph = ph;
    if (std::fabs(pxPerDp - m_scale) > 0.001f) {          // density changed: every cached texture is the wrong size now
        m_scale = pxPerDp;
        for (auto& kv : m_text) if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
        m_text.clear(); m_widths.clear();
        for (auto& kv : m_rr) SDL_DestroyTexture(kv.second);
        m_rr.clear();
        for (auto& kv : m_shadow) SDL_DestroyTexture(kv.second);
        m_shadow.clear();
    }
    m_ox = m_oy = 0; m_offsets.clear(); m_clips.clear(); m_alphas.clear(); m_alpha = 1;
    SDL_SetRenderClipRect(m_r, nullptr);
    if ((m_frame & 63) == 0) trimTextCache();
}

// ---- clip / alpha --------------------------------------------------------------------------------------------------
void Painter::pushClip(Rect r) {
    Rect a = toAbs(r);
    if (!m_clips.empty()) a = intersect(a, m_clips.back());
    m_clips.push_back(a); applyClip();
}
void Painter::popClip() { if (!m_clips.empty()) m_clips.pop_back(); applyClip(); }
Rect Painter::currentClip() const { return m_clips.empty() ? screen() : m_clips.back(); }
void Painter::applyClip() {
    if (m_clips.empty()) { SDL_SetRenderClipRect(m_r, nullptr); return; }
    const Rect& c = m_clips.back();
    SDL_Rect px{(int)std::floor(c.x * m_scale + 0.001f), (int)std::floor(c.y * m_scale + 0.001f), (int)std::ceil(c.w * m_scale - 0.001f), (int)std::ceil(c.h * m_scale - 0.001f)};
    if (px.w < 0) px.w = 0; if (px.h < 0) px.h = 0;
    SDL_SetRenderClipRect(m_r, &px);
}

// ---- shapes --------------------------------------------------------------------------------------------------------
static SDL_FColor fc(Color c) { return SDL_FColor{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f}; }

void Painter::fillRect(Rect r, Color c) {
    c = col(c); if (c.a == 0) return;
    float x0 = std::round((r.x + m_ox) * m_scale), y0 = std::round((r.y + m_oy) * m_scale);
    float x1 = std::round((r.x + r.w + m_ox) * m_scale), y1 = std::round((r.y + r.h + m_oy) * m_scale);
    if (x1 <= x0 || y1 <= y0) return;
    SDL_SetRenderDrawBlendMode(m_r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_r, c.r, c.g, c.b, c.a);
    SDL_FRect d{x0, y0, x1 - x0, y1 - y0};
    SDL_RenderFillRect(m_r, &d);
}

SDL_Texture* Painter::rrTexture(int rpx) {
    auto it = m_rr.find(rpx); if (it != m_rr.end()) return it->second;
    const int S = rpx * 2 + 2;
    SDL_Surface* s = SDL_CreateSurface(S, S, SDL_PIXELFORMAT_RGBA32);
    Uint8* px = (Uint8*)s->pixels;
    for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) {
        // distance from the pixel centre to the rounded-rect boundary (negative inside)
        float cx = x + 0.5f, cy = y + 0.5f;
        float qx = std::fabs(cx - S * 0.5f) - (S * 0.5f - rpx), qy = std::fabs(cy - S * 0.5f) - (S * 0.5f - rpx);
        float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
        float d = std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - rpx;
        float a = clampf(0.5f - d, 0.0f, 1.0f);
        Uint8* p = px + y * s->pitch + x * 4; p[0] = p[1] = p[2] = 255; p[3] = (Uint8)std::lround(a * 255);
    }
    SDL_Texture* t = SDL_CreateTextureFromSurface(m_r, s);
    SDL_DestroySurface(s);
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    m_rr[rpx] = t; return t;
}

SDL_Texture* Painter::shadowTexture(int rpx, int blur) {
    const int key = rpx * 1000 + blur;
    auto it = m_shadow.find(key); if (it != m_shadow.end()) return it->second;
    const int C = rpx + blur, S = C * 2 + 2;
    SDL_Surface* s = SDL_CreateSurface(S, S, SDL_PIXELFORMAT_RGBA32);
    Uint8* px = (Uint8*)s->pixels;
    for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) {
        float cx = x + 0.5f, cy = y + 0.5f, half = S * 0.5f - blur;     // the solid shape is inset by `blur`
        float qx = std::fabs(cx - S * 0.5f) - (half - rpx), qy = std::fabs(cy - S * 0.5f) - (half - rpx);
        float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
        float d = std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - rpx;
        float a = 0.5f * std::erfc(d / (blur * 0.55f + 0.001f));
        Uint8* p = px + y * s->pitch + x * 4; p[0] = p[1] = p[2] = 255; p[3] = (Uint8)std::lround(clampf(a, 0, 1) * 255);
    }
    SDL_Texture* t = SDL_CreateTextureFromSurface(m_r, s);
    SDL_DestroySurface(s);
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    m_shadow[key] = t; return t;
}

// draws a (w x h) pixel rectangle from a square 9-slice texture whose corners are `corner` px
void Painter::drawNine(SDL_Texture* tex, int S, int corner, float x, float y, float w, float h, Color c) {
    const float xs[4] = {x, x + corner, x + w - corner, x + w}, ys[4] = {y, y + corner, y + h - corner, y + h};
    const float us[4] = {0, (float)corner / S, (float)(S - corner) / S, 1};
    SDL_Vertex v[16]; int idx[54]; int n = 0;
    SDL_FColor col4 = fc(c);
    for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) { v[j * 4 + i] = SDL_Vertex{{xs[i], ys[j]}, col4, {us[i], us[j]}}; }
    for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) {
        int a = j * 4 + i, b = a + 1, d = a + 4, e = d + 1;
        idx[n++] = a; idx[n++] = b; idx[n++] = d; idx[n++] = b; idx[n++] = e; idx[n++] = d;
    }
    SDL_RenderGeometry(m_r, tex, v, 16, idx, n);
}

void Painter::fillRR(Rect r, float radius, Color c) {
    c = col(c); if (c.a == 0) return;
    float x0 = std::round((r.x + m_ox) * m_scale), y0 = std::round((r.y + m_oy) * m_scale);
    float x1 = std::round((r.x + r.w + m_ox) * m_scale), y1 = std::round((r.y + r.h + m_oy) * m_scale);
    float w = x1 - x0, h = y1 - y0; if (w <= 0 || h <= 0) return;
    int rp = (int)std::floor(std::min(radius * m_scale + 0.5f, std::min(w, h) * 0.5f));   // corner can never exceed half the (rounded) size
    if (rp <= 0) {
        SDL_SetRenderDrawBlendMode(m_r, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(m_r, c.r, c.g, c.b, c.a);
        SDL_FRect d{x0, y0, w, h}; SDL_RenderFillRect(m_r, &d); return;
    }
    drawNine(rrTexture(rp), rp * 2 + 2, rp, x0, y0, w, h, c);
}

void Painter::strokeRR(Rect r, float radius, float thick, Color stroke, Color behind) {
    fillRR(r, radius, stroke);
    fillRR(inset(r, thick), std::max(0.0f, radius - thick), behind);
}

void Painter::shadow(Rect r, float radius, float elev, bool dark) {
    if (elev <= 0) return;
    const float blurDp = elev * 1.6f, oy = elev * 0.55f;
    const int rp = (int)std::lround(radius * m_scale), bp = std::max(1, (int)std::lround(blurDp * m_scale));
    float x0 = std::round((r.x - blurDp + m_ox) * m_scale), y0 = std::round((r.y - blurDp + oy + m_oy) * m_scale);
    float w = std::round((r.w + blurDp * 2) * m_scale), h = std::round((r.h + blurDp * 2) * m_scale);
    Color c = col(rgb(0, 0, 0, dark ? 150 : 56));
    drawNine(shadowTexture(rp, bp), (rp + bp) * 2 + 2, rp + bp, x0, y0, w, h, c);
}

void Painter::line(float x1, float y1, float x2, float y2, float thick, Color c) {
    c = col(c); float dx = x2 - x1, dy = y2 - y1, len = std::sqrt(dx * dx + dy * dy); if (len < 0.0001f) return;
    float nx = -dy / len * thick * 0.5f * m_scale, ny = dx / len * thick * 0.5f * m_scale;
    float ax = (x1 + m_ox) * m_scale, ay = (y1 + m_oy) * m_scale, bx = (x2 + m_ox) * m_scale, by = (y2 + m_oy) * m_scale;
    SDL_FColor f = fc(c);
    SDL_Vertex v[4] = {{{ax + nx, ay + ny}, f, {0, 0}}, {{ax - nx, ay - ny}, f, {0, 0}}, {{bx + nx, by + ny}, f, {0, 0}}, {{bx - nx, by - ny}, f, {0, 0}}};
    int idx[6] = {0, 1, 2, 1, 3, 2};
    SDL_RenderGeometry(m_r, nullptr, v, 4, idx, 6);
}

void Painter::arc(float cx, float cy, float radius, float thick, float a0, float a1, Color c) {
    const int seg = std::max(6, (int)(std::fabs(a1 - a0) / 0.18f));
    float px = cx + std::cos(a0) * radius, py = cy + std::sin(a0) * radius;
    for (int i = 1; i <= seg; ++i) {
        float a = a0 + (a1 - a0) * i / seg, x = cx + std::cos(a) * radius, y = cy + std::sin(a) * radius;
        line(px, py, x, y, thick, c); px = x; py = y;
    }
}

void Painter::triangle(float x1, float y1, float x2, float y2, float x3, float y3, Color c) {
    c = col(c); SDL_FColor f = fc(c);
    SDL_Vertex v[3] = {{{(x1 + m_ox) * m_scale, (y1 + m_oy) * m_scale}, f, {0, 0}}, {{(x2 + m_ox) * m_scale, (y2 + m_oy) * m_scale}, f, {0, 0}},
                       {{(x3 + m_ox) * m_scale, (y3 + m_oy) * m_scale}, f, {0, 0}}};
    SDL_RenderGeometry(m_r, nullptr, v, 3, nullptr, 0);
}

// ---- text ----------------------------------------------------------------------------------------------------------
TTF_Font* Painter::fontFor(Font f) {
    const int px = std::max(6, (int)std::lround(f.size * m_scale));
    TTF_Font* t = m_assets.font(facePath(f.face), (float)px);
    if (t && !m_prepared[t]) {
        m_prepared[t] = true;
        TTF_SetFontHinting(t, TTF_HINTING_LIGHT);
#ifdef __ANDROID__
        // best-effort system fallbacks so emoji / CJK in real mail render instead of showing boxes
        static const char* fb[] = {"/system/fonts/NotoColorEmoji.ttf", "/system/fonts/NotoSansCJK-Regular.ttc", "/system/fonts/DroidSansFallback.ttf"};
        if (f.face != Face::Icons) for (const char* p : fb) {
            SDL_PathInfo info; if (!SDL_GetPathInfo(p, &info)) continue;
            if (TTF_Font* ff = m_assets.font(p, (float)px)) TTF_AddFallbackFont(t, ff);
        }
#endif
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
    TTF_Font* t = fontFor(f); if (!t) return nullptr;
    SDL_Surface* surf = TTF_RenderText_Blended(t, s.c_str(), s.size(), SDL_Color{255, 255, 255, 255});
    if (!surf) return nullptr;
    TexEntry e; e.tex = SDL_CreateTextureFromSurface(m_r, surf); e.w = surf->w; e.h = surf->h; e.used = m_frame;
    SDL_DestroySurface(surf);
    if (!e.tex) return nullptr;
    SDL_SetTextureScaleMode(e.tex, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureBlendMode(e.tex, SDL_BLENDMODE_BLEND);
    auto res = m_text.emplace(k, e);
    return &res.first->second;
}

void Painter::trimTextCache() {
    if (m_text.size() < 500) return;
    for (auto it = m_text.begin(); it != m_text.end();) {
        if (it->second.used + 120 < m_frame) { SDL_DestroyTexture(it->second.tex); it = m_text.erase(it); } else ++it;
    }
}

std::string Painter::ellipsize(const std::string& s, Font f, float maxW) {
    if (maxW <= 0 || textWidth(s, f) <= maxW) return s;
    const float ell = textWidth("\xE2\x80\xA6", f);
    std::vector<size_t> ends;                                // byte offset after each character
    for (size_t i = 0; i < s.size(); i = utf8Next(s, i)) ends.push_back(utf8Next(s, i));
    int lo = 0, hi = (int)ends.size();                       // lo = number of characters known to fit
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (textWidth(s.substr(0, ends[mid - 1]), f) + ell <= maxW) lo = mid; else hi = mid - 1;
    }
    std::string out = lo > 0 ? s.substr(0, ends[lo - 1]) : "";
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out + "\xE2\x80\xA6";
}

float Painter::text(float x, float y, const std::string& s, Font f, Color c, float maxW) {
    if (s.empty()) return 0;
    c = col(c); if (c.a == 0) return 0;
    std::string shown = maxW > 0 ? ellipsize(s, f, maxW) : s;
    TexEntry* e = textTexture(shown, f); if (!e) return 0;
    SDL_FRect d{std::round((x + m_ox) * m_scale), std::round((y + m_oy) * m_scale), (float)e->w, (float)e->h};
    SDL_SetTextureColorMod(e->tex, c.r, c.g, c.b); SDL_SetTextureAlphaMod(e->tex, c.a);
    SDL_RenderTexture(m_r, e->tex, nullptr, &d);
    return e->w / m_scale;
}
float Painter::textRight(float xr, float y, const std::string& s, Font f, Color c, float maxW) {
    std::string shown = maxW > 0 ? ellipsize(s, f, maxW) : s; float w = textWidth(shown, f); text(xr - w, y, shown, f, c); return w;
}
float Painter::textCenter(float cx, float y, const std::string& s, Font f, Color c, float maxW) {
    std::string shown = maxW > 0 ? ellipsize(s, f, maxW) : s; float w = textWidth(shown, f); text(cx - w / 2, y, shown, f, c); return w;
}

void Painter::icon(uint32_t cp, float cx, float cy, float size, Color c) {
    const std::string g = utf8Encode(cp); Font f{Face::Icons, size};
    TexEntry* e = textTexture(g, f); if (!e) return;
    c = col(c); if (c.a == 0) return;
    SDL_FRect d{std::round((cx + m_ox) * m_scale - e->w * 0.5f), std::round((cy + m_oy) * m_scale - e->h * 0.5f), (float)e->w, (float)e->h};
    SDL_SetTextureColorMod(e->tex, c.r, c.g, c.b); SDL_SetTextureAlphaMod(e->tex, c.a);
    SDL_RenderTexture(m_r, e->tex, nullptr, &d);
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
            size_t sp = rest.rfind(' ', fit);                   // prefer breaking at a space
            if (sp != std::string::npos && sp > 0) cut = sp;
            else if (cut == 0) cut = utf8Next(rest, 0);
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
        size_t n = utf8Next(s, i); float w = textWidth(s.substr(0, n), f);
        if (xOffset < (prev + w) * 0.5f) { best = i; break; }
        if (xOffset < w) { best = n; break; }
        prev = w; i = n; best = s.size();
    }
    return best;
}

} // namespace om
