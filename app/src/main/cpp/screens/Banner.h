// screens/Banner.h - the "NEW MAIL" notice: a menu panel that drops in from the top when mail arrives while the app is open.
// Tap it to open the message, tap the X (or wait) to dismiss. Several arrivals in a row collapse into "3 NEW MAILS".
#pragma once
#include <string>
#include "MailApp.h"

namespace om {

class Banner : public fw::State {
public:
    explicit Banner(MailApp& a) : app(a), gui(a.painter) {}
    void show(const std::vector<Arrival>& a);

    bool handleEvents(SDL_Event& e) override;
    void update(float dt) override;
    void render(SDL_Renderer*) override;

private:
    MailApp& app;
    Gui gui;
    Arrival m_last; int m_count = 0;
    float m_left = 0, m_age = 0;
    static constexpr float LIFE = 6.0f;
};

} // namespace om
