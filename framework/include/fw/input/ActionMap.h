// fw/input/ActionMap.h - turn raw devices into NAMED game actions.
//
// Your game code asks "is JUMP held?", never "is Space held?". Keyboard keys, gamepad buttons, gamepad sticks and
// on-screen touch controls all feed the same actions, so supporting a new device means adding a binding, not
// touching gameplay code.
//
//   fw::ActionMap in;
//   auto LEFT  = in.define("left");   auto RIGHT = in.define("right");   auto JUMP = in.define("jump");
//   in.bindKey(LEFT,  SDL_SCANCODE_A);          in.bindKey(LEFT,  SDL_SCANCODE_LEFT);
//   in.bindKey(JUMP,  SDL_SCANCODE_SPACE);      in.bindButton(JUMP, SDL_GAMEPAD_BUTTON_SOUTH);
//   in.bindAxis(LEFT,  SDL_GAMEPAD_AXIS_LEFTX, -1);   in.bindAxis(RIGHT, SDL_GAMEPAD_AXIS_LEFTX, +1);
//
//   // every event:             in.handleEvent(e);
//   // once per frame, FIRST:   in.update();
//   // then read:               if(in.pressed(JUMP)) ...;   float run = in.value(RIGHT) - in.value(LEFT);
//
//   // touch controls (see fw/ui/VirtualControls.h) call: in.setVirtual(JUMP, true/false);
//
// held(a)     the action is down right now
// pressed(a)  it went down since the previous update()
// released(a) it went up since the previous update()
// value(a)    0..1; 1 for digital sources, the stick deflection (after dead-zone) for axis sources
#pragma once
#include <SDL3/SDL.h>
#include <string>
#include <vector>

namespace fw {

using ActionId = int;

class ActionMap {
public:
    ActionId define(const std::string& name);
    ActionId find(const std::string& name) const;          // -1 when unknown
    const std::string& nameOf(ActionId a) const { return m_actions[(size_t)a].name; }
    int count() const { return (int)m_actions.size(); }

    void bindKey(ActionId a, SDL_Scancode key);
    void bindButton(ActionId a, SDL_GamepadButton button);
    // direction -1 = stick pushed negative (left / up), +1 = positive (right / down)
    void bindAxis(ActionId a, SDL_GamepadAxis axis, int direction, float deadzone = 0.25f);
    void bindMouseButton(ActionId a, Uint8 button);
    void clearBindings(ActionId a);

    // feed every SDL event through here
    void handleEvent(const SDL_Event& e);
    // call once per frame before reading; computes the pressed/released edges
    void update();

    bool  held(ActionId a) const     { return a >= 0 && m_actions[(size_t)a].held; }
    bool  pressed(ActionId a) const  { return a >= 0 && m_actions[(size_t)a].held && !m_actions[(size_t)a].prev; }
    bool  released(ActionId a) const { return a >= 0 && !m_actions[(size_t)a].held && m_actions[(size_t)a].prev; }
    float value(ActionId a) const    { return a >= 0 ? m_actions[(size_t)a].value : 0.0f; }

    // inject a press from something that is not an SDL device (on-screen buttons, replays, AI, tests)
    void setVirtual(ActionId a, bool down, float value = 1.0f);
    // forget everything that is held (call when the window loses focus or the active device changes)
    void releaseAll();

private:
    enum class Kind { Key, Button, Axis, Mouse };
    struct Binding { Kind kind; int code; int dir; float dead; bool down = false; float value = 0.0f; };
    struct Action {
        std::string name;
        std::vector<Binding> bindings;
        bool  virtualDown = false;
        float virtualValue = 0.0f;
        bool  held = false, prev = false;
        float value = 0.0f;
    };
    std::vector<Action> m_actions;
};

} // namespace fw
