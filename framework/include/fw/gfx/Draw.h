// fw/gfx/Draw.h - small texture-free drawing helpers built on SDL_RenderGeometry / SDL_RenderDebugText.
// They need no asset files, which makes them ideal for debug overlays, prototypes and the bundled examples.
//
//   fw::draw::fillRect(r, {x,y,w,h}, color);        fw::draw::fillCircle(r, cx, cy, radius, color);
//   fw::draw::ring(r, cx, cy, radius, thickness, color);   fw::draw::glow(r, cx, cy, radius, color);
//   fw::draw::text(r, x, y, "score 10", color, 2.0f);       fw::draw::textWidth("score 10", 2.0f);
//
// text() uses SDL's built-in 8x8 font (ASCII only). `scale` multiplies the 8 px glyph size.
#pragma once
#include <SDL3/SDL.h>
#include <cmath>
#include <string>
#include <vector>

namespace fw::draw {

inline SDL_FColor toF(SDL_Color c) { return SDL_FColor{ c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f }; }

inline void setColor(SDL_Renderer* r, SDL_Color c) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
}

inline void fillRect(SDL_Renderer* r, const SDL_FRect& rect, SDL_Color c) {
    setColor(r, c);
    SDL_RenderFillRect(r, &rect);
}

inline void rect(SDL_Renderer* r, const SDL_FRect& rect, SDL_Color c) {
    setColor(r, c);
    SDL_RenderRect(r, &rect);
}

// Filled disc as a triangle fan. `segments` 24 looks round up to ~100 px radius.
inline void fillCircle(SDL_Renderer* r, float cx, float cy, float radius, SDL_Color c, int segments = 28) {
    if (radius <= 0.0f) return;
    std::vector<SDL_Vertex> v;
    v.reserve((size_t)segments * 3);
    const SDL_FColor col = toF(c);
    const SDL_FPoint nothing{0, 0};
    for (int i = 0; i < segments; ++i) {
        const float a0 = 6.2831853f * (float)i / (float)segments;
        const float a1 = 6.2831853f * (float)(i + 1) / (float)segments;
        v.push_back({{cx, cy}, col, nothing});
        v.push_back({{cx + std::cos(a0) * radius, cy + std::sin(a0) * radius}, col, nothing});
        v.push_back({{cx + std::cos(a1) * radius, cy + std::sin(a1) * radius}, col, nothing});
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r, nullptr, v.data(), (int)v.size(), nullptr, 0);
}

inline void ring(SDL_Renderer* r, float cx, float cy, float radius, float thickness, SDL_Color c, int segments = 36) {
    std::vector<SDL_Vertex> v;
    v.reserve((size_t)segments * 6);
    const SDL_FColor col = toF(c);
    const SDL_FPoint nothing{0, 0};
    const float ro = radius + thickness * 0.5f, ri = radius - thickness * 0.5f;
    for (int i = 0; i < segments; ++i) {
        const float a0 = 6.2831853f * (float)i / (float)segments;
        const float a1 = 6.2831853f * (float)(i + 1) / (float)segments;
        const SDL_FPoint o0{cx + std::cos(a0) * ro, cy + std::sin(a0) * ro}, o1{cx + std::cos(a1) * ro, cy + std::sin(a1) * ro};
        const SDL_FPoint i0{cx + std::cos(a0) * ri, cy + std::sin(a0) * ri}, i1{cx + std::cos(a1) * ri, cy + std::sin(a1) * ri};
        v.push_back({o0, col, nothing}); v.push_back({o1, col, nothing}); v.push_back({i0, col, nothing});
        v.push_back({o1, col, nothing}); v.push_back({i1, col, nothing}); v.push_back({i0, col, nothing});
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r, nullptr, v.data(), (int)v.size(), nullptr, 0);
}

// Soft light: stacked translucent discs, brightest in the middle. Cheap and good enough for torches and sparks.
inline void glow(SDL_Renderer* r, float cx, float cy, float radius, SDL_Color c, int layers = 6) {
    for (int i = layers; i >= 1; --i) {
        const float t = (float)i / (float)layers;
        SDL_Color layer = c;
        layer.a = (Uint8)((float)c.a * (1.0f - t) * 0.55f + 4.0f);
        fillCircle(r, cx, cy, radius * t, layer, 24);
    }
}

inline float textWidth(const std::string& s, float scale = 1.0f)  { return (float)s.size() * 8.0f * scale; }
inline float textHeight(float scale = 1.0f)                         { return 8.0f * scale; }

inline void text(SDL_Renderer* r, float x, float y, const std::string& s, SDL_Color c, float scale = 1.0f) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_SetRenderScale(r, scale, scale);
    SDL_RenderDebugText(r, x / scale, y / scale, s.c_str());
    SDL_SetRenderScale(r, 1.0f, 1.0f);
}

inline void textCentered(SDL_Renderer* r, float cx, float y, const std::string& s, SDL_Color c, float scale = 1.0f) {
    text(r, cx - textWidth(s, scale) * 0.5f, y, s, c, scale);
}

} // namespace fw::draw
