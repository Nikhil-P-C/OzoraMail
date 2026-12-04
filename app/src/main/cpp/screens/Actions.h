// screens/Actions.h - thread actions shared by the list, the reading view and search results.
#pragma once
#include "MailApp.h"
#include "screens/Overlays.h"

namespace om {

enum class Act { Archive, Trash, DeleteForever, MarkRead, MarkUnread, Star, Unstar, Snooze, MoveTo, Labels, Important, NotImportant, Mute, Unmute, Spam, NotSpam, MoveToInbox };

// Runs an action on the given threads (with confirm dialogs / pickers / Undo snackbar as needed).
// `done` is called once the action was actually applied (not when a dialog is cancelled) - hosts use it to close/advance.
void runAct(MailApp& app, Act a, const std::vector<Id>& ids, const Id& currentLabel, std::function<void()> done = {});

// Overflow ("more") menu content for one or many threads in a given folder.
void showOverflow(MailApp& app, const std::vector<ThreadSummary>& sel, const Id& currentLabel, float anchorRight, float anchorTop, std::function<void()> done,
                  std::function<void()> onSelectAll = {});

uint32_t swipeIconCode(SwipeAction a);
Act swipeToAct(SwipeAction a, const ThreadSummary& s);

} // namespace om
