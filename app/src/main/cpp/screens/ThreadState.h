// screens/ThreadState.h - read one conversation: subject, messages as bordered panels, and the actions
// (REPLY, ARCHIVE / INBOX, SPAM / NOT SPAM).
#pragma once
#include "screens/Screen.h"

namespace om {

class ThreadState : public Screen {
public:
    ThreadState(MailApp& a, Id threadId, Folder from);

protected:
    bool handle(SDL_Event& e) override;
    void tick(float dt) override;
    void draw(Painter& p) override;

private:
    void load();
    void run(int action);                     // 0 reply, 1 first folder action, 2 second folder action

    Id m_id; Folder m_from;
    Thread m_thread; bool m_ok = false;
    uint64_t m_rev = 0;
    void save(int msg, int att);
    std::vector<std::vector<std::string>> m_wrap;   // wrapped body lines per message, rebuilt only when the data or width changes
    float m_wrapW = 0;
    ScrollView m_scroll;
    bool m_placed = false;                    // scrolled to the newest message once
    float m_lastTop = 0, m_armLeft = 0;       // DELETE (Spam) needs a second press
};

} // namespace om
