// screens/MailboxState.h - the home screen: pick a mailbox (PERSONAL or a GROUP), pick a folder (INBOX / ARCHIVE / SPAM),
// work through the list, compose. Laid out like the studio site's menu: centred title, glowing active entry, bordered cards.
#pragma once
#include "screens/Screen.h"

namespace om {

class MailboxState : public Screen {
public:
    explicit MailboxState(MailApp& a);

protected:
    bool handle(SDL_Event& e) override;
    void tick(float dt) override;
    void draw(Painter& p) override;

private:
    void reload();
    int  scopeIndex() const;
    void setScope(int index);
    void setFolder(Folder f);
    void open(int row);
    void act(int which, int row);              // which: 0 = first row action, 1 = second (labels depend on the folder)
    void step(int dir);                        // move the keyboard focus
    void drawRow(Painter& p, Rect r, int i);

    std::vector<ThreadSummary> m_rows;
    std::vector<Group> m_groups;
    uint64_t m_rev = 0;
    ScrollView m_scroll;
    int  m_focus = 0, m_longRow = -1;
    bool m_kb = false;                         // keyboard/gamepad drove the last input: show the focus highlight
    bool m_pull = false; float m_pullY0 = 0;   // pull down from the top of the list to refresh
    Id   m_armed; float m_armLeft = 0;         // "DELETE" in Spam needs a second press
    float m_listTop = 0;
};

} // namespace om
