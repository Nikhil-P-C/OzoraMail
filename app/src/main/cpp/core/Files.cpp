#include "core/Files.h"
#include <SDL3/SDL.h>
#include <vector>

namespace om::files {

static std::string clean(const std::string& n) {
    std::string o;
    for (char c : n) o += (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || (unsigned char)c < 32) ? '_' : c;
    while (!o.empty() && (o[0] == '.' || o[0] == ' ')) o.erase(0, 1);
    if (o.size() > 120) o = o.substr(o.size() - 120);
    return o.empty() ? "attachment" : o;
}

bool saveDownload(const std::string& name, const std::string& data, std::string& out) {
    // Folders to try, best first. A file written to the first one that works is the answer.
    std::vector<std::string> dirs;
#if defined(SDL_PLATFORM_ANDROID)
    // Android/data/<pkg> is hidden from file managers on Android 11+, but Android/media/<pkg> is the app's own folder that the
    // user (and the Files app) can open, and it needs no permission. SDL only tells us the Android/data path, so derive it.
    if (const char* p = SDL_GetAndroidExternalStoragePath()) {
        const std::string ext = p; const size_t k = ext.find("/Android/data/");
        if (k != std::string::npos) {
            const std::string rest = ext.substr(k + 14); const std::string pkg = rest.substr(0, rest.find('/'));
            dirs.push_back(ext.substr(0, k) + "/Android/media/" + pkg + "/Download/");
        }
        dirs.push_back(ext + "/Download/");                                  // fallback: still ours, but hard to reach
    }
#else
    if (const char* p = SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS)) dirs.push_back(p);
#endif
    if (char* pp = SDL_GetPrefPath("Ozora", "OzoraMail")) { dirs.push_back(std::string(pp) + "Downloads/"); SDL_free(pp); }
    if (dirs.empty()) { out = "NO PLACE TO SAVE FILES"; return false; }

    const std::string base = clean(name); const size_t dot = base.rfind('.');
    const std::string stem = dot == std::string::npos || dot == 0 ? base : base.substr(0, dot), ext = dot == std::string::npos || dot == 0 ? "" : base.substr(dot);
    std::string lastErr;
    for (std::string dir : dirs) {
        if (dir.back() != '/' && dir.back() != '\\') dir += '/';
        SDL_CreateDirectory(dir.c_str());
        std::string path = dir + base;
        for (int i = 1; i < 500 && SDL_GetPathInfo(path.c_str(), nullptr); ++i) path = dir + stem + " (" + std::to_string(i) + ")" + ext;
        if (SDL_SaveFile(path.c_str(), data.data(), data.size())) { out = path; return true; }
        lastErr = SDL_GetError();
    }
    out = "SAVE FAILED: " + lastErr; return false;
}

} // namespace om::files
