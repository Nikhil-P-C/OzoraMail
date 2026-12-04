// screens/InboxState.h - the root screen: mailbox list + (on wide screens) permanent drawer and reading pane.
#pragma once
#include <set>
#include "screens/NavPanel.h"
#include "screens/ThreadState.h"

namespace om {

class InboxState : public fw::State {
public:
    explicit InboxState(MailApp& app);
    void render(SDL_Renderer*) override;
    void update(float dt) override;
    bool handleEvents(SDL_Event& e) override;

    void setMailbox(const Id& label, int category);

private:
    enum : uint32_t { K_THREAD = 10, K_AVATAR, K_STAR, K_TAB, K_SEL, K_SEARCH, K_MENU, K_ACCT, K_FAB, K_BANNER, K_EDGE, K_PANECLOSE, K_LIST };

    void reload();
    float rowHeight() const { return m_app.prefs.density == 1 ? 56.0f : 80.0f; }
    void drawRow(int i, float y, float w);
    void drawTopBar(Rect r, bool showMenu);
    void drawTabs(Rect r);
    void drawEmpty(Rect area);
    void openRow(int i);
    void toggleSelect(int i);
    std::vector<ThreadSummary> selected() const;
    std::vector<Id> selectedIds() const;
    void clearSelection() { m_sel.clear(); }
    void openDrawer();
    void handleNav(const NavTarget& t);
    void performSwipe(int i, int dir);
    int  prefsHash() const;
    std::vector<Id> listIds() const { std::vector<Id> v; for (auto& t : m_threads) v.push_back(t.id); return v; }

    MailApp& m_app; Gui m_gui; NavPanel m_nav; ThreadView m_view; ScrollView m_scroll;
    Id m_label = sys::INBOX; int m_cat = 0;
    std::vector<ThreadSummary> m_threads; uint64_t m_rev = 0; int m_prefsHash = 0;
    std::set<Id> m_sel; int m_cursor = -1;
    float m_fab = 1, m_lastOffset = 0, m_pullMax = 0; bool m_wasDragging = false, m_drawerOpening = false;
    float m_edgeX0 = 0;
    // layout from the last render
    Rect m_listRect{}, m_paneRect{};
};

} // namespace om
