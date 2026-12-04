// screens/Overlays.h - everything that floats above the screens: snackbar, popup menu, bottom sheet / dialog, pickers.
// All of them are fw overlays (fw::State pushed with pushOverlay) so fw routes events to them first and they block the
// screen underneath automatically.
#pragma once
#include <functional>
#include "MailApp.h"
#include "fw/input/Pointer.h"
#include "ui/TextEdit.h"

namespace om {

// ---- snackbar ("Conversation archived  UNDO") --------------------------------------------------------------------------
class SnackbarOverlay : public fw::State {
public:
    explicit SnackbarOverlay(MailApp& app) : m_app(app), m_gui(app.painter) { Name = "snackbar"; }
    void show(const std::string& msg, const std::string& action, std::function<void()> cb, float seconds);
    void render(SDL_Renderer*) override;
    void update(float dt) override;
    bool handleEvents(SDL_Event& e) override;
    float visibleHeight() const { return m_cur ? 56 * easeOutCubic(m_anim) + 16 : 0; }
private:
    struct Item { std::string msg, action; std::function<void()> cb; float ttl; };
    MailApp& m_app; Gui m_gui;
    bool m_cur = false; Item m_item{}; float m_anim = 0, m_age = 0; std::vector<Item> m_queue;
};

// ---- modal base ------------------------------------------------------------------------------------------------------
class Modal : public fw::State {
public:
    enum class Place { Center, Bottom, Anchor };
    Modal(MailApp& app, Place place);
    void render(SDL_Renderer*) override;
    void update(float dt) override;
    bool handleEvents(SDL_Event& e) override;
    void anchor(float right, float top) { m_ax = right; m_ay = top; }
    void closeThen(std::function<void()> fn = {});          // animate out, pop, then run fn (so chained modals keep their order)
protected:
    virtual float panelWidth(float avail) { return std::min(avail - 48, 360.0f); }
    virtual float contentHeight(float w) = 0;
    virtual void  drawContent(Rect r) = 0;                  // r = panel content rect (already scrolled)
    virtual void  onUi(const UiEvent&) = 0;
    virtual bool  wantsCloseOnScrim() const { return true; }
    virtual float cornerRadius() const { return m_place == Place::Anchor ? 12 : 28; }
    MailApp& app; Gui gui; ScrollView scroll;
    Place m_place; Rect m_panel{};
private:
    float m_t = 0, m_ax = 0, m_ay = 0; bool m_closing = false; std::function<void()> m_after;
};

struct MenuItem { uint32_t icon = 0; std::string label, trailing; bool danger = false, enabled = true, check = false, divider = false; };

class MenuModal : public Modal {
public:
    MenuModal(MailApp& app, std::vector<MenuItem> items, std::function<void(int)> onPick, Place place = Place::Anchor);
protected:
    float panelWidth(float avail) override;
    float contentHeight(float w) override;
    void drawContent(Rect r) override;
    void onUi(const UiEvent& e) override;
private:
    std::vector<MenuItem> m_items; std::function<void(int)> m_pick;
};

// list in a sheet/dialog: Actions (tap = pick), Radio (tap = pick), Check (multi, Apply/Cancel)
class ListModal : public Modal {
public:
    enum class Mode { Actions, Radio, Check };
    ListModal(MailApp& app, std::string title, std::vector<MenuItem> items, Mode mode, std::function<void(int)> onPick, int selected = -1);
    std::function<void(const std::vector<bool>&)> onApply;   // Check mode
    std::function<void()> onCreate;                           // Check mode: shows a "Create new" button
    std::vector<bool> checked;
protected:
    float panelWidth(float avail) override { return std::min(avail, 480.0f); }
    float contentHeight(float w) override;
    void drawContent(Rect r) override;
    void onUi(const UiEvent& e) override;
private:
    std::string m_title; std::vector<MenuItem> m_items; Mode m_mode; std::function<void(int)> m_pick; int m_sel;
};

class AlertModal : public Modal {
public:
    AlertModal(MailApp& app, std::string title, std::string message, std::string positive, std::function<void()> onPositive,
               std::string negative = "Cancel", bool danger = false);
protected:
    float contentHeight(float w) override;
    void drawContent(Rect r) override;
    void onUi(const UiEvent& e) override;
private:
    std::string m_title, m_msg, m_pos, m_neg; std::function<void()> m_onPos; bool m_danger; std::vector<std::string> m_lines;
};

class PromptModal : public Modal {
public:
    PromptModal(MailApp& app, std::string title, std::string hint, std::string initial, std::string positive, std::function<void(const std::string&)> onSubmit,
                bool multiline = false);
protected:
    float contentHeight(float w) override;
    void drawContent(Rect r) override;
    void onUi(const UiEvent& e) override;
private:
    std::string m_title, m_pos; TextEdit m_edit; std::function<void(const std::string&)> m_submit; bool m_first = true; bool m_multi;
};

class DateTimeModal : public Modal {
public:
    DateTimeModal(MailApp& app, std::string title, time::Epoch initial, std::function<void(time::Epoch)> onPick);
protected:
    float contentHeight(float w) override { (void)w; return 20 + 44 + 44 + 32 + 6 * 40 + 8 + 56 + 40 + 20; }   // title, month row, weekday row, 6 week rows, time stepper, buttons
    void drawContent(Rect r) override;
    void onUi(const UiEvent& e) override;
private:
    std::string m_title; std::function<void(time::Epoch)> m_pick;
    int m_vy, m_vm, m_sy, m_sm, m_sd, m_minutes;     // viewed month, selected day, minutes since midnight
};

// ---- ready-made flows ------------------------------------------------------------------------------------------------
void showSnoozeMenu(MailApp& app, const std::vector<Id>& ids, std::function<void()> afterDone = {});
void showLabelPicker(MailApp& app, const std::vector<Id>& ids, std::function<void()> afterDone = {});   // "Label as"
void showMovePicker(MailApp& app, const std::vector<Id>& ids, std::function<void()> afterDone = {});    // "Move to"
void showScheduleMenu(MailApp& app, std::function<void(time::Epoch)> onPick);
void showAccountSwitcher(MailApp& app, float anchorRight, float anchorTop);
std::vector<std::pair<std::string, time::Epoch>> snoozePresets(time::Epoch now);

} // namespace om
