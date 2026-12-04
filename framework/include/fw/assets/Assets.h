// fw/assets/Assets.h - name-keyed cache for textures and fonts.
//
//   assets.setRoot("assets/");                       // optional prefix for every relative path
//   SDL_Texture* t = assets.loadTexture("hero", "sprites/hero.png");   // load once, cached under "hero"
//   SDL_Texture* t2 = assets.texture("hero");        // later lookups by name (nullptr if unknown)
//   TTF_Font* f = assets.font("fonts/ui.ttf", 28);   // cached per (path,size)
//
// Textures are created with nearest-neighbour scaling by default (pixel art). The cache owns everything it returns:
// never SDL_DestroyTexture / TTF_CloseFont a pointer you got from here; call clear() (or let App destroy it).
//
// Built without SDL3_image / SDL3_ttf (FW_WITH_IMAGE / FW_WITH_TTF = 0) image loading falls back to SDL's own
// SDL_LoadSurface (PNG/BMP) and font() returns nullptr.
#pragma once
#include <SDL3/SDL.h>
#include <string>
#include <unordered_map>

#ifndef FW_WITH_TTF
#define FW_WITH_TTF 1
#endif
#ifndef FW_WITH_IMAGE
#define FW_WITH_IMAGE 1
#endif

#if FW_WITH_TTF
  #include <SDL3_ttf/SDL_ttf.h>
#else
  struct TTF_Font;
#endif

namespace fw {

class Assets {
public:
    ~Assets() { clear(); }

    void init(SDL_Renderer* renderer) { m_renderer = renderer; }
    void setRoot(std::string root) { m_root = std::move(root); }
    void setScaleMode(SDL_ScaleMode mode) { m_scaleMode = mode; }

    // Loads `path` (relative to the root) and stores it as `name`. Returns the texture or nullptr on failure.
    // Loading the same name again replaces (and destroys) the old texture.
    SDL_Texture* loadTexture(const std::string& name, const std::string& path);
    SDL_Texture* texture(const std::string& name) const;
    bool hasTexture(const std::string& name) const { return m_textures.count(name) != 0; }
    // Takes ownership of a texture you created yourself (render targets, procedural art).
    void adoptTexture(const std::string& name, SDL_Texture* tex);

    TTF_Font* font(const std::string& path, float ptSize);

    void clear();

private:
    std::string resolve(const std::string& path) const;

    SDL_Renderer* m_renderer = nullptr;
    std::string   m_root;
    SDL_ScaleMode m_scaleMode = SDL_SCALEMODE_NEAREST;
    std::unordered_map<std::string, SDL_Texture*> m_textures;
    std::unordered_map<std::string, TTF_Font*>    m_fonts;
};

} // namespace fw
