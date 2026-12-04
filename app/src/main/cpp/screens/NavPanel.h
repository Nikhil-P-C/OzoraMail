// screens/NavPanel.h - the navigation drawer content (account header, inbox + categories, system labels, user labels,
// settings). Used by DrawerOverlay (slide-over on phones/tablets) and drawn permanently by InboxState on wide screens.
#pragma once
#include "MailApp.h"
#include "fw/input/Pointer.h"

namespace om {

struct NavTarget { Id label; int category = -1; bool settings = false, help = false, createLabel = false, manageLabel = false; std::string labelName; };

class NavPanel {
public:
    explicit NavPanel(MailApp& app) : m_app(app) {}
    // draws into `area` (absolute dp) and registers regions on `gui`; returns false if nothing selected yet
    void draw(Gui& gui, Rect area, const Id& currentLabel, int currentCategory);
    bool resolve(const UiEvent& e, NavTarget& out) const;   // click on a nav row?
    ScrollView scroll;
    static constexpr uint32_t K_ROW = 70;
private:
    MailApp& m_app;
    std::vector<NavTarget> m_rows;
};

// slide-over drawer
class DrawerOverlay : public fw::State {
public:
    DrawerOverlay(MailApp& app, Id label, int category, std::function<void(const NavTarget&)> onPick);
    void render(SDL_Renderer*) override;
    void update(float dt) override;
    bool handleEvents(SDL_Event& e) override;
private:
    MailApp& m_app; Gui m_gui; NavPanel m_nav; Id m_label; int m_cat;
    std::function<void(const NavTarget&)> m_pick;
    float m_t = 0; bool m_closing = false, m_done = false;
};

} // namespace om
