// platform/Notify.h - the few things that need the operating system: whether the app is in the foreground, the Android
// background service that watches for new mail, and the phone's own emoji renderer. On desktop these are no-ops (the in-app
// banner is the notification there, and emoji come from the bundled font).
#pragma once
#include <SDL3/SDL.h>
#include <string>
#include <vector>
#include "backend/MailBackend.h"

namespace om::platform {

void init();                                       // once at start: tracks background / foreground through an SDL event watch
bool inForeground();                               // safe from any thread
bool hasBackgroundWatcher();                       // true where a service watches for mail while the app is closed (Android)
void requestNotificationPermission();              // Android 13+: asks once; no-op elsewhere
void setBackgroundService(bool on);                // Android: start / stop the foreground service that owns the watcher
// Colour emoji drawn by the operating system (Android Canvas + the system emoji font, which knows every flag and family).
// Returns an ARGB surface of `px` pixels height or nullptr when unavailable (the bundled font is used instead).
SDL_Surface* renderEmoji(const std::string& utf8, int px);

} // namespace om::platform
