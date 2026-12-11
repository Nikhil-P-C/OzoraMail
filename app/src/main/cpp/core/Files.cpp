#include "core/Files.h"
#include <SDL3/SDL.h>

namespace om::files {

static std::string clean(const std::string& n) {
    std::string o;
    for (char c : n) o += (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || (unsigned char)c < 32) ? '_' : c;
    while (!o.empty() && (o[0] == '.' || o[0] == ' ')) o.erase(0, 1);
    if (o.size() > 120) o = o.substr(o.size() - 120);
    return o.empty() ? "attachment" : o;
}

bool saveDownload(const std::string& name, const std::string& data, std::string& out) {
    std::string dir;
#if defined(SDL_PLATFORM_ANDROID)
    if (const char* p = SDL_GetAndroidExternalStoragePath()) dir = std::string(p) + "/Download/";
#else
    if (const char* p = SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS)) dir = p;
#endif
    if (dir.empty()) { char* pp = SDL_GetPrefPath("Ozora", "OzoraMail"); if (pp) { dir = std::string(pp) + "Downloads/"; SDL_free(pp); } }
    if (dir.empty()) { out = "NO PLACE TO SAVE FILES"; return false; }
    if (dir.back() != '/' && dir.back() != '\\') dir += '/';
    SDL_CreateDirectory(dir.c_str());
    const std::string base = clean(name); const size_t dot = base.rfind('.');
    const std::string stem = dot == std::string::npos || dot == 0 ? base : base.substr(0, dot), ext = dot == std::string::npos || dot == 0 ? "" : base.substr(dot);
    std::string path = dir + base;
    for (int i = 1; i < 500 && SDL_GetPathInfo(path.c_str(), nullptr); ++i) path = dir + stem + " (" + std::to_string(i) + ")" + ext;
    if (!SDL_SaveFile(path.c_str(), data.data(), data.size())) { out = std::string("SAVE FAILED: ") + SDL_GetError(); return false; }
    out = path; return true;
}

} // namespace om::files
