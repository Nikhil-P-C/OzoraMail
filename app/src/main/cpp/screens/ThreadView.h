// screens/ThreadView.h - the conversation reader (subject, labels, message cards, attachments, smart replies, reply bar).
// A component, not a State: ThreadState hosts it full-screen on phones, InboxState embeds it as the reading pane on wide screens.
#pragma once
#include <set>
#include <unordered_map>
#include "MailApp.h"
#include "screens/Actions.h"

namespace om {

class ThreadView {
public:
    explicit ThreadView(MailApp& app) : m_app(app) {}

    void open(const Id& threadId);
    void close() { m_open = false; m_id.clear(); }
    bool isOpen() const { return m_open; }
    bool gone() const { return m_open && m_gone; }              // thread vanished from the backend (archived/deleted elsewhere)
    const Id& id() const { return m_id; }
    const ThreadSummary& summary() const { return m_thread.s; }
    const Thread& thread() const { return m_thread; }

    void update(float dt);
    void draw(Gui& gui, Rect area);                             // area: absolute dp
    bool onEvent(const UiEvent& e);                             // true if the event belonged to this view
    ScrollView scroll;

private:
    struct MsgLayout { float w = 0; uint32_t hash = 0; std::vector<std::string> main, quoted; };
    MsgLayout& layoutFor(const Message& m, float width);
    float measure(const Message& m, size_t i, float cw);
    void drawMessage(Gui& gui, const Message& m, size_t i, float x, float y, float cw);
    float drawBody(Gui& gui, const std::vector<std::string>& lines, float x, float y, Color c);
    float drawRichLine(Gui& gui, const std::string& line, float x, float y, Color c);
    std::string toLine(const Message& m) const;
    std::vector<std::string> smartReplies(const Message& last) const;
    void reload();

    MailApp& m_app;
    bool m_open = false, m_gone = false;
    Id m_id; Thread m_thread; uint64_t m_rev = 0;
    std::set<Id> m_expanded, m_details, m_quotedShown;
    std::unordered_map<Id, MsgLayout> m_layouts;
    std::vector<std::string> m_links;
    std::vector<std::string> m_smart;
    float m_cw = 0;
};

} // namespace om
