// MailApp.h - the application object (fw::App subclass). Owns the shared services every screen uses and the navigation API.
#pragma once
#include <functional>
#include <memory>
#include "backend/MailBackend.h"
#include "core/Prefs.h"
#include "fw/core/App.h"
#include "ui/Gui.h"
#include "ui/Painter.h"
#include "ui/Widgets.h"

namespace om {

class Modal;
class SnackbarOverlay;
struct ScriptRunner;

enum class ReplyKind { Reply, ReplyAll, Forward };

struct AppOptions {
    float forcedScale = 0;               // 0 = use the display scale; >0 = pixels per dp (tests)
    time::Epoch nowOverride = 0;
    std::string script;                  // automation script (tests / screenshots)
    std::string outDir = ".";
};

class MailApp : public fw::App {
public:
    MailApp(const fw::AppConfig& cfg, std::unique_ptr<MailBackend> backend, AppOptions opts = {});
    ~MailApp() override;

    Painter painter;
    Ui ui;
    Prefs prefs;
    std::unique_ptr<MailBackend> backend;
    AppOptions opts;

    // ---- navigation ----
    void openThread(const Id& id, const std::vector<Id>& siblings = {});
    void compose(Draft init, bool focusBody = false);
    void composeReply(const Id& threadId, const Id& messageId, ReplyKind kind);
    void editDraft(const Id& draftId);
    void openSearch(const std::string& initialQuery = "");
    void openSettings(int page = 0);
    void showModal(std::unique_ptr<Modal> m);
    void back();                                              // Android back / Esc on the root: leave the app to the background

    // ---- shared behaviour ----
    void snack(const std::string& msg, const std::string& action = "", std::function<void()> onAction = {}, float seconds = 4.0f);
    // snapshot -> run -> "msg  [Undo]" snackbar that restores the snapshot
    void act(const std::vector<Id>& ids, const std::string& msg, const std::function<void(MailBackend&)>& fn);
    void sendDraft(const Draft& d, time::Epoch sendAt = 0);
    Draft makeReply(const Thread& t, const Message& m, ReplyKind kind) const;
    void applySignature(Draft& d) const;
    float snackInset() const;                                // how far FABs should lift to clear a visible snackbar

    SnackbarOverlay* snackbar() const { return m_snack; }
    bool isDark() const { return ui.th.dark; }
    void requestResolveTheme() { m_themeDirty = true; }

protected:
    void onStart() override;
    void onShutdown() override;
    void onFrameBegin(float dt) override;
    bool onEvent(SDL_Event& e) override;

private:
    void resolveTheme();
    bool m_themeDirty = true;
    SnackbarOverlay* m_snack = nullptr;
    std::unique_ptr<ScriptRunner> m_script;
    float m_sinceStart = 0;
};

} // namespace om
