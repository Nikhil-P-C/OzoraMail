// MailApp.h - the application object (fw::App subclass). Owns the shared services every screen uses: the painter, the
// menu look, the backend, and the navigation helpers.
#pragma once
#include <functional>
#include <memory>
#include "backend/MailBackend.h"
#include "fw/core/App.h"
#include "ui/Gui.h"
#include "ui/Look.h"
#include "ui/Painter.h"

namespace om {

class Toast;
struct DevScript;

struct AppOptions {
    float forcedScale = 0;               // 0 = use the display scale; >0 = pixels per dp (tests)
    time::Epoch nowOverride = 0;
    std::string script;                  // automation script (tests / screenshots)
    std::string outDir = ".";
};

// What the current window looks like, in dp. Updated every frame; screens lay themselves out from it.
struct View {
    float w = 0, h = 0;
    float safeT = 0, safeB = 0, safeL = 0, safeR = 0;       // notch / gesture-bar insets
    float gutter() const { return w < 480 ? 16.0f : 24.0f; }
    float colW() const { return std::min(w - safeL - safeR - 2 * gutter(), 720.0f); }       // the centred content column (like the site's max-width)
    float colX() const { return safeL + (w - safeL - safeR - colW()) * 0.5f; }
};

class MailApp : public fw::App {
public:
    MailApp(const fw::AppConfig& cfg, std::unique_ptr<MailBackend> backend, AppOptions opts = {});
    ~MailApp() override;

    Painter painter;
    Look look;
    View view;
    std::unique_ptr<MailBackend> backend;
    AppOptions opts;

    // ---- navigation ----
    void openThread(const Id& id, Folder from);
    void compose(Draft init);
    void reply(const Id& threadId);
    void back();                                              // Esc / Android back on the root screen: send the app to the background

    // ---- shared behaviour ----
    void toast(const std::string& msg, const std::string& action = "", std::function<void()> onAction = {}, float seconds = 4.0f);
    // run `fn` on the threads, then offer "UNDO" (restores the folders they were in)
    void move(const std::vector<Id>& ids, const std::string& msg, const std::function<void(MailBackend&)>& fn);
    Draft makeReply(const Thread& t) const;

    // selection that survives opening a thread or compose (the mailbox screen reads/writes it)
    Id    scope = PERSONAL;
    Folder folder = Folder::Inbox;

protected:
    void onStart() override;
    void onFrameBegin(float dt) override;

private:
    Toast* m_toast = nullptr;
    std::unique_ptr<DevScript> m_script;
    float m_sinceStart = 0;
};

} // namespace om
