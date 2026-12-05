// screens/Toast.h - the one-line notice with an optional action ("ARCHIVED   UNDO"). Lives on the overlay stack.
#pragma once
#include <functional>
#include <string>
#include "MailApp.h"

namespace om {

class Toast : public fw::State {
public:
    explicit Toast(MailApp& a) : app(a), gui(a.painter) {}
    void show(const std::string& msg, const std::string& action, std::function<void()> cb, float seconds);

    bool handleEvents(SDL_Event& e) override;
    void update(float dt) override;
    void render(SDL_Renderer*) override;

private:
    MailApp& app;
    Gui gui;
    std::string m_msg, m_action;
    std::function<void()> m_cb;
    float m_left = 0, m_age = 0;
};

} // namespace om
