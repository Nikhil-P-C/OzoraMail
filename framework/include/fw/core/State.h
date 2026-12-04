// fw/core/State.h - one screen / layer of the application.
//
// States live on two stacks owned by fw::App:
//   * the STATE stack   (screens: title, menu, gameplay...). All of them render, bottom to top.
//   * the OVERLAY stack (HUD, touch controls, debug panels...). Always render above the states and get events first.
//
// Override only what you need. Everything has an empty default.
#pragma once
#include <SDL3/SDL.h>
#include <string>

namespace fw {

class State {
public:
    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    virtual ~State() = default;

    // Called by the App when the state is applied to a stack / right before it is destroyed.
    virtual void onEnter() {}
    virtual void onExit() {}

    virtual void render(SDL_Renderer* renderer) { (void)renderer; }
    virtual void update(float dt) { (void)dt; }
    // Return true to stop the event from reaching the states underneath.
    virtual bool handleEvents(SDL_Event& event) { (void)event; return false; }

    // Free-form identifier, handy for logs and for finding a state in a stack.
    std::string Name = "state";
};

} // namespace fw
