// fw/ui/Menu.h - a vertical menu of buttons, sliders, toggles and labels that works with
// mouse, touch, keyboard and gamepad at the same time. Drawn with fw::draw (no assets needed).
//
//   fw::ui::Menu menu;
//   menu.setArea({400, 200, 480, 320});
//   menu.addButton("Play",  [&]{ startGame(); });
//   menu.addSlider("Music", 0.0f, 1.0f, 0.8f, [](float v){ fw::Settings::get().musicVolume = v; });
//   menu.addToggle("Shake", true, [](bool on){ ... });
//   menu.addButton("Quit",  [&]{ app.quit(); });
//
//   // in your State:
//   bool handleEvents(SDL_Event& e) override { return menu.handleEvent(e, renderer); }
//   void update(float dt) override           { menu.update(dt); }
//   void render(SDL_Renderer* r) override    { menu.render(r); }
//
// Keys: Up/Down (W/S) move focus, Left/Right (A/D) change a slider or toggle, Enter/Space/pad-A activate.
// Gamepad d-pad and left stick repeat while held. Callbacks fire from handleEvent(), so it is safe to push/pop
// states from them (those requests are queued by fw::App anyway).
#pragma once
#include <SDL3/SDL.h>
#include <functional>
#include <string>
#include <vector>

#include "fw/input/Pointer.h"

namespace fw::ui {

struct Theme {
    SDL_Color panel   {16, 18, 30, 210};
    SDL_Color row     {28, 32, 52, 255};
    SDL_Color rowFocus{50, 62, 110, 255};
    SDL_Color text    {200, 206, 230, 255};
    SDL_Color textDim {120, 126, 150, 255};
    SDL_Color accent  {255, 196, 90, 255};
    float textScale = 2.0f;
    float rowHeight = 52.0f;
    float rowGap    = 8.0f;
};

class Menu {
public:
    enum class Kind { Button, Slider, Toggle, Label };

    struct Item {
        Kind kind = Kind::Button;
        std::string label;
        float value = 0.0f, min = 0.0f, max = 1.0f;     // slider
        bool  on = false;                               // toggle
        bool  enabled = true;
        std::function<void()>      onActivate;          // button
        std::function<void(float)> onSlide;             // slider
        std::function<void(bool)>  onToggle;            // toggle
    };

    Menu& addButton(const std::string& label, std::function<void()> cb);
    Menu& addSlider(const std::string& label, float min, float max, float value, std::function<void(float)> cb);
    Menu& addToggle(const std::string& label, bool on, std::function<void(bool)> cb);
    Menu& addLabel(const std::string& text);
    void  clear() { m_items.clear(); m_focus = 0; }

    void setArea(const SDL_FRect& area) { m_area = area; }
    void setTheme(const Theme& t) { m_theme = t; }
    Theme& theme() { return m_theme; }
    void setTitle(const std::string& t) { m_title = t; }

    int   focus() const { return m_focus; }
    void  setFocus(int i);
    Item& item(int i) { return m_items.at((size_t)i); }
    int   count() const { return (int)m_items.size(); }

    // returns true when the event was consumed
    bool handleEvent(const SDL_Event& e, SDL_Renderer* renderer);
    void update(float dt);
    void render(SDL_Renderer* r) const;

private:
    SDL_FRect rowRect(int i) const;
    SDL_FRect sliderTrack(int i) const;
    bool  focusable(int i) const { return m_items[(size_t)i].kind != Kind::Label && m_items[(size_t)i].enabled; }
    void  moveFocus(int dir);
    void  ensureFocus();
    void  adjust(int i, int dir);                // left/right on a slider or toggle
    void  setSliderFromX(int i, float px);
    void  activate(int i);
    int   rowAt(float px, float py) const;

    std::vector<Item> m_items;
    SDL_FRect m_area{0, 0, 480, 400};
    Theme m_theme;
    std::string m_title;
    int  m_focus = 0;
    int  m_dragging = -1;                        // slider being dragged
    int  m_pressed = -1;                         // button the pointer went down on
    input::MenuNavRepeater m_nav;
};

} // namespace fw::ui
