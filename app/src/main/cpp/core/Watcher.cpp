#include "core/Watcher.h"
#include "core/Store.h"
#include "platform/Notify.h"

namespace om {

bool Watcher::start(const std::string& configPath, const std::string& statePath, Notify notify, const std::string& caFile, bool ignoreForeground) {
    stop();
    MailConfig cfg;
    if (!store::loadFrom(configPath, cfg) || !cfg.notify) return false;
    cfg.watchOnly = true; cfg.watchState = statePath; cfg.maxPerFolder = 40; cfg.pollSeconds = 15;   // a little slower than the app: this one runs with the screen off
    cfg.caFile = caFile;
    m_be = std::make_unique<ImapBackend>(cfg);
    m_be->setArrivalHook([notify, ignoreForeground](const std::vector<Arrival>& a) {
        if (ignoreForeground || !platform::inForeground()) notify(a);
        return true;                                                                  // never queue: there is no banner here
    });
    return true;
}

void Watcher::stop() { m_be.reset(); }

} // namespace om
