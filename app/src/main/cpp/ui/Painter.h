// ui/Painter.h - the only drawing layer. Everything is in dp (density-independent pixels); the renderer runs at native
// pixel size and the Painter multiplies by scale().
//
// It draws exactly what the Ozora menu look needs and nothing more: flat rectangles, 1 px outlines, gradient fades,
// diamonds, one cached radial-glow texture, and TTF text (cached per string). No rounded corners, shadows or icon font.
#pragma once
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <string>
#include <unordered_map>
#include <vector>
#include "core/Util.h"
#include "fw/assets/Assets.h"

namespace om {

enum class Face { Pixel, Body, Emoji };
struct Font { Face face; float size; };      // size in dp

namespace font {
inline constexpr Font tiny{Face::Pixel, 11}, small{Face::Pixel, 13}, label{Face::Pixel, 14}, row{Face::Pixel, 16},
    title{Face::Pixel, 22}, huge{Face::Pixel, 32}, text{Face::Body, 14}, textS{Face::Body, 13};
}

class Painter {
public:
    explicit Painter(fw::Assets& assets) : m_assets(assets) {}
    ~Painter();

    void  beginFrame(SDL_Renderer* r, float pxPerDp, int pixelW, int pixelH);   // once per frame, before any state renders
    float scale() const { return m_scale; }
    Rect  screen() const { return Rect{0, 0, m_pw / m_scale, m_ph / m_scale}; }
    SDL_Renderer* renderer() const { return m_r; }

    // coordinate system / state stacks
    void  push(float dx, float dy) { m_ox += dx; m_oy += dy; m_offsets.push_back({dx, dy}); }
    void  pop() { if (m_offsets.empty()) return; m_ox -= m_offsets.back().x; m_oy -= m_offsets.back().y; m_offsets.pop_back(); }
    float originX() const { return m_ox; }
    float originY() const { return m_oy; }
    void  pushClip(Rect r);
    void  popClip();
    Rect  currentClip() const { return m_clips.empty() ? screen() : m_clips.back(); }   // absolute dp
    void  pushAlpha(float a) { m_alphas.push_back(m_alpha); m_alpha *= a; }
    void  popAlpha() { if (!m_alphas.empty()) { m_alpha = m_alphas.back(); m_alphas.pop_back(); } }
    Rect  toAbs(Rect r) const { r.x += m_ox; r.y += m_oy; return r; }

    // shapes
    void fillRect(Rect r, Color c);
    void strokeRect(Rect r, Color c, float thick = 1.0f);
    void hfade(Rect r, Color left, Color right);                  // horizontal gradient
    void vfade(Rect r, Color top, Color bottom);                  // vertical gradient
    void line(float x1, float y1, float x2, float y2, float thick, Color c);
    void diamond(float cx, float cy, float half, Color c, bool filled = true);
    void glow(Rect box, Color core, float alpha);                 // radial gradient: `alpha` at the centre, 0 at the edge of the (elliptical) box

    // text (y = top of the line box)
    float lineHeight(Font f);
    float textWidth(const std::string& s, Font f);
    float text(float x, float y, const std::string& s, Font f, Color c, float maxW = 0);        // returns drawn width; maxW>0 ellipsizes
    float textRight(float xRight, float y, const std::string& s, Font f, Color c, float maxW = 0);
    float textCenter(float cx, float y, const std::string& s, Font f, Color c, float maxW = 0);
    // letter-spaced text, the menu look. `em` = extra space between glyphs as a fraction of the font size.
    float spacedWidth(const std::string& s, Font f, float em);
    float spaced(float x, float y, const std::string& s, Font f, Color c, float em);
    float spacedCenter(float cx, float y, const std::string& s, Font f, Color c, float em);
    // text with the menu's hard drop shadow (2,3 px, black 75%)
    float shadowText(float x, float y, const std::string& s, Font f, Color c, float maxW = 0);
    float shadowSpaced(float x, float y, const std::string& s, Font f, Color c, float em);

    std::vector<std::string> wrap(const std::string& s, Font f, float maxW, int maxLines = 0);   // '\n' respected
    std::string ellipsize(const std::string& s, Font f, float maxW);
    size_t fitBytes(const char* s, size_t len, Font f, float maxW);                              // how many bytes of s fit in maxW
    size_t caretIndexAt(const std::string& s, Font f, float xOffset);                            // byte index nearest to x

private:
    struct TexEntry { SDL_Texture* tex = nullptr; int w = 0, h = 0; uint64_t used = 0; };
    TTF_Font* fontFor(Font f);
    std::string fontKey(Font f) const;
    TexEntry* textTexture(const std::string& s, Font f);
    bool emojiShaping();                                          // true when the text stack joins flags / ZWJ sequences (HarfBuzz present)
    std::string emojiRun(const std::string& run);                 // run as the font can draw it (drops tones / joiners when it cannot shape)
    int m_shaping = -1;
    SDL_Texture* glowTexture();
    void applyClip();
    void quad(const SDL_FPoint& a, const SDL_FPoint& b, const SDL_FPoint& c, const SDL_FPoint& d, SDL_FColor ca, SDL_FColor cb, SDL_FColor cc, SDL_FColor cd);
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
    std::unordered_map<TTF_Font*, bool> m_prepared;
    SDL_Texture* m_glow = nullptr;
};

} // namespace om
