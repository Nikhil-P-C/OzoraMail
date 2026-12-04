#include "screens/ThreadState.h"

namespace om {

// ============================================================ shared toolbar ===========================================
namespace threadbar {
enum { T_BACK, T_ARCHIVE, T_DELETE, T_UNREAD, T_SNOOZE, T_MORE, T_NEWER, T_OLDER };

void draw(MailApp& app, Gui& gui, Rect bar, const ThreadSummary& s, bool showBack, bool showNav) {
    Ui& ui = app.ui; const Theme& th = ui.th; Painter& p = app.painter;
    p.fillRect(bar, th.surface);
    float cy = bar.y + bar.h / 2;
    if (showBack) wd::iconButton(ui, gui, mk(K_TB, T_BACK), bar.x + 28, cy, icon::back, th.onSurface);
    float x = bar.x + bar.w - 28;
    wd::iconButton(ui, gui, mk(K_TB, T_MORE), x, cy, icon::more, th.onSurface); x -= 44;
    wd::iconButton(ui, gui, mk(K_TB, T_SNOOZE), x, cy, icon::snooze, th.onSurface); x -= 44;
    wd::iconButton(ui, gui, mk(K_TB, T_UNREAD), x, cy, icon::mark_unread, th.onSurface); x -= 44;
    wd::iconButton(ui, gui, mk(K_TB, T_DELETE), x, cy, s.labels.count(sys::TRASH) ? icon::delete_forever : icon::trash, th.onSurface); x -= 44;
    wd::iconButton(ui, gui, mk(K_TB, T_ARCHIVE), x, cy, icon::archive, th.onSurface); x -= 44;
    if (showNav) {
        wd::iconButton(ui, gui, mk(K_TB, T_OLDER), x - 8, cy, icon::arrow_down, th.onSurfaceVar, 22); x -= 44;
        wd::iconButton(ui, gui, mk(K_TB, T_NEWER), x - 8, cy, icon::arrow_up, th.onSurfaceVar, 22);
    }
}

bool handle(MailApp& app, const UiEvent& e, const ThreadSummary& s, const Id& cur, std::function<void()> removed, std::function<void()> back, std::function<void(int)> nav) {
    if (e.type != UiEvType::Click || kindOf(e.id) != K_TB) return false;
    const std::vector<Id> ids{s.id};
    switch (indexOf(e.id)) {
        case T_BACK: if (back) back(); break;
        case T_ARCHIVE: runAct(app, Act::Archive, ids, cur, removed); break;
        case T_DELETE: runAct(app, s.labels.count(sys::TRASH) ? Act::DeleteForever : Act::Trash, ids, cur, removed); break;
        case T_UNREAD: runAct(app, Act::MarkUnread, ids, cur, back ? back : removed); break;
        case T_SNOOZE: runAct(app, Act::Snooze, ids, cur, removed); break;
        case T_NEWER: if (nav) nav(-1); break;
        case T_OLDER: if (nav) nav(+1); break;
        case T_MORE: showOverflow(app, {s}, cur, e.x + 8, e.y + 8, removed); break;
    }
    return true;
}
} // namespace threadbar

// ============================================================ ThreadState ==============================================
ThreadState::ThreadState(MailApp& app, Id id, std::vector<Id> sib) : m_app(app), m_gui(app.painter), m_view(app), m_sib(std::move(sib)) {
    Name = "thread"; m_view.open(id);
}
void ThreadState::onEnter() {}

void ThreadState::goTo(int delta) {
    auto it = std::find(m_sib.begin(), m_sib.end(), m_view.id());
    if (it == m_sib.end()) return;
    long idx = (it - m_sib.begin()) + delta;
    if (idx < 0 || idx >= (long)m_sib.size()) return;
    m_view.open(m_sib[idx]);
}
void ThreadState::advance(int preferred) {
    // preferred: 0 newer, 1 older, 2 back to list (Settings > auto-advance)
    auto it = std::find(m_sib.begin(), m_sib.end(), m_view.id());
    if (preferred != 2 && it != m_sib.end()) {
        long idx = (it - m_sib.begin()) + (preferred == 0 ? -1 : 1);
        if (idx >= 0 && idx < (long)m_sib.size()) { Id next = m_sib[idx]; m_sib.erase(it); m_view.open(next); return; }
    }
    m_app.popState();
}

void ThreadState::update(float dt) {
    m_in = approach(m_in, 1.0f, 20.0f, dt); if (m_in > 0.995f) m_in = 1;
    m_gui.update(dt); m_view.update(dt);
    if (m_view.gone()) { m_app.popState(); return; }
    UiEvent ev;
    while (m_gui.pop(ev)) {
        if (m_view.onEvent(ev)) continue;
        threadbar::handle(m_app, ev, m_view.summary(), m_label, [this] { advance(m_app.prefs.autoAdvance); }, [this] { m_app.popState(); }, [this](int d) { goTo(d); });
    }
}

bool ThreadState::handleEvents(SDL_Event& e) {
    if (fw::input::IsBackKey(e) || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) { m_app.popState(); return true; }
    if (e.type == SDL_EVENT_KEY_DOWN && !m_gui.focus() && !e.key.repeat) {
        const bool shift = e.key.mod & SDL_KMOD_SHIFT; const std::vector<Id> ids{m_view.id()};
        switch (e.key.key) {
            case SDLK_E: runAct(m_app, Act::Archive, ids, m_label, [this] { advance(m_app.prefs.autoAdvance); }); return true;
            case SDLK_3: if (shift) { runAct(m_app, Act::Trash, ids, m_label, [this] { advance(m_app.prefs.autoAdvance); }); return true; } break;
            case SDLK_R: m_app.composeReply(m_view.id(), m_view.thread().messages.empty() ? "" : m_view.thread().messages.back().id, ReplyKind::Reply); return true;
            case SDLK_A: m_app.composeReply(m_view.id(), m_view.thread().messages.empty() ? "" : m_view.thread().messages.back().id, ReplyKind::ReplyAll); return true;
            case SDLK_F: m_app.composeReply(m_view.id(), m_view.thread().messages.empty() ? "" : m_view.thread().messages.back().id, ReplyKind::Forward); return true;
            case SDLK_J: goTo(+1); return true;
            case SDLK_K: goTo(-1); return true;
            case SDLK_U: m_app.popState(); return true;
            case SDLK_S: m_app.backend->setStarred(ids, !m_view.summary().starred); return true;
            default: break;
        }
    }
    m_gui.handle(e);
    return true;                                           // full-screen: nothing underneath may react
}

void ThreadState::render(SDL_Renderer*) {
    Painter& p = m_app.painter; Ui& ui = m_app.ui; const Theme& th = ui.th;
    m_gui.beginFrame();
    const float e = easeOutCubic(m_in);
    p.push((1 - e) * 48, 0); p.pushAlpha(0.2f + 0.8f * e);
    p.fillRect(ui.screen(), th.surface);
    Rect bar{0, ui.safe.top, ui.w, 56};
    Rect body{0, ui.safe.top + 56, ui.w, ui.h - ui.safe.top - 56};
    m_view.draw(m_gui, body);
    threadbar::draw(m_app, m_gui, bar, m_view.summary(), true, !m_sib.empty());
    p.fillRect(Rect{0, 0, ui.w, ui.safe.top}, th.surface);
    p.popAlpha(); p.pop();
}

} // namespace om
