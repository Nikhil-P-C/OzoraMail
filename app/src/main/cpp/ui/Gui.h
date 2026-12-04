// ui/Gui.h - pointer interaction for one layer (a State or an overlay).
//
// Pattern (immediate-mode drawing, event-driven interaction):
//   render():   gui.beginFrame();  ... for each widget:  gui.region(id, rect, flags)  +  draw it ...
//   handleEvents(e):  return gui.handle(e);              // fw dispatches overlays first, so layering is automatic
//   update(dt): gui.update(dt);  while (gui.pop(ev)) { switch (kind(ev.id)) ... }
//
// Regions are the rectangles registered during the previous render; the gesture machine (tap / long-press / swipe /
// scroll / drag) runs on them. Ids are 32-bit: mk(kind, index) packs a widget kind in the top byte.
#pragma once
#include <SDL3/SDL.h>
#include <deque>
#include <functional>
#include <unordered_map>
#include <vector>
#include "ui/Painter.h"

namespace om {

using UiId = uint32_t;
constexpr UiId mk(uint32_t kind, uint32_t index = 0) { return (kind << 24) | (index & 0xFFFFFF); }
constexpr uint32_t kindOf(UiId id) { return id >> 24; }
constexpr uint32_t indexOf(UiId id) { return id & 0xFFFFFF; }

enum RegionFlags : int { R_CLICK = 1, R_LONG = 2, R_SWIPE_L = 4, R_SWIPE_R = 8, R_DRAG = 16, R_BLOCK = 32 };
enum class DragPhase { Begin, Move, End };
enum class UiEvType { Click, LongPress, ContextClick, SwipeCommit };
struct UiEvent { UiId id = 0; uint32_t key = 0; UiEvType type = UiEvType::Click; float x = 0, y = 0; int dir = 0; };

// Scrolling with touch fling, mouse wheel and rubber-band overscroll. The owner sets content/view sizes each frame.
class ScrollView {
public:
    bool horizontal = false;
    float offset = 0, vel = 0, content = 0, view = 0;
    bool dragging = false;

    void setSizes(float contentSize, float viewSize) { content = contentSize; view = viewSize; if (!dragging && offset > maxOffset() && vel == 0) {} }
    float maxOffset() const { return std::max(0.0f, content - view); }
    void  update(float dt);
    void  dragBy(float fingerDelta);
    void  release(float velocity);
    void  wheel(float amount) { target_ = clampf((animating_ ? target_ : offset) + amount, 0, maxOffset()); animating_ = true; vel = 0; }
    void  scrollTo(float pos, bool animate = true) { pos = clampf(pos, 0, maxOffset()); if (animate) { target_ = pos; animating_ = true; vel = 0; } else { offset = pos; animating_ = false; vel = 0; } }
    void  ensureVisible(float y0, float y1, float margin = 16);   // keep [y0,y1] (content coords) inside the viewport
    float overscroll() const { return offset < 0 ? -offset : 0; }  // pixels pulled past the top (pull-to-refresh)
    bool  atTop() const { return offset <= 1; }
    bool  moving() const { return dragging || animating_ || std::fabs(vel) > 1; }
    void  stop() { vel = 0; animating_ = false; }
private:
    float target_ = 0; bool animating_ = false;
};

class TextEdit;

class Gui {
public:
    explicit Gui(Painter& p) : m_p(p) {}

    // ---- frame ----
    void beginFrame();
    void region(UiId id, Rect r, int flags = R_CLICK, uint32_t key = 0);
    void scrollRegion(UiId id, Rect r, ScrollView& sv);
    void dragRegion(UiId id, Rect r, std::function<void(DragPhase, float, float)> cb);   // text selection, sliders, drawer edge
    // ---- input ----
    bool handle(const SDL_Event& e);
    void update(float dt);
    bool pop(UiEvent& out);                       // next queued UI event
    void clearEvents() { m_events.clear(); }
    // ---- visual state ----
    bool  pressed(UiId id) const { return m_press.active && m_press.id == id && !m_press.captured; }
    bool  hovered(UiId id) const { return m_hover == id; }
    float stateLayer(UiId id) const;              // 0..1 smoothed pressed/hover amount for the overlay tint
    float swipeOffset(uint32_t key) const;
    void  resetSwipe(uint32_t key);
    bool  isDragging() const { return m_press.active && m_press.captured; }
    bool  anyPress() const { return m_press.active; }
    bool  pressOnRegion() const { return m_press.active && m_press.id != 0; }   // the current press started on a registered region
    float pointerX() const { return m_px; }
    float pointerY() const { return m_py; }
    int   lastClicks() const { return m_clicks; }
    bool  mouseSeen() const { return m_mouseSeen; }
    // ---- keyboard focus ----
    void setFocus(TextEdit* t);
    TextEdit* focus() const { return m_focus; }

private:
    struct Reg { UiId id; Rect r; int flags; uint32_t key; std::function<void(DragPhase, float, float)> drag; };
    struct ScrollReg { UiId id; Rect r; ScrollView* sv; };
    struct Press {
        bool active = false, captured = false, moved = false, longFired = false, rightButton = false;
        enum Cap { None, Scroll, Swipe, Drag } cap = None;
        UiId id = 0; int flags = 0; uint32_t key = 0; Rect rect{};
        float x0 = 0, y0 = 0, t0 = 0; ScrollView* sv = nullptr; std::function<void(DragPhase, float, float)> drag;
        float swipeW = 0;
    };
    struct Sample { float t, x, y; };
    struct Swipe { float off = 0, target = 0; bool released = false; };

    void toDp(const SDL_Event& e, float& x, float& y) const;
    const Reg* topAt(float x, float y, int mask) const;
    ScrollReg* scrollAt(float x, float y);
    void down(float x, float y, bool right);
    void move(float x, float y);
    void up(float x, float y);
    void cancel();
    float velocityAlong(bool horizontal) const;

    Painter& m_p;
    std::vector<Reg> m_regs, m_prev;              // m_prev = what the last completed render registered (hit-test target)
    std::vector<ScrollReg> m_scrolls, m_prevScrolls;
    std::deque<UiEvent> m_events;
    Press m_press;
    std::vector<Sample> m_samples;
    std::unordered_map<UiId, float> m_layer;
    std::unordered_map<uint32_t, Swipe> m_swipes;
    UiId m_hover = 0;
    float m_px = 0, m_py = 0, m_time = 0;
    int m_clicks = 1;
    bool m_mouseSeen = false;
    TextEdit* m_focus = nullptr;
};

} // namespace om
