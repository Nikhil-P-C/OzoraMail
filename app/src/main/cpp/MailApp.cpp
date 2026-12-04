#include "MailApp.h"
#include <cstdio>
#include <cstdlib>
#include "screens/ComposeState.h"
#include "screens/InboxState.h"
#include "screens/Overlays.h"
#include "screens/SearchState.h"
#include "screens/SettingsState.h"
#include "screens/ThreadState.h"

namespace om {

// ============================================================ automation (dev tool) ======================================
// Script lines:  wait N | click X Y | longpress X Y | drag X1 Y1 X2 Y2 [steps] | scroll X Y DY | key NAME | text STR | shot NAME |
//                theme light|dark | size W H | quit        (coordinates are dp)
struct ShotOverlay : fw::State {
    ShotOverlay(MailApp& a, std::string p) : app(a), path(std::move(p)) {}
    void render(SDL_Renderer* r) override {
        if (done) return;
        done = true;
        if (SDL_Surface* s = SDL_RenderReadPixels(r, nullptr)) { SDL_SaveBMP(s, path.c_str()); SDL_DestroySurface(s); std::printf("shot %s\n", path.c_str()); }
        app.popOverlay();
    }
    MailApp& app; std::string path; bool done = false;
};

struct ScriptRunner {
    struct Item { int delay = 0; int kind = 0; SDL_Event ev{}; std::string s; float a = 0, b = 0; };   // kind 0=event 1=shot 2=theme 3=size 4=quit
    std::vector<Item> items; size_t pos = 0; int wait = 0;

    void load(const std::string& text, float scale, float density) {
        auto mouse = [&](Uint32 type, float x, float y, bool btn) {
            Item it; it.ev.type = type; const float k = scale / density;
            if (type == SDL_EVENT_MOUSE_MOTION) { it.ev.motion.x = x * k; it.ev.motion.y = y * k; it.ev.motion.which = 1; }
            else { it.ev.button.x = x * k; it.ev.button.y = y * k; it.ev.button.button = SDL_BUTTON_LEFT; it.ev.button.down = btn; it.ev.button.clicks = 1; it.ev.button.which = 1; }
            return it;
        };
        for (const std::string& raw : split(text, '\n')) {
            std::string line = trim(raw); if (line.empty() || line[0] == '#') continue;
            size_t sp = line.find(' '); std::string cmd = sp == std::string::npos ? line : line.substr(0, sp), rest = sp == std::string::npos ? "" : trim(line.substr(sp + 1));
            float v[6] = {0, 0, 0, 0, 0, 0}; int n = std::sscanf(rest.c_str(), "%f %f %f %f %f", &v[0], &v[1], &v[2], &v[3], &v[4]);
            if (cmd == "wait") { Item it; it.kind = 5; it.delay = (int)v[0]; items.push_back(it); }
            else if (cmd == "click" || cmd == "longpress") {
                items.push_back(mouse(SDL_EVENT_MOUSE_MOTION, v[0], v[1], false));
                Item d = mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, v[0], v[1], true); d.delay = cmd == "longpress" ? 40 : 3; items.push_back(d);
                Item u = mouse(SDL_EVENT_MOUSE_BUTTON_UP, v[0], v[1], false); items.push_back(u);
                Item w; w.kind = 5; w.delay = 6; items.push_back(w);
            } else if (cmd == "drag") {
                int steps = n >= 5 ? (int)v[4] : 12;
                items.push_back(mouse(SDL_EVENT_MOUSE_MOTION, v[0], v[1], false));
                Item d = mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, v[0], v[1], true); d.delay = 1; items.push_back(d);
                for (int i = 1; i <= steps; ++i) { Item m = mouse(SDL_EVENT_MOUSE_MOTION, lerpf(v[0], v[2], (float)i / steps), lerpf(v[1], v[3], (float)i / steps), false); m.delay = 1; items.push_back(m); }
                Item u = mouse(SDL_EVENT_MOUSE_BUTTON_UP, v[2], v[3], false); u.delay = 1; items.push_back(u);
                Item w; w.kind = 5; w.delay = 8; items.push_back(w);
            } else if (cmd == "scroll") {
                Item it; it.ev.type = SDL_EVENT_MOUSE_WHEEL; it.ev.wheel.mouse_x = v[0] * scale / density; it.ev.wheel.mouse_y = v[1] * scale / density; it.ev.wheel.y = v[2]; it.delay = 1; items.push_back(it);
                Item w; w.kind = 5; w.delay = 20; items.push_back(w);
            } else if (cmd == "key") {
                Item it; it.ev.type = SDL_EVENT_KEY_DOWN; it.ev.key.down = true; std::string k = lower(rest);
                if (startsWith(k, "ctrl+")) { it.ev.key.mod = SDL_KMOD_LCTRL; k = k.substr(5); }
                if (k == "escape") it.ev.key.key = SDLK_ESCAPE; else if (k == "back") it.ev.key.key = SDLK_AC_BACK; else if (k == "enter") it.ev.key.key = SDLK_RETURN;
                else if (k == "backspace") it.ev.key.key = SDLK_BACKSPACE; else if (k == "tab") it.ev.key.key = SDLK_TAB; else if (k == "left") it.ev.key.key = SDLK_LEFT;
                else if (k == "right") it.ev.key.key = SDLK_RIGHT; else if (k == "down") it.ev.key.key = SDLK_DOWN; else if (k == "up") it.ev.key.key = SDLK_UP;
                else if (k.size() == 1) it.ev.key.key = (SDL_Keycode)k[0];
                it.delay = 1; items.push_back(it);
                Item w; w.kind = 5; w.delay = 4; items.push_back(w);
            } else if (cmd == "text") {
                Item it; it.ev.type = SDL_EVENT_TEXT_INPUT; it.s = rest; it.delay = 1; items.push_back(it);
                Item w; w.kind = 5; w.delay = 4; items.push_back(w);
            } else if (cmd == "shot") { Item it; it.kind = 1; it.s = rest; it.delay = 8; items.push_back(it); }
            else if (cmd == "theme") { Item it; it.kind = 2; it.s = rest; items.push_back(it); }
            else if (cmd == "size") { Item it; it.kind = 3; it.a = v[0]; it.b = v[1]; items.push_back(it); }
            else if (cmd == "quit") { Item it; it.kind = 4; it.delay = 4; items.push_back(it); }
        }
    }

    void tick(MailApp& app) {
        if (wait > 0) { --wait; return; }
        while (pos < items.size()) {
            Item& it = items[pos++];
            if (it.kind == 5) { wait = it.delay; return; }
            switch (it.kind) {
                case 0: { SDL_Event e = it.ev; if (e.type == SDL_EVENT_TEXT_INPUT) e.text.text = it.s.c_str(); SDL_PushEvent(&e); break; }
                case 1: app.pushOverlay(std::make_unique<ShotOverlay>(app, app.opts.outDir + "/" + it.s + ".bmp")); break;
                case 2: app.prefs.themeMode = it.s == "dark" ? (int)ThemeMode::Dark : (int)ThemeMode::Light; app.requestResolveTheme(); break;
                case 3: SDL_SetWindowSize(app.window(), (int)it.a, (int)it.b); wait = 3; return;
                case 4: app.quit(); return;
            }
            if (it.delay > 0) { wait = it.delay; return; }      // delay = frames to wait after this item (one frame per drag step)
        }
    }
};

// ============================================================ MailApp ====================================================
MailApp::MailApp(const fw::AppConfig& cfg, std::unique_ptr<MailBackend> be, AppOptions o)
    : fw::App(cfg), painter(assets()), ui(painter), backend(std::move(be)), opts(std::move(o)) {}
MailApp::~MailApp() = default;

void MailApp::onStart() {
#ifndef __ANDROID__
    if (const char* base = SDL_GetBasePath()) assets().setRoot(std::string(base) + "assets/");   // desktop: assets are copied next to the executable
#endif
    prefs.load();
    if (opts.nowOverride) time::setNowOverride(opts.nowOverride);
    backend->setUndoWindow(prefs.undoSeconds);
    auto snack = std::make_unique<SnackbarOverlay>(*this);
    m_snack = snack.get();
    pushOverlay(std::move(snack));
    pushState(std::make_unique<InboxState>(*this));
    if (!opts.script.empty()) {
        size_t n = 0; char* data = (char*)SDL_LoadFile(opts.script.c_str(), &n);
        if (data) {
            m_script = std::make_unique<ScriptRunner>();
            SDL_Window* w = window(); float pd = SDL_GetWindowPixelDensity(w); if (pd <= 0) pd = 1;
            int pw = 0, ph = 0; SDL_GetRenderOutputSize(renderer(), &pw, &ph); (void)ph;
            float scale = opts.forcedScale > 0 ? opts.forcedScale : std::max(1.0f, SDL_GetWindowDisplayScale(w));
            m_script->load(std::string(data, n), scale, pd);
            SDL_free(data);
        }
    }
}
void MailApp::onShutdown() { prefs.save(); }

void MailApp::resolveTheme() {
    bool dark = prefs.themeMode == (int)ThemeMode::Dark || (prefs.themeMode == (int)ThemeMode::System && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
    ui.th = dark ? Theme::darkTheme() : Theme::light();
    m_themeDirty = false;
}

void MailApp::onFrameBegin(float dt) {
    m_sinceStart += dt;
    int pw = 0, ph = 0; SDL_GetRenderOutputSize(renderer(), &pw, &ph);
    SDL_Window* w = window();
    float scale = opts.forcedScale > 0 ? opts.forcedScale : SDL_GetWindowDisplayScale(w);
    if (scale < 1.0f) scale = 1.0f;
    fw::Settings::get().logicalW = pw; fw::Settings::get().logicalH = ph;        // fw::input maps touch coordinates through these
    painter.beginFrame(renderer(), scale, pw, ph);
    ui.w = pw / scale; ui.h = ph / scale; ui.now = time::now(); ui.time += dt;
    ui.safe = {};
    SDL_Rect sa{0, 0, 0, 0}; int ww = 0, wh = 0; SDL_GetWindowSize(w, &ww, &wh);
    if (opts.forcedScale <= 0 && SDL_GetWindowSafeArea(w, &sa) && sa.w > 0 && ww > 0) {
        const float k = (float)pw / ww / scale;
        ui.safe.left = sa.x * k; ui.safe.top = sa.y * k; ui.safe.right = (ww - sa.x - sa.w) * k; ui.safe.bottom = (wh - sa.y - sa.h) * k;
    }
    if (m_themeDirty || ((int)(m_sinceStart * 2) != (int)((m_sinceStart - dt) * 2) && prefs.themeMode == (int)ThemeMode::System)) resolveTheme();
    backend->tick(dt);
    if (m_script) m_script->tick(*this);
}

bool MailApp::onEvent(SDL_Event& e) {
    if (e.type == SDL_EVENT_SYSTEM_THEME_CHANGED) m_themeDirty = true;
    return false;
}

void MailApp::back() { SDL_MinimizeWindow(window()); }

// ---- navigation --------------------------------------------------------------------------------------------------------
void MailApp::openThread(const Id& id, const std::vector<Id>& sib) { pushState(std::make_unique<ThreadState>(*this, id, sib)); }
void MailApp::compose(Draft init, bool focusBody) { pushState(std::make_unique<ComposeState>(*this, std::move(init), focusBody)); }
void MailApp::editDraft(const Id& draftId) { Draft d; if (backend->getDraft(draftId, d)) compose(d, true); }
void MailApp::openSearch(const std::string& q) { pushState(std::make_unique<SearchState>(*this, q)); }
void MailApp::openSettings(int page) { pushState(std::make_unique<SettingsState>(*this, page)); }
void MailApp::showModal(std::unique_ptr<Modal> m) { pushOverlay(std::move(m)); }
void MailApp::composeReply(const Id& threadId, const Id& messageId, ReplyKind kind) {
    Thread t; if (!backend->getThread(threadId, t)) return;
    for (const Message& m : t.messages) if (m.id == messageId) { compose(makeReply(t, m, kind), true); return; }
    if (!t.messages.empty()) compose(makeReply(t, t.messages.back(), kind), true);
}

// ---- shared behaviour --------------------------------------------------------------------------------------------------
void MailApp::snack(const std::string& msg, const std::string& action, std::function<void()> cb, float seconds) {
    if (m_snack) m_snack->show(msg, action, std::move(cb), seconds);
}
float MailApp::snackInset() const { return m_snack ? m_snack->visibleHeight() : 0; }

void MailApp::act(const std::vector<Id>& ids, const std::string& msg, const std::function<void(MailBackend&)>& fn) {
    auto snap = backend->snapshot(ids);
    fn(*backend);
    snack(msg, "Undo", [this, snap] { backend->restore(snap); });
}

void MailApp::applySignature(Draft& d) const {
    if (prefs.signatureOn && !trim(prefs.signature).empty()) d.body += "\n\n-- \n" + prefs.signature;
}

static std::string withPrefix(const std::string& s, const std::string& pre) {
    std::string l = lower(s); std::string p = lower(pre);
    return startsWith(l, p) ? s : pre + s;
}
static bool isMe(const Person& p, const std::string& email) { return lower(p.email) == lower(email); }

Draft MailApp::makeReply(const Thread& t, const Message& m, ReplyKind kind) const {
    const Account acc = backend->accounts()[backend->currentAccount()];
    const Person me{acc.name, acc.email};
    Draft d; d.from = me; d.threadId = t.s.id; d.inReplyToMessage = m.id;
    std::string sub = t.messages.empty() ? t.s.subject : t.messages.front().subject;
    if (kind == ReplyKind::Forward) {
        d.threadId.clear(); d.subject = withPrefix(sub, "Fwd: "); d.attachments = m.attachments;
        std::string toLine; for (size_t i = 0; i < m.to.size(); ++i) toLine += (i ? ", " : "") + m.to[i].full();
        d.body = "\n\n";
        if (prefs.signatureOn && !trim(prefs.signature).empty()) d.body += "-- \n" + prefs.signature + "\n\n";
        d.body += "---------- Forwarded message ---------\nFrom: " + m.from.full() + "\nDate: " + time::fullDate(m.date) + "\nSubject: " + m.subject + "\nTo: " + toLine + "\n\n" + m.body;
        return d;
    }
    d.subject = withPrefix(sub, "Re: ");
    if (isMe(m.from, acc.email)) d.to = m.to; else d.to.push_back(m.from);
    if (kind == ReplyKind::ReplyAll) {
        auto addUnique = [&](std::vector<Person>& dst, const Person& p) {
            if (isMe(p, acc.email)) return;
            for (auto& x : d.to) if (isMe(x, p.email)) return;
            for (auto& x : dst) if (isMe(x, p.email)) return;
            dst.push_back(p);
        };
        for (auto& p : m.to) addUnique(d.to, p);
        for (auto& p : m.cc) addUnique(d.cc, p);
    }
    d.body = "\n\n";
    if (prefs.signatureOn && !trim(prefs.signature).empty()) d.body += "-- \n" + prefs.signature + "\n\n";
    d.body += "On " + time::quoteHeader(m.date) + " " + m.from.full() + " wrote:\n";
    for (const std::string& line : split(m.body, '\n')) d.body += (startsWith(line, ">") ? ">" : "> ") + line + "\n";
    return d;
}

void MailApp::sendDraft(const Draft& d, time::Epoch sendAt) {
    const Id mid = backend->send(d, sendAt);
    if (sendAt > ui.now) { snack("Scheduled for " + time::snoozeLabel(sendAt, ui.now)); (void)mid; return; }
    if (prefs.undoSeconds <= 0) { snack("Message sent"); return; }
    snack("Message sent", "Undo", [this, mid, d] { if (backend->undoSend(mid)) { Draft x = d; x.id.clear(); compose(x, true); } else snack("Too late to undo"); },
          (float)std::max(4, prefs.undoSeconds));
}

} // namespace om
