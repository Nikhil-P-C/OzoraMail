#include "core/Store.h"
#include <SDL3/SDL.h>
#include <cstdlib>

namespace om::store {

static std::string path() {
    char* p = SDL_GetPrefPath("Ozora", "OzoraMail");
    std::string s = p ? std::string(p) + "accounts.conf" : "accounts.conf";
    if (p) SDL_free(p);
    return s;
}

std::string slug(const std::string& n) {
    std::string o; for (char c : lower(n)) o += (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : '-';
    return o.empty() ? "group" : o;
}

bool load(MailConfig& cfg) { return loadFrom(path(), cfg); }

bool loadFrom(const std::string& file, MailConfig& cfg) {
    size_t n = 0; char* data = (char*)SDL_LoadFile(file.c_str(), &n);
    if (!data) return false;
    const std::string text(data, n); SDL_free(data);
    cfg.boxes.clear();
    for (const std::string& line : split(text, '\n')) {
        const std::vector<std::string> f = split(line, '\t');
        if (f.empty()) continue;
        if (f[0] == "imap" && f.size() >= 3) { cfg.imapHost = f[1]; cfg.imapPort = std::atoi(f[2].c_str()); }
        else if (f[0] == "smtp" && f.size() >= 3) { cfg.smtpHost = f[1]; cfg.smtpPort = std::atoi(f[2].c_str()); }
        else if (f[0] == "name" && f.size() >= 2) cfg.displayName = f[1];
        else if (f[0] == "notify" && f.size() >= 2) cfg.notify = f[1] != "0";
        else if (f[0] == "box" && f.size() >= 5) cfg.boxes.push_back({f[1], f[2], f[3], f[4]});
    }
    return !cfg.boxes.empty();
}

bool save(const MailConfig& cfg) {
    std::string t = "imap\t" + cfg.imapHost + "\t" + std::to_string(cfg.imapPort) + "\nsmtp\t" + cfg.smtpHost + "\t" + std::to_string(cfg.smtpPort) + "\nname\t" + cfg.displayName + "\nnotify\t" + (cfg.notify ? "1" : "0") + "\n";
    for (const MailboxCfg& b : cfg.boxes) t += "box\t" + b.scope + "\t" + b.name + "\t" + b.email + "\t" + b.password + "\n";
    return SDL_SaveFile(path().c_str(), t.data(), t.size());
}

void clear() { SDL_RemovePath(path().c_str()); }

} // namespace om::store
