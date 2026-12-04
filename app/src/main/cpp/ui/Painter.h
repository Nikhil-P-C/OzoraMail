// ui/Painter.h - all drawing in dp (density-independent pixels). Anti-aliased rounded rectangles and shadows come from
// cached 9-slice textures, text from a TTF texture cache, icons from the Material Icons font.
//
// The renderer runs at native pixel size (no logical presentation); the Painter multiplies every dp coordinate by
// scale() (pixels per dp), so text and shapes are crisp on any phone or monitor.
#pragma once
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <string>
#include <unordered_map>
#include <vector>
#include "core/Util.h"
#include "fw/assets/Assets.h"

namespace om {

enum class Face { Regular, Medium, SemiBold, Icons };
struct Font { Face face; float size; };      // size in dp

namespace font {
inline constexpr Font caption{Face::Regular, 12}, captionM{Face::Medium, 12}, body{Face::Regular, 14}, bodyM{Face::Medium, 14},
    bodyL{Face::Regular, 16}, title{Face::Medium, 16}, titleL{Face::Regular, 22}, headline{Face::Regular, 28}, label{Face::Medium, 13},
    semi{Face::SemiBold, 14}, tiny{Face::Medium, 11};
}

class Painter {
public:
    explicit Painter(fw::Assets& assets) : m_assets(assets) {}
    ~Painter();

    // once per frame, before any state renders
    void beginFrame(SDL_Renderer* r, float pxPerDp, int pixelW, int pixelH);
    float scale() const { return m_scale; }
    Rect  screen() const { return Rect{0, 0, m_pw / m_scale, m_ph / m_scale}; }
    SDL_Renderer* renderer() const { return m_r; }

    // coordinate system / state stacks
    void push(float dx, float dy) { m_ox += dx; m_oy += dy; m_offsets.push_back({dx, dy}); }
    void pop() { if (m_offsets.empty()) return; m_ox -= m_offsets.back().x; m_oy -= m_offsets.back().y; m_offsets.pop_back(); }
    float originX() const { return m_ox; }
    float originY() const { return m_oy; }
    void pushClip(Rect r);                 // r in the current (offset) coordinate system
    void popClip();
    Rect currentClip() const;              // absolute dp rect (screen if none)
    void pushAlpha(float a) { m_alphas.push_back(m_alpha); m_alpha *= a; }
    void popAlpha() { if (!m_alphas.empty()) { m_alpha = m_alphas.back(); m_alphas.pop_back(); } }
    Rect toAbs(Rect r) const { r.x += m_ox; r.y += m_oy; return r; }

    // shapes
    void fillRect(Rect r, Color c);
    void fillRR(Rect r, float radius, Color c);
    void strokeRR(Rect r, float radius, float thick, Color stroke, Color behind);
    void circle(float cx, float cy, float radius, Color c) { fillRR(Rect{cx - radius, cy - radius, radius * 2, radius * 2}, radius, c); }
    void shadow(Rect r, float radius, float elevation, bool dark);
    void line(float x1, float y1, float x2, float y2, float thick, Color c);
    void arc(float cx, float cy, float radius, float thick, float a0, float a1, Color c);   // radians, clockwise from +x
    void triangle(float x1, float y1, float x2, float y2, float x3, float y3, Color c);

    // text (y = top of the line box)
    float lineHeight(Font f);
    float textWidth(const std::string& s, Font f);
    float text(float x, float y, const std::string& s, Font f, Color c, float maxW = 0);        // returns drawn width; maxW>0 ellipsizes
    float textRight(float xRight, float y, const std::string& s, Font f, Color c, float maxW = 0);
    float textCenter(float cx, float y, const std::string& s, Font f, Color c, float maxW = 0);
    std::vector<std::string> wrap(const std::string& s, Font f, float maxW, int maxLines = 0);   // '\n' respected
    std::string ellipsize(const std::string& s, Font f, float maxW);
    size_t fitBytes(const char* s, size_t len, Font f, float maxW);                              // how many bytes of s fit in maxW
    size_t caretIndexAt(const std::string& s, Font f, float xOffset);                            // byte index nearest to x
    void icon(uint32_t codepoint, float cx, float cy, float size, Color c);                      // centred on (cx,cy)

private:
    struct TexEntry { SDL_Texture* tex = nullptr; int w = 0, h = 0; uint64_t used = 0; };
    TTF_Font* fontFor(Font f);
    std::string fontKey(Font f) const;
    TexEntry* textTexture(const std::string& s, Font f);
    SDL_Texture* rrTexture(int radiusPx);
    SDL_Texture* shadowTexture(int radiusPx, int blurPx);
    void drawNine(SDL_Texture* tex, int texSize, int corner, float x, float y, float w, float h, Color c);
    void applyClip();
    Color col(Color c) const { return m_alpha >= 0.999f ? c : scaleAlpha(c, m_alpha); }
    void trimTextCache();

    fw::Assets& m_assets;
    SDL_Renderer* m_r = nullptr;
    float m_scale = 1, m_ox = 0, m_oy = 0, m_alpha = 1;
    int m_pw = 0, m_ph = 0;
    uint64_t m_frame = 0;
    struct Off { float x, y; };
    std::vector<Off> m_offsets;
    std::vector<Rect> m_clips;
    std::vector<float> m_alphas;
    std::unordered_map<std::string, TexEntry> m_text;
    std::unordered_map<std::string, int> m_widths;
    std::unordered_map<int, SDL_Texture*> m_rr;
    std::unordered_map<int, SDL_Texture*> m_shadow;
    std::unordered_map<TTF_Font*, bool> m_prepared;
};

} // namespace om
