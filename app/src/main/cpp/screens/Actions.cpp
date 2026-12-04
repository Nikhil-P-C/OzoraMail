#include "screens/Actions.h"

namespace om {

static std::string convo(size_t n) { return n == 1 ? "Conversation" : std::to_string(n) + " conversations"; }

void runAct(MailApp& app, Act a, const std::vector<Id>& ids, const Id& cur, std::function<void()> done) {
    if (ids.empty()) return;
    const size_t n = ids.size();
    auto finish = [done] { if (done) done(); };
    auto doIt = [&app, a, ids, cur, n, finish]() {
        switch (a) {
            case Act::Archive: app.act(ids, convo(n) + " archived", [&](MailBackend& b) { b.archive(ids); }); finish(); break;
            case Act::Trash: app.act(ids, convo(n) + " moved to Trash", [&](MailBackend& b) { b.trash(ids); }); finish(); break;
            case Act::DeleteForever: app.backend->deleteForever(ids); app.snack(convo(n) + " deleted forever"); finish(); break;
            case Act::MarkRead: app.act(ids, "Marked as read", [&](MailBackend& b) { b.setRead(ids, true); }); break;
            case Act::MarkUnread: app.act(ids, "Marked as unread", [&](MailBackend& b) { b.setRead(ids, false); }); finish(); break;
            case Act::Star: app.backend->setStarred(ids, true); break;
            case Act::Unstar: app.backend->setStarred(ids, false); break;
            case Act::Important: app.backend->setImportant(ids, true); app.snack("Marked as important"); break;
            case Act::NotImportant: app.backend->setImportant(ids, false); app.snack("Marked as not important"); break;
            case Act::Mute: app.act(ids, convo(n) + " muted", [&](MailBackend& b) { b.setMuted(ids, true); }); finish(); break;
            case Act::Unmute: app.act(ids, "Unmuted", [&](MailBackend& b) { b.setMuted(ids, false); }); break;
            case Act::Spam: app.act(ids, convo(n) + " reported as spam", [&](MailBackend& b) { b.markSpam(ids); }); finish(); break;
            case Act::NotSpam: app.act(ids, "Moved to Inbox", [&](MailBackend& b) { b.notSpam(ids); }); finish(); break;
            case Act::MoveToInbox: app.act(ids, "Moved to Inbox", [&](MailBackend& b) { b.moveToInbox(ids); }); finish(); break;
            case Act::Snooze: showSnoozeMenu(app, ids, finish); break;
            case Act::MoveTo: showMovePicker(app, ids, finish); break;
            case Act::Labels: showLabelPicker(app, ids, nullptr); break;
        }
        (void)cur;
    };
    auto confirm = [&app, doIt](const std::string& title, const std::string& msg, const std::string& pos, bool danger) {
        app.showModal(std::make_unique<AlertModal>(app, title, msg, pos, doIt, "Cancel", danger));
    };
    if (a == Act::DeleteForever) { confirm("Delete forever?", n == 1 ? "This conversation will be permanently deleted." : std::to_string(n) + " conversations will be permanently deleted.", "Delete forever", true); return; }
    if (a == Act::Trash && app.prefs.confirmDelete) { confirm("Delete conversation?", "This conversation will be moved to Trash.", "Delete", true); return; }
    if (a == Act::Archive && app.prefs.confirmArchive) { confirm("Archive conversation?", "It will be removed from your inbox.", "Archive", false); return; }
    doIt();
}

void showOverflow(MailApp& app, const std::vector<ThreadSummary>& sel, const Id& cur, float ar, float at, std::function<void()> done, std::function<void()> onSelectAll) {
    if (sel.empty()) return;
    std::vector<Id> ids; bool allImportant = true, allMuted = true, inSpam = cur == sys::SPAM, inTrash = cur == sys::TRASH;
    for (auto& s : sel) { ids.push_back(s.id); allImportant &= s.important; allMuted &= s.muted; }
    std::vector<MenuItem> items; std::vector<Act> acts;
    auto add = [&](uint32_t ic, const char* label, Act a) { MenuItem it; it.icon = ic; it.label = label; items.push_back(it); acts.push_back(a); };
    if (inTrash) add(icon::to_inbox, "Move to Inbox", Act::MoveToInbox);
    add(icon::move, "Move to", Act::MoveTo);
    add(icon::snooze, "Snooze", Act::Snooze);
    add(icon::label_outline, "Change labels", Act::Labels);
    add(allImportant ? icon::important_outline : icon::important, allImportant ? "Mark not important" : "Mark important", allImportant ? Act::NotImportant : Act::Important);
    add(icon::notif_off, allMuted ? "Unmute" : "Mute", allMuted ? Act::Unmute : Act::Mute);
    add(icon::report, inSpam ? "Not spam" : "Report spam", inSpam ? Act::NotSpam : Act::Spam);
    if (inTrash || inSpam) add(icon::delete_forever, "Delete forever", Act::DeleteForever);
    if (onSelectAll) { MenuItem it; it.icon = icon::select_all; it.label = "Select all"; items.push_back(it); acts.push_back(Act::MoveTo); }
    const int selectAllIndex = onSelectAll ? (int)items.size() - 1 : -1;
    auto m = std::make_unique<MenuModal>(app, items, [&app, ids, acts, cur, done, onSelectAll, selectAllIndex](int i) {
        if (i == selectAllIndex) { onSelectAll(); return; }
        runAct(app, acts[i], ids, cur, done);
    });
    m->anchor(ar, at);
    app.showModal(std::move(m));
}

Act swipeToAct(SwipeAction a, const ThreadSummary& s) {
    switch (a) { case SwipeAction::Archive: return Act::Archive; case SwipeAction::Delete: return Act::Trash; case SwipeAction::MarkRead: return s.unread ? Act::MarkRead : Act::MarkUnread;
                 case SwipeAction::Snooze: return Act::Snooze; default: return Act::Archive; }
}

uint32_t swipeIconCode(SwipeAction a) {
    switch (a) { case SwipeAction::Archive: return icon::archive; case SwipeAction::Delete: return icon::trash; case SwipeAction::MarkRead: return icon::mark_read; case SwipeAction::Snooze: return icon::snooze; default: return 0; }
}

} // namespace om
