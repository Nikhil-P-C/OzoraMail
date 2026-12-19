// core/Watcher.h - the "watching for new mail" engine that runs with no UI. It is a second, tiny ImapBackend (Inbox only)
// built from the saved accounts. On Android the foreground service owns one, so mail is noticed after the app was swiped away.
// It remembers its Inbox watermark in a small state file so a restart never repeats or misses a notification.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "backend/ImapBackend.h"

namespace om {

class Watcher {
public:
    using Notify = std::function<void(const std::vector<Arrival>&)>;
    ~Watcher() { stop(); }
    // configPath: accounts.conf; statePath: watermark file. With `ignoreForeground` false (Android) nothing is announced while the
    // app is open and in the foreground, because the in-app banner covers that. Returns false when there is nothing to watch.
    bool start(const std::string& configPath, const std::string& statePath, Notify notify, const std::string& caFile = "", bool ignoreForeground = false);
    void stop();
    bool running() const { return (bool)m_be; }
private:
    std::unique_ptr<ImapBackend> m_be;
};

} // namespace om
