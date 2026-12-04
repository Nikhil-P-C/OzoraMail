// fw/input/DeviceDetect.h - which kind of input device produced an event (touch / keyboard+mouse / gamepad).
//
// Use it to switch on-screen touch controls on and off, change button prompts, etc. The framework only reports the
// device; deciding what to do about it (a "control scheme") is up to the application.
//
//   fw::input::Device d = fw::input::detectDevice(event);
//   if(d == fw::input::Device::TOUCH) showTouchControls();
#pragma once
#include <SDL3/SDL.h>
#include <cstdlib>

namespace fw::input {

enum class Device { NONE, TOUCH, KEYBOARD_MOUSE, GAMEPAD };

// keys that do not mean "the player is on a keyboard" (Android system keys also arrive as key events)
inline bool isSystemKey(SDL_Keycode k) {
    return k == SDLK_AC_BACK || k == SDLK_MENU || k == SDLK_VOLUMEUP || k == SDLK_VOLUMEDOWN ||
           k == SDLK_MUTE || k == SDLK_POWER || k == SDLK_UNKNOWN;
}

    // Which device produced this event? NONE for anything that isn't a clear, deliberate input.
    // SDL fakes mouse events for touches (and touch events for the mouse), those are filtered out so a
    // finger tap is never mistaken for a mouse click.
    inline Device detectDevice(const SDL_Event& e){
        switch(e.type){
            case SDL_EVENT_FINGER_DOWN:
                if(e.tfinger.touchID == SDL_MOUSE_TOUCHID || e.tfinger.touchID == SDL_PEN_TOUCHID) return Device::NONE;
                return Device::TOUCH;

            case SDL_EVENT_KEY_DOWN:
                if(e.key.repeat || isSystemKey(e.key.key)) return Device::NONE;
                return Device::KEYBOARD_MOUSE;

            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if(e.button.which == SDL_TOUCH_MOUSEID || e.button.which == SDL_PEN_MOUSEID) return Device::NONE;
                return Device::KEYBOARD_MOUSE;
            case SDL_EVENT_MOUSE_MOTION:
                if(e.motion.which == SDL_TOUCH_MOUSEID || e.motion.which == SDL_PEN_MOUSEID) return Device::NONE;
                return Device::KEYBOARD_MOUSE;
            case SDL_EVENT_MOUSE_WHEEL:
                if(e.wheel.which == SDL_TOUCH_MOUSEID || e.wheel.which == SDL_PEN_MOUSEID) return Device::NONE;
                return Device::KEYBOARD_MOUSE;

            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                return Device::GAMEPAD;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION:
                // big deflection only: resting sticks drift and would otherwise flip the scheme by themselves
                return (std::abs((int)e.gaxis.value) > 20000) ? Device::GAMEPAD : Device::NONE;

            default:
                return Device::NONE;
        }
    }

// best guess before the user has touched anything: gamepad if one is plugged in, touch on Android, keyboard elsewhere
inline Device guessInitialDevice(bool allowGamepad = true) {
    if (allowGamepad && SDL_HasGamepad()) return Device::GAMEPAD;
#if defined(__ANDROID__)
    return Device::TOUCH;
#else
    return Device::KEYBOARD_MOUSE;
#endif
}

} // namespace fw::input
