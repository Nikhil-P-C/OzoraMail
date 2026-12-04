// fw/input/ActionMap.cpp
#include "fw/input/ActionMap.h"
#include <algorithm>
#include <cmath>

namespace fw {

ActionId ActionMap::define(const std::string& name) {
    const ActionId existing = find(name);
    if (existing >= 0) return existing;
    Action a;
    a.name = name;
    m_actions.push_back(std::move(a));
    return (ActionId)m_actions.size() - 1;
}

ActionId ActionMap::find(const std::string& name) const {
    for (size_t i = 0; i < m_actions.size(); ++i)
        if (m_actions[i].name == name) return (ActionId)i;
    return -1;
}

void ActionMap::bindKey(ActionId a, SDL_Scancode key)       { m_actions.at((size_t)a).bindings.push_back({Kind::Key, (int)key, 0, 0.0f}); }
void ActionMap::bindButton(ActionId a, SDL_GamepadButton b) { m_actions.at((size_t)a).bindings.push_back({Kind::Button, (int)b, 0, 0.0f}); }
void ActionMap::bindMouseButton(ActionId a, Uint8 b)        { m_actions.at((size_t)a).bindings.push_back({Kind::Mouse, (int)b, 0, 0.0f}); }
void ActionMap::bindAxis(ActionId a, SDL_GamepadAxis axis, int direction, float deadzone) {
    m_actions.at((size_t)a).bindings.push_back({Kind::Axis, (int)axis, direction < 0 ? -1 : 1, deadzone});
}
void ActionMap::clearBindings(ActionId a) { m_actions.at((size_t)a).bindings.clear(); }

void ActionMap::handleEvent(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            const bool down = e.type == SDL_EVENT_KEY_DOWN;
            for (Action& a : m_actions)
                for (Binding& b : a.bindings)
                    if (b.kind == Kind::Key && b.code == (int)e.key.scancode) { b.down = down; b.value = down ? 1.0f : 0.0f; }
            break;
        }
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP: {
            const bool down = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            for (Action& a : m_actions)
                for (Binding& b : a.bindings)
                    if (b.kind == Kind::Button && b.code == (int)e.gbutton.button) { b.down = down; b.value = down ? 1.0f : 0.0f; }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            const bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            for (Action& a : m_actions)
                for (Binding& b : a.bindings)
                    if (b.kind == Kind::Mouse && b.code == (int)e.button.button) { b.down = down; b.value = down ? 1.0f : 0.0f; }
            break;
        }
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            const float v = std::clamp((float)e.gaxis.value / 32767.0f, -1.0f, 1.0f);
            for (Action& a : m_actions)
                for (Binding& b : a.bindings) {
                    if (b.kind != Kind::Axis || b.code != (int)e.gaxis.axis) continue;
                    const float signedV = v * (float)b.dir;                    // positive when pushed the bound way
                    if (signedV > b.dead) { b.down = true; b.value = (signedV - b.dead) / (1.0f - b.dead); }
                    else                  { b.down = false; b.value = 0.0f; }
                }
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            releaseAll();
            break;
        default: break;
    }
}

void ActionMap::update() {
    for (Action& a : m_actions) {
        a.prev = a.held;
        bool held = a.virtualDown;
        float value = a.virtualDown ? a.virtualValue : 0.0f;
        for (const Binding& b : a.bindings)
            if (b.down) { held = true; value = std::max(value, b.value); }
        a.held = held;
        a.value = held ? value : 0.0f;
    }
}

void ActionMap::setVirtual(ActionId a, bool down, float value) {
    if (a < 0 || (size_t)a >= m_actions.size()) return;
    m_actions[(size_t)a].virtualDown = down;
    m_actions[(size_t)a].virtualValue = down ? value : 0.0f;
}

void ActionMap::releaseAll() {
    for (Action& a : m_actions) {
        a.virtualDown = false;
        a.virtualValue = 0.0f;
        for (Binding& b : a.bindings) { b.down = false; b.value = 0.0f; }
    }
}

} // namespace fw
