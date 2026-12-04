// screens/SearchState.h - search: Gmail operators, filter chips, recents, contact suggestions, live results.
#pragma once
#include "screens/Actions.h"
#include "ui/TextEdit.h"

namespace om {

class SearchState : public fw::State {
public:
    SearchState(MailApp& app, std::string initial);
    void render(SDL_Renderer*) override;
    void update(float dt) override;
    bool handleEvents(SDL_Event& e) override;
private:
    enum : uint32_t { K_BACK = 150, K_CLEAR, K_CHIP, K_RECENT, K_RECENTX, K_CLEARALL, K_HINT, K_PERSON, K_RESULT, K_RSTAR, K_RAVATAR, K_LIST };
    void runQuery();
    void submit();
    void setQuery(const std::string& q) { m_edit.setText(q); runQuery(); }
    MailApp& m_app; Gui m_gui; TextEdit m_edit; ScrollView m_scroll, m_chips;
    std::vector<ThreadSummary> m_results; std::vector<Person> m_people; std::string m_lastQuery; uint64_t m_rev = 0; bool m_first = true; float m_in = 0;
};

} // namespace om
