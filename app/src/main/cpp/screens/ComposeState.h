// screens/ComposeState.h - compose / reply / forward. Full screen on phones, floating panel on wide screens.
#pragma once
#include "screens/Overlays.h"

namespace om {

class ComposeState : public fw::State {
public:
    ComposeState(MailApp& app, Draft init, bool focusBody);
    void render(SDL_Renderer*) override;
    void update(float dt) override;
    bool handleEvents(SDL_Event& e) override;

private:
    enum : uint32_t { K_BACK = 130, K_SEND, K_ATTACH, K_MORE, K_FROM, K_CCTOG, K_CHIP, K_ROW, K_SUGGEST, K_ATTX, K_SCHED, K_FIELD, K_PANEL };
    struct Recip { std::vector<Person> chips; TextEdit edit; };

    void commit(Recip& r);
    void commitAll() { commit(m_to); commit(m_cc); commit(m_bcc); }
    float drawRecipRow(Rect area, float y, const char* label, Recip& r, uint32_t rowIdx);
    Draft collect();
    bool hasContent() const;
    void send();
    void closeSaving();
    void discard();
    void pickFile();
    void pollFiles();
    static bool validEmail(const std::string& s);

    MailApp& m_app; Gui m_gui; ScrollView m_scroll;
    Draft m_init; Id m_draftId; Person m_from; bool m_isReply = false;
    Recip m_to, m_cc, m_bcc; TextEdit m_subject, m_body;
    bool m_showCc = false, m_focusBody; bool m_inited = false;
    std::vector<Attachment> m_att; time::Epoch m_schedule = 0;
    TextEdit* m_lastFocus = nullptr; Recip* m_activeRecip = nullptr;
    std::vector<Person> m_suggest; Rect m_suggestRect{}; float m_bodyY = 0, m_in = 0; size_t m_lastCaret = (size_t)-1, m_lastLen = (size_t)-1;
    std::string m_initialBody; bool m_closing = false;
};

} // namespace om
