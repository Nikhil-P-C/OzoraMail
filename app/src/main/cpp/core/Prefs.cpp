#include "core/Prefs.h"
#include <SDL3/SDL.h>
#include <cstdlib>
#include "core/Util.h"

namespace om {

const char* swipeName(int a) {
    switch ((SwipeAction)a) { case SwipeAction::Archive: return "Archive"; case SwipeAction::Delete: return "Delete"; case SwipeAction::MarkRead: return "Mark as read/unread";
                              case SwipeAction::Snooze: return "Snooze"; default: return "None"; }
}

std::string Prefs::path() {
    char* p = SDL_GetPrefPath("Ozora", "OzoraMail");
    std::string s = p ? std::string(p) + "settings.cfg" : "";
    if (p) SDL_free(p);
    return s;
}

static std::string esc(const std::string& s) { std::string o; for (char c : s) { if (c == '\n') o += "\\n"; else if (c == '\\') o += "\\\\"; else o += c; } return o; }
static std::string unesc(const std::string& s) {
    std::string o; for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '\\' && i + 1 < s.size()) { ++i; o += s[i] == 'n' ? '\n' : s[i]; } else o += s[i]; }
    return o;
}

void Prefs::load() {
    const std::string f = path(); if (f.empty()) return;
    size_t n = 0; char* data = (char*)SDL_LoadFile(f.c_str(), &n); if (!data) return;
    std::string text(data, n); SDL_free(data);
    for (const std::string& line : split(text, '\n')) {
        size_t eq = line.find('='); if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq), v = unesc(line.substr(eq + 1)); const int iv = std::atoi(v.c_str());
#define I(name) if (k == #name) { name = iv; continue; }
#define B(name) if (k == #name) { name = iv != 0; continue; }
#define S(name) if (k == #name) { name = v; continue; }
        I(themeMode) I(density) I(swipeRight) I(swipeLeft) I(replyDefault) I(autoAdvance) I(inboxType) I(undoSeconds) I(vacationFirst) I(vacationLast)
        B(conversationView) B(smartReply) B(categoryTabs) B(senderAvatars) B(confirmDelete) B(confirmArchive) B(confirmSend) B(notifications) B(notifySound)
        B(catSocial) B(catPromotions) B(catUpdates) B(catForums) B(signatureOn) B(vacationOn)
        S(signature) S(vacationSubject) S(vacationBody)
#undef I
#undef B
#undef S
    }
}

void Prefs::save() const {
    const std::string f = path(); if (f.empty()) return;
    std::string o;
#define I(name) o += std::string(#name) + "=" + std::to_string(name) + "\n";
#define B(name) o += std::string(#name) + "=" + (name ? "1" : "0") + "\n";
#define S(name) o += std::string(#name) + "=" + esc(name) + "\n";
    I(themeMode) I(density) I(swipeRight) I(swipeLeft) I(replyDefault) I(autoAdvance) I(inboxType) I(undoSeconds) I(vacationFirst) I(vacationLast)
    B(conversationView) B(smartReply) B(categoryTabs) B(senderAvatars) B(confirmDelete) B(confirmArchive) B(confirmSend) B(notifications) B(notifySound)
    B(catSocial) B(catPromotions) B(catUpdates) B(catForums) B(signatureOn) B(vacationOn)
    S(signature) S(vacationSubject) S(vacationBody)
#undef I
#undef B
#undef S
    SDL_SaveFile(f.c_str(), o.data(), o.size());
}

} // namespace om
