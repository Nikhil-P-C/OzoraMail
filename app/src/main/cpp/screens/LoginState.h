// screens/LoginState.h - sign in (first run) or add a GROUP mailbox. The login is verified against the server on a
// worker thread before anything is saved.
#pragma once
#include <future>
#include "screens/Screen.h"
#include "ui/TextEdit.h"

namespace om {

class LoginState : public Screen {
public:
    enum Mode { Personal, Group };
    LoginState(MailApp& a, Mode m);
    void onEnter() override;
    void onExit() override;

protected:
    bool handle(SDL_Event& e) override;
    void tick(float dt) override;
    void draw(Painter& p) override;

private:
    void focus(int f);
    void submit();
    void cancel();
    void signOut();

    Mode m_mode;
    TextEdit m_a, m_b;                         // [display name | group name], email
    std::string m_pass;                        // typed by hand: never rendered, shown as dots
    int m_focus = 0;
    std::future<std::string> m_check;          // "" = login worked, else the error
    bool m_busy = false;
    std::string m_error;
    MailboxCfg m_pending; std::string m_display;
};

} // namespace om
