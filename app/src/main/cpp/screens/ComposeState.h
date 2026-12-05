// screens/ComposeState.h - write a message: FROM (personal address or a group address), TO, CC, SUBJECT, body.
#pragma once
#include "screens/Screen.h"
#include "ui/TextEdit.h"

namespace om {

class ComposeState : public Screen {
public:
    ComposeState(MailApp& a, Draft init);
    void onEnter() override;
    void onExit() override;

protected:
    bool handle(SDL_Event& e) override;
    void tick(float dt) override;
    void draw(Painter& p) override;

private:
    enum Field { F_TO, F_CC, F_SUBJECT, F_BODY, F_COUNT };
    TextEdit& edit(int f) { return f == F_TO ? m_to : f == F_CC ? m_cc : f == F_SUBJECT ? m_subject : m_body; }
    void focus(int f);
    void cycleFrom();
    void send();
    void leave();                              // back / DISCARD: confirm first when something was typed
    bool dirty() const;
    void refreshSuggestions();
    std::string snapshot() const { return m_to.text() + "\x1f" + m_cc.text() + "\x1f" + m_subject.text() + "\x1f" + m_body.text(); }
    void drawField(Painter& p, int f, const char* label, float x, float& y, float w);

    Draft m_d;
    bool m_isReply = false;
    TextEdit m_to, m_cc, m_subject, m_body;
    int m_focus = F_TO;
    std::string m_initial;
    std::vector<Person> m_suggest;
    ScrollView m_scroll;
    float m_confirm = 0;                       // > 0 while "discard?" is waiting for a second back
    size_t m_caretKey = (size_t)-1;
};

} // namespace om
