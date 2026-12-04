// screens/ThreadState.h - full-screen conversation (phones). Also exports the toolbar shared with the wide-layout reading pane.
#pragma once
#include "screens/ThreadView.h"

namespace om {

// Toolbar shared by ThreadState and the reading pane. Ids use kind K_TB.
namespace threadbar {
constexpr uint32_t K_TB = 120;
void draw(MailApp& app, Gui& gui, Rect bar, const ThreadSummary& s, bool showBack, bool showNav);
// Handles a toolbar click. `removed` runs after an action that takes the thread out of the current view; `nav(delta)` = newer/older.
bool handle(MailApp& app, const UiEvent& e, const ThreadSummary& s, const Id& currentLabel, std::function<void()> removed, std::function<void()> back,
            std::function<void(int)> nav);
}

class ThreadState : public fw::State {
public:
    ThreadState(MailApp& app, Id id, std::vector<Id> siblings);
    void onEnter() override;
    void render(SDL_Renderer*) override;
    void update(float dt) override;
    bool handleEvents(SDL_Event& e) override;
private:
    void advance(int preferred);              // after archive/delete: next conversation or back to the list
    void goTo(int delta);
    MailApp& m_app; Gui m_gui; ThreadView m_view; std::vector<Id> m_sib; float m_in = 0; Id m_label = sys::INBOX;
};

} // namespace om
