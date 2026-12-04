// core/Prefs.h - user settings, persisted as key=value lines in the platform pref directory.
#pragma once
#include <string>

namespace om {

enum class SwipeAction { Archive = 0, Delete, MarkRead, Snooze, None };
enum class ThemeMode { System = 0, Light, Dark };

struct Prefs {
    int themeMode = (int)ThemeMode::System;
    int density = 0;                    // 0 = default (avatar + 3 lines), 1 = compact
    int swipeRight = (int)SwipeAction::Archive, swipeLeft = (int)SwipeAction::Delete;
    int replyDefault = 0;               // 0 = Reply, 1 = Reply all
    int autoAdvance = 2;                // 0 = newer, 1 = older, 2 = back to list
    int inboxType = 0;                  // 0 default, 1 important first, 2 unread first, 3 starred first
    int undoSeconds = 5;
    bool conversationView = true, smartReply = true, categoryTabs = true, senderAvatars = true;
    bool confirmDelete = false, confirmArchive = false, confirmSend = false;
    bool notifications = true, notifySound = true;
    bool catSocial = true, catPromotions = true, catUpdates = true, catForums = false;
    bool signatureOn = true;
    std::string signature = "Aria Vale\nMoonlit Studio";
    bool vacationOn = false;
    std::string vacationSubject = "Out of office", vacationBody = "Thanks for your message. I'm away and will reply when I'm back.";
    int vacationFirst = 0, vacationLast = 0;   // epoch seconds, 0 = unset

    void load();
    void save() const;
    static std::string path();
};

const char* swipeName(int a);

} // namespace om
