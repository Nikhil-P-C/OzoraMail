// fw/assets/Assets.cpp
#include "fw/assets/Assets.h"
#include "fw/core/Log.h"

#if FW_WITH_IMAGE
  #include <SDL3_image/SDL_image.h>
#endif

namespace fw {

std::string Assets::resolve(const std::string& path) const {
    if (m_root.empty() || (!path.empty() && (path[0] == '/' || path[0] == '\\'))) return path;
    return m_root + path;
}

SDL_Texture* Assets::loadTexture(const std::string& name, const std::string& path) {
    if (!m_renderer) { FW_LOGE("assets: init(renderer) was not called"); return nullptr; }
    const std::string full = resolve(path);
#if FW_WITH_IMAGE
    SDL_Surface* surface = IMG_Load(full.c_str());
#else
    SDL_Surface* surface = SDL_LoadSurface(full.c_str());
#endif
    if (!surface) { FW_LOGE("assets: cannot load %s (%s)", full.c_str(), SDL_GetError()); return nullptr; }
    SDL_Texture* tex = SDL_CreateTextureFromSurface(m_renderer, surface);
    SDL_DestroySurface(surface);
    if (!tex) { FW_LOGE("assets: cannot upload %s (%s)", full.c_str(), SDL_GetError()); return nullptr; }
    SDL_SetTextureScaleMode(tex, m_scaleMode);
    adoptTexture(name, tex);
    return tex;
}

void Assets::adoptTexture(const std::string& name, SDL_Texture* tex) {
    auto it = m_textures.find(name);
    if (it != m_textures.end() && it->second != tex) SDL_DestroyTexture(it->second);
    m_textures[name] = tex;
}

SDL_Texture* Assets::texture(const std::string& name) const {
    auto it = m_textures.find(name);
    return it == m_textures.end() ? nullptr : it->second;
}

TTF_Font* Assets::font(const std::string& path, float ptSize) {
#if FW_WITH_TTF
    const std::string key = path + "@" + std::to_string((int)(ptSize * 100));
    auto it = m_fonts.find(key);
    if (it != m_fonts.end()) return it->second;
    TTF_Font* f = TTF_OpenFont(resolve(path).c_str(), ptSize);
    if (!f) { FW_LOGE("assets: cannot open font %s (%s)", path.c_str(), SDL_GetError()); return nullptr; }
    m_fonts[key] = f;
    return f;
#else
    (void)path; (void)ptSize;
    return nullptr;
#endif
}

void Assets::clear() {
    for (auto& kv : m_textures) if (kv.second) SDL_DestroyTexture(kv.second);
    m_textures.clear();
#if FW_WITH_TTF
    for (auto& kv : m_fonts) if (kv.second) TTF_CloseFont(kv.second);
#endif
    m_fonts.clear();
}

} // namespace fw
