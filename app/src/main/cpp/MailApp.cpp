#include "MailApp.h"
#include <cstdio>
#include "core/Store.h"
#include "screens/ComposeState.h"
#include "screens/LoginState.h"
#include "screens/AccountsState.h"
#include "screens/MailboxState.h"
#include "screens/ThreadState.h"
#include "screens/Toast.h"
#include "screens/Banner.h"
#include "platform/Notify.h"

namespace om {

// ============================================================ automation (dev tool) ======================================
// Drives the app without a human: screenshots for review, smoke tests in CI.  Run:  ozoramail --script file.txt --out dir
//   wait N | click X Y | key NAME | text STR | shot NAME | size W H | quit        (coordinates in dp; N in frames)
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

struct DevScript {
    struct Item { int delay = 0; int kind = 0; SDL_Event ev{}; std::string s; float a = 0, b = 0; };   // kind 0=event 1=shot 3=size 4=quit 5=wait
    std::vector<Item> items; size_t pos = 0; int wait = 0;

    void load(const std::string& text, float scale, float density) {
        const float k = scale / density;
        auto mouse = [&](Uint32 type, float x, float y, bool down) {
            Item it; it.ev.type = type;
            if (type == SDL_EVENT_MOUSE_MOTION) { it.ev.motion.x = x * k; it.ev.motion.y = y * k; it.ev.motion.which = 1; }
            else { it.ev.button.x = x * k; it.ev.button.y = y * k; it.ev.button.button = SDL_BUTTON_LEFT; it.ev.button.down = down; it.ev.button.clicks = 1; it.ev.button.which = 1; }
            return it;
        };
        for (const std::string& raw : split(text, '\n')) {
            const std::string line = trim(raw); if (line.empty() || line[0] == '#') continue;
            const size_t sp = line.find(' ');
            const std::string cmd = sp == std::string::npos ? line : line.substr(0, sp), rest = sp == std::string::npos ? "" : trim(line.substr(sp + 1));
            float v[3] = {0, 0, 0}; std::sscanf(rest.c_str(), "%f %f %f", &v[0], &v[1], &v[2]);
            auto pause = [&](int n) { Item w; w.kind = 5; w.delay = n; items.push_back(w); };
            if (cmd == "wait") pause((int)v[0]);
            else if (cmd == "click") {
                items.push_back(mouse(SDL_EVENT_MOUSE_MOTION, v[0], v[1], false)); pause(2);
                Item d = mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, v[0], v[1], true); d.delay = 3; items.push_back(d);
                items.push_back(mouse(SDL_EVENT_MOUSE_BUTTON_UP, v[0], v[1], false)); pause(6);
            } else if (cmd == "hover") { items.push_back(mouse(SDL_EVENT_MOUSE_MOTION, v[0], v[1], false)); pause(6); }
            else if (cmd == "key" || cmd == "ckey") {
                Item it; it.ev.type = SDL_EVENT_KEY_DOWN; it.ev.key.down = true; std::string kname = lower(rest);
                if (cmd == "ckey") it.ev.key.mod = SDL_KMOD_LCTRL;
                if (startsWith(kname, "shift+")) { it.ev.key.mod = SDL_KMOD_LSHIFT; kname = kname.substr(6); }
                if (kname == "escape") it.ev.key.key = SDLK_ESCAPE; else if (kname == "enter") it.ev.key.key = SDLK_RETURN;
                else if (kname == "backspace") it.ev.key.key = SDLK_BACKSPACE; else if (kname == "tab") it.ev.key.key = SDLK_TAB;
                else if (kname == "left") it.ev.key.key = SDLK_LEFT; else if (kname == "right") it.ev.key.key = SDLK_RIGHT;
                else if (kname == "end") it.ev.key.key = SDLK_END; else if (kname == "down") it.ev.key.key = SDLK_DOWN; else if (kname == "up") it.ev.key.key = SDLK_UP;
                else if (kname.size() == 1) it.ev.key.key = (SDL_Keycode)kname[0];
                it.delay = 1; items.push_back(it); pause(4);
            } else if (cmd == "text") { Item it; it.ev.type = SDL_EVENT_TEXT_INPUT; it.s = rest; it.delay = 1; items.push_back(it); pause(4); }
            else if (cmd == "shot") { Item it; it.kind = 1; it.s = rest; it.delay = 8; items.push_back(it); }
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
                case 3: SDL_SetWindowSize(app.window(), (int)it.a, (int)it.b); wait = 3; return;
                case 4: app.quit(); return;
            }
            if (it.delay > 0) { wait = it.delay; return; }
        }
    }
};

// ============================================================ MailApp ====================================================
MailApp::MailApp(const fw::AppConfig& cfg, std::unique_ptr<MailBackend> be, AppOptions o)
    : fw::App(cfg), painter(assets()), backend(std::move(be)), opts(std::move(o)) {}
MailApp::~MailApp() = default;

void MailApp::onStart() {
#ifndef __ANDROID__
    if (const char* base = SDL_GetBasePath()) assets().setRoot(std::string(base) + "assets/");   // desktop: fonts are copied next to the executable
#endif
    if (opts.nowOverride) time::setNowOverride(opts.nowOverride);
    auto toastOverlay = std::make_unique<Toast>(*this);
    m_toast = toastOverlay.get();
    pushOverlay(std::move(toastOverlay));
    auto bannerOverlay = std::make_unique<Banner>(*this);
    m_banner = bannerOverlay.get();
    pushOverlay(std::move(bannerOverlay));
    platform::init();
    if (!backend) {                                              // real server: saved accounts, or the login screen
        if (store::load(m_cfg)) { applyOverrides(); backend = std::make_unique<ImapBackend>(m_cfg); attachBackend(); pushState(std::make_unique<MailboxState>(*this)); }
        else { applyOverrides(); pushState(std::make_unique<LoginState>(*this, LoginState::Personal)); }
    } else pushState(std::make_unique<MailboxState>(*this));
    if (!opts.script.empty()) {
        size_t n = 0; char* data = (char*)SDL_LoadFile(opts.script.c_str(), &n);
        if (data) {
            m_script = std::make_unique<DevScript>();
            SDL_Window* w = window(); float pd = SDL_GetWindowPixelDensity(w); if (pd <= 0) pd = 1;
            const float scale = opts.forcedScale > 0 ? opts.forcedScale : std::max(1.0f, SDL_GetWindowDisplayScale(w));
            m_script->load(std::string(data, n), scale, pd);
            SDL_free(data);
        }
    }
}

void MailApp::onFrameBegin(float dt) {
    m_sinceStart += dt;
    int pw = 0, ph = 0; SDL_GetRenderOutputSize(renderer(), &pw, &ph);
    SDL_Window* w = window();
    float scale = opts.forcedScale > 0 ? opts.forcedScale : SDL_GetWindowDisplayScale(w);
    if (scale < 1.0f) scale = 1.0f;
    fw::Settings::get().logicalW = pw; fw::Settings::get().logicalH = ph;          // fw::input maps touch coordinates through these
    painter.beginFrame(renderer(), scale, pw, ph);
    view.w = pw / scale; view.h = ph / scale;
    view.safeT = view.safeB = view.safeL = view.safeR = 0;
    SDL_Rect sa{0, 0, 0, 0}; int ww = 0, wh = 0; SDL_GetWindowSize(w, &ww, &wh);
    if (opts.forcedScale <= 0 && SDL_GetWindowSafeArea(w, &sa) && sa.w > 0 && ww > 0) {
        const float k = (float)pw / ww / scale;
        view.safeL = sa.x * k; view.safeT = sa.y * k; view.safeR = (ww - sa.x - sa.w) * k; view.safeB = (wh - sa.y - sa.h) * k;
    }
    look.update(dt);
    if (backend) {
        const std::string n = backend->takeNotice(); if (!n.empty()) toast(n, "", {}, 5.0f);
        const std::vector<Arrival> arr = backend->takeArrivals();
        if (!arr.empty() && m_notify && m_banner) m_banner->show(arr);
    }
    if (m_script) m_script->tick(*this);
}

void MailApp::refresh(bool reconnect, bool announce) {
    if (!backend) return;
    const Uint64 now = SDL_GetTicks();
    if (!reconnect && now - m_lastRefresh < 1500) return;                          // pull + button + focus events must not pile up
    m_lastRefresh = now;
    backend->refresh(reconnect);
    if (announce) toast("REFRESHING...", "", {}, 1.5f);
}

bool MailApp::onEvent(SDL_Event& e) {
    // back from the background (phone slept, app switched): the old connection is probably dead, so reconnect and sync at once
    if (e.type == SDL_EVENT_DID_ENTER_FOREGROUND) refresh(true);
    else if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) refresh(false);
    return false;
}

void MailApp::applyOverrides() {
    m_cfg.caFile = opts.caFile;
    if (!opts.host.empty()) m_cfg.imapHost = m_cfg.smtpHost = opts.host;
    if (!opts.port.empty()) { const auto p = split(opts.port, ','); m_cfg.imapPort = std::atoi(p[0].c_str()); if (p.size() > 1) m_cfg.smtpPort = std::atoi(p[1].c_str()); }
}
void MailApp::showRoot() {
    const size_t n = stateStack().size();
    for (size_t i = 0; i < n; ++i) popState();
    if (backend) pushState(std::make_unique<MailboxState>(*this)); else pushState(std::make_unique<LoginState>(*this, LoginState::Personal));
}
void MailApp::useConfig(const MailConfig& c) {
    m_cfg = c; applyOverrides();
    backend.reset();                                             // stops the old workers before the new ones start
    backend = std::make_unique<ImapBackend>(m_cfg);
    attachBackend();
    scope = PERSONAL; folder = Folder::Inbox;
    showRoot();
}
void MailApp::signedOut() { platform::setBackgroundService(false); backend.reset(); m_cfg = MailConfig{}; applyOverrides(); scope = PERSONAL; folder = Folder::Inbox; showRoot(); }
void MailApp::attachBackend() {
    m_notify = m_cfg.notify;
    backend->setArrivalHook([this](const std::vector<Arrival>&) {              // worker thread: in the background the service's watcher announces it, otherwise the banner does
        if (!m_notify) return true;
        return !platform::inForeground() && platform::hasBackgroundWatcher();
    });
    platform::setBackgroundService(m_cfg.notify);
    if (m_cfg.notify) platform::requestNotificationPermission();
}
void MailApp::setNotify(bool on) {
    m_cfg.notify = on; m_notify = on; store::save(m_cfg);
    platform::setBackgroundService(on);
    if (on) platform::requestNotificationPermission();
}
void MailApp::openMail(const Arrival& a) {
    scope = a.scope; folder = Folder::Inbox;
    showRoot();                                                  // a fresh mailbox screen on that mailbox, then the message on top of it
    openThread(a.id, Folder::Inbox);
}
void MailApp::addGroup() { if (backend) pushState(std::make_unique<LoginState>(*this, LoginState::Group)); }
void MailApp::openAccounts() { if (backend) pushState(std::make_unique<AccountsState>(*this)); }

void MailApp::back() { SDL_MinimizeWindow(window()); }

// ---- navigation ---------------------------------------------------------------------------------------------------
void MailApp::openThread(const Id& id, Folder from) { pushState(std::make_unique<ThreadState>(*this, id, from)); }
void MailApp::compose(Draft init) {
    if (init.replyToThread.empty() && init.from.email.empty()) init.scope = scope;      // a new message starts from the mailbox you are in
    pushState(std::make_unique<ComposeState>(*this, std::move(init)));
}
void MailApp::reply(const Id& threadId) {
    Thread t; if (backend->getThread(threadId, t) && !t.messages.empty()) compose(makeReply(t));
}

// ---- shared behaviour ---------------------------------------------------------------------------------------------
void MailApp::toast(const std::string& msg, const std::string& action, std::function<void()> cb, float seconds) {
    if (m_toast) m_toast->show(msg, action, std::move(cb), seconds);
}

void MailApp::move(const std::vector<Id>& ids, const std::string& msg, const std::function<void(MailBackend&)>& fn) {
    const auto before = backend->foldersOf(ids);
    fn(*backend);
    toast(msg, "UNDO", [this, ids, before] { backend->restoreFolders(ids, before); });
}

Draft MailApp::makeReply(const Thread& t) const {
    const Message& m = t.messages.back();
    const Account acc = backend->account();
    const std::string mine = lower(backend->addressOf(t.s.scope));
    Draft d; d.scope = t.s.scope; d.replyToThread = t.s.id;
    const bool fromMe = lower(m.from.email) == mine || lower(m.from.email) == lower(acc.email);
    d.to = fromMe ? m.to : std::vector<Person>{m.from};
    const std::string sub = t.s.subject;
    d.subject = startsWith(lower(sub), "re:") ? sub : "Re: " + sub;
    d.body = "\n\nOn " + time::quoteHeader(m.date) + " " + m.from.display() + " wrote:\n";
    for (const std::string& line : split(m.body, '\n')) d.body += (startsWith(line, ">") ? ">" : "> ") + line + "\n";
    return d;
}

} // namespace om
