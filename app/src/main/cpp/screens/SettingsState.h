// screens/SettingsState.h - settings, built from a small row model (header / navigation / toggle / value / info).
#pragma once
#include <functional>
#include "screens/Overlays.h"

namespace om {

class SettingsState : public fw::State {
public:
    enum Page { ROOT, GENERAL, INBOX, NOTIF, COMPOSE, LABELS, VACATION, STORAGE, ABOUT };
    SettingsState(MailApp& app, int page);
    void render(SDL_Renderer*) override;
    void update(float dt) override;
    bool handleEvents(SDL_Event& e) override;
private:
    struct Row { enum T { Header, Nav, Toggle, Value, Info, Divider, Storage, Account } t; std::string title, sub; uint32_t icon = 0; bool on = false; Color color{}; std::function<void()> act; };
    std::vector<Row> rows(int page);
    std::string pageTitle(int page) const;
    void save() { m_app.prefs.save(); m_app.requestResolveTheme(); }
    void choose(const std::string& title, std::vector<std::string> options, int current, std::function<void(int)> onPick);
    void edit(const std::string& title, const std::string& hint, const std::string& current, bool multi, std::function<void(const std::string&)> done);
    MailApp& m_app; Gui m_gui; ScrollView m_scroll;
    std::vector<int> m_stack; std::vector<Row> m_rows; float m_in = 0; float m_pageAnim = 1;
};

} // namespace om
