// core/Store.h - saves the mail accounts in the app's private folder (SDL_GetPrefPath: Android internal storage / desktop
// user data dir). NOTE: passwords are stored as plain text in that private file. Before shipping, move them to the Android
// Keystore (needs a small JNI bridge); the file is not readable by other apps on a non-rooted device.
#pragma once
#include "backend/ImapBackend.h"

namespace om::store {

bool load(MailConfig& cfg);            // false when nothing is saved yet
bool loadFrom(const std::string& path, MailConfig& cfg);   // same, from an explicit file (the Android background watcher has no SDL pref path)
bool save(const MailConfig& cfg);
void clear();
std::string slug(const std::string& name);   // "Studio Team" -> "studio-team" (scope id of a group mailbox)

} // namespace om::store
