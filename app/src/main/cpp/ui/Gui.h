// ui/Gui.h - pointer interaction for one screen: click, long-press, hover and touch/wheel scrolling.
//
// Immediate-mode drawing, event-driven interaction:
//   render():          gui.beginFrame();  for each widget:  gui.region(id, rect, R_CLICK) ... gui.scrollRegion(rect, sv);
//   handleEvents(e):   return gui.handle(e);          // fw dispatches overlays first, so layering is automatic
//   update(dt):        gui.update(dt); while (gui.pop(ev)) { ...ev.id / ev.type... }
//
// Regions are the rectangles registered during the previous render; the gesture machine runs on those.
#pragma once
#include <SDL3/SDL.h>
#include <deque>
#include <vector>
#include "ui/Painter.h"

namespace om {

using UiId = uint32_t;
constexpr UiId mk(uint32_t kind, uint32_t index = 0) { return (kind << 24) | (index & 0xFFFFFF); }
constexpr uint32_t kindOf(UiId id) { return id >> 24; }
constexpr uint32_t indexOf(UiId id) { return id & 0xFFFFFF; }

enum RegionFlags : int { R_CLICK = 1, R_LONG = 2 };
enum class UiEvType { Click, LongPress };
struct UiEvent { UiId id = 0; UiEvType type = UiEvType::Click; float x = 0, y = 0; };

// Vertical scrolling with touch fling and mouse wheel. The owner sets content/view sizes each frame.
class ScrollView {
public:
    float offset = 0, vel = 0, content = 0, view = 0;
    bool dragging = false;

    void  setSizes(float contentSize, float viewSize) { content = contentSize; view = viewSize; offset = clampf(offset, 0, maxOffset()); }
    float maxOffset() const { return std::max(0.0f, content - view); }
    void  update(float dt);
    void  dragBy(float fingerDelta) { animating_ = false; dragging = true; vel = 0; offset = clampf(offset - fingerDelta, 0, maxOffset()); }
    void  release(float velocity) { dragging = false; vel = -velocity; }
    void  wheel(float amount) { target_ = clampf((animating_ ? target_ : offset) + amount, 0, maxOffset()); animating_ = true; vel = 0; }
    void  scrollTo(float pos, bool animate = true) { pos = clampf(pos, 0, maxOffset()); if (animate) { target_ = pos; animating_ = true; vel = 0; } else { offset = pos; animating_ = false; vel = 0; } }
    void  ensureVisible(float y0, float y1, float margin = 16);   // keep [y0,y1] (content coords) inside the viewport
private:
    float target_ = 0; bool animating_ = false;
};

class Gui {
public:
    explicit Gui(Painter& p) : m_p(p) {}

    void toDp(const SDL_Event& e, float& x, float& y) const;     // pointer position of an event, in dp
    void beginFrame();
    void region(UiId id, Rect r, int flags = R_CLICK);
    void scrollRegion(Rect r, ScrollView& sv);

    bool handle(const SDL_Event& e);
    void update(float dt);
    bool pop(UiEvent& out);

    bool  hovered(UiId id) const { return m_mouseSeen && m_hover == id; }
    bool  pressed(UiId id) const { return m_press.active && m_press.id == id && !m_press.captured; }
    bool  mouseSeen() const { return m_mouseSeen; }              // a real mouse exists: show hover affordances / key hints
    float pointerX() const { return m_px; }
    float pointerY() const { return m_py; }

private:
    struct Reg { UiId id; Rect r; int flags; };
    struct ScrollReg { Rect r; ScrollView* sv; };
    struct Press { bool active = false, captured = false, longFired = false; UiId id = 0; int flags = 0; float x0 = 0, y0 = 0, lastY = 0, t0 = 0; ScrollView* sv = nullptr; };
    struct Sample { float t, y; };

    const Reg* topAt(float x, float y) const;
    ScrollReg* scrollAt(float x, float y);

    Painter& m_p;
    std::vector<Reg> m_regs, m_prev;
    std::vector<ScrollReg> m_scrolls, m_prevScrolls;
    std::deque<UiEvent> m_events;
    std::vector<Sample> m_samples;
    Press m_press;
    UiId m_hover = 0;
    float m_px = 0, m_py = 0, m_time = 0;
    bool m_mouseSeen = false;
};

} // namespace om
