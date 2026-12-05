// screens/Screen.h - base of the three full screens (Mailbox, Thread, Compose).
//
// fw dispatches events/updates to every state in the stack until one swallows them, and renders all of them bottom to
// top. A mail screen is opaque and modal, so only the TOP screen draws, updates and receives input: nothing hidden
// underneath costs a single draw call.
#pragma once
#include "MailApp.h"

namespace om {

class Screen : public fw::State {
public:
    explicit Screen(MailApp& a) : app(a), gui(a.painter) {}

    bool handleEvents(SDL_Event& e) final { return app.top() == this && handle(e); }
    void update(float dt) final {
        if (app.top() != this) return;
        age += dt; gui.update(dt); tick(dt);
    }
    void render(SDL_Renderer*) final {
        if (app.top() != this) return;
        Painter& p = app.painter;
        gui.beginFrame();
        app.look.backdrop(p);
        p.pushAlpha(easeOutCubic(age / 0.25f));                // screens fade in on push
        draw(p);
        p.popAlpha();
    }

protected:
    virtual bool handle(SDL_Event& e) = 0;                    // keyboard / gamepad / pointer
    virtual void tick(float dt) { (void)dt; }                 // per-frame logic
    virtual void draw(Painter& p) = 0;

    // Back / cancel: Esc, Android back, gamepad B. (Gamepad Start belongs to each screen.)
    static bool isBack(const SDL_Event& e) {
        if (e.type == SDL_EVENT_KEY_DOWN) return !e.key.repeat && (e.key.key == SDLK_ESCAPE || e.key.key == SDLK_AC_BACK);
        return e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_EAST;
    }
    static bool ctrl(const SDL_Event& e) { return (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; }

    MailApp& app;
    Gui gui;
    float age = 0;
};

} // namespace om
