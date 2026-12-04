// ui/Widgets.h - the small widget kit (buttons, chips, avatars, switches, FAB ...). Each call draws the widget and, where it
// is interactive, registers a Gui region; the caller reads the result from Gui events (see Gui.h).
#pragma once
#include "backend/Model.h"
#include "ui/Gui.h"
#include "ui/Icons.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

namespace om {

// Shared per-frame UI context (owned by MailApp, passed to every screen).
struct Ui {
    explicit Ui(Painter& painter) : p(painter) {}
    Painter& p;
    Theme th = Theme::light();
    float w = 412, h = 915;                      // window size in dp
    struct { float top = 0, bottom = 0, left = 0, right = 0; } safe;
    time::Epoch now = 0;
    float time = 0;                              // seconds since start (for spinners)
    bool wide() const { return w >= 600; }       // list + reading pane
    bool huge() const { return w >= 1000; }      // permanent drawer + list + reading pane
    Rect screen() const { return Rect{0, 0, w, h}; }
};

namespace wd {

enum class BtnStyle { Filled, Tonal, Outlined, Text, Danger };

// pressed/hover tint over a region
void tint(Ui& ui, Gui& g, UiId id, Rect r, float radius, Color base);
// 48dp round icon button (hit area `hit`)
void iconButton(Ui& ui, Gui& g, UiId id, float cx, float cy, uint32_t ic, Color c, float size = 24, float hit = 44);
// pill button; returns its width. If r.w == 0 the width is derived from the label.
float button(Ui& ui, Gui& g, UiId id, Rect r, const std::string& label, BtnStyle st = BtnStyle::Text, uint32_t leadIcon = 0, bool enabled = true);
float buttonWidth(Ui& ui, const std::string& label, uint32_t leadIcon = 0);
// filter / assist chip; returns width
float chip(Ui& ui, Gui& g, UiId id, float x, float y, const std::string& label, bool selected, uint32_t lead = 0, uint32_t trail = 0, float h = 32);
float chipWidth(Ui& ui, const std::string& label, uint32_t lead, uint32_t trail);
void avatar(Ui& ui, float cx, float cy, float r, const Person& who, bool checked = false);
void avatarLetter(Ui& ui, float cx, float cy, float r, const std::string& letter, Color c);
// small coloured label pill; returns width
float labelPill(Ui& ui, float x, float y, const std::string& text, Color color, float maxW = 0);
void checkbox(Ui& ui, float cx, float cy, bool on, float size = 22);
void radio(Ui& ui, float cx, float cy, bool on);
void toggle(Ui& ui, float xRight, float cy, bool on);
void divider(Ui& ui, float x, float y, float w);
void fab(Ui& ui, Gui& g, UiId id, float xRight, float yBottom, uint32_t ic, const std::string& label, float expanded);
void spinner(Ui& ui, float cx, float cy, float r, Color c);
void badge(Ui& ui, float xRight, float cy, int n, Color bg, Color fg);
void sectionHeader(Ui& ui, float x, float y, const std::string& s);
// settings-style row: icon, title, optional subtitle; returns row height
float tile(Ui& ui, Gui& g, UiId id, float y, float w, uint32_t ic, const std::string& title, const std::string& subtitle, float x = 0, bool clickable = true);
void emptyState(Ui& ui, Rect area, uint32_t ic, const std::string& title, const std::string& sub);
void fileTypeIcon(const std::string& mime, const std::string& name, uint32_t& ic, Color& c);

} // namespace wd
} // namespace om
