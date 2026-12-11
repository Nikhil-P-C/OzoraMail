// screens/AccountsState.h - the signed-in mailboxes: switch the personal account, add / remove group mailboxes.
#pragma once
#include "screens/Screen.h"

namespace om {

class AccountsState : public Screen {
public:
    explicit AccountsState(MailApp& a);
protected:
    bool handle(SDL_Event& e) override;
    void tick(float dt) override;
    void draw(Painter& p) override;
private:
    void act(int row);
    int m_armed = -1; float m_armLeft = 0;      // two-step confirm for REMOVE / SWITCH
};

} // namespace om
