// fw/ui/VirtualControls.h - on-screen touch controls: a joystick and push buttons.
//
// They read pointer events in the app's logical coordinates (fw/input/Pointer.h), follow individual fingers so
// several controls work at once (move with one thumb, jump with the other), and publish their state two ways:
//   * query it:     stick.x(), stick.y(), button.held()
//   * or feed it into an ActionMap:  button.bindAction(actions, JUMP);  stick.bindAxes(actions, LEFT, RIGHT, UP, DOWN)
//     (call sync() once per frame after handling events).
//
//   fw::ui::VirtualJoystick stick({160, 560}, 90);
//   fw::ui::TouchButton jump({1450, 570}, 60, "A");
//   // handleEvents: stick.handleEvent(e, renderer) || jump.handleEvent(e, renderer)
//   // render:       stick.render(r); jump.render(r);
#pragma once
#include <SDL3/SDL.h>
#include <string>

#include "fw/input/ActionMap.h"

namespace fw::ui {

// identifies the finger / mouse that caused an event so a control can keep following the same one
struct PointerId { bool valid = false; Uint64 id = 0; };
PointerId pointerIdOf(const SDL_Event& e);

class VirtualJoystick {
public:
    VirtualJoystick(SDL_FPoint center, float radius) : m_center(center), m_radius(radius) {}

    bool handleEvent(const SDL_Event& e, SDL_Renderer* renderer);   // true when this control used the event
    void render(SDL_Renderer* r) const;

    float x() const { return m_x; }      // -1..1, right positive
    float y() const { return m_y; }      // -1..1, down positive
    bool  active() const { return m_active; }
    void  reset() { m_active = false; m_x = m_y = 0; }
    void  setCenter(SDL_FPoint c) { m_center = c; }

    // optional ActionMap bridge: a direction counts as "held" past `threshold` deflection
    void bindAxes(ActionMap* map, ActionId left, ActionId right, ActionId up = -1, ActionId down = -1, float threshold = 0.35f);
    void sync();

private:
    SDL_FPoint m_center;
    float m_radius;
    bool  m_active = false;
    Uint64 m_finger = 0;
    float m_x = 0, m_y = 0;
    ActionMap* m_map = nullptr;
    ActionId m_left = -1, m_right = -1, m_up = -1, m_down = -1;
    float m_threshold = 0.35f;
};

class TouchButton {
public:
    TouchButton(SDL_FPoint center, float radius, std::string label) : m_center(center), m_radius(radius), m_label(std::move(label)) {}

    bool handleEvent(const SDL_Event& e, SDL_Renderer* renderer);
    void render(SDL_Renderer* r) const;

    bool held() const { return m_held; }
    void reset() { m_held = false; }
    void bindAction(ActionMap* map, ActionId action) { m_map = map; m_action = action; }
    void sync() { if (m_map) m_map->setVirtual(m_action, m_held); }

private:
    SDL_FPoint m_center;
    float m_radius;
    std::string m_label;
    bool  m_held = false;
    Uint64 m_finger = 0;
    ActionMap* m_map = nullptr;
    ActionId m_action = -1;
};

} // namespace fw::ui
