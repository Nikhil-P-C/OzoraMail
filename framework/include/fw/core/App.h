// fw/core/App.h - the application: window, renderer, audio device, state stacks and the main loop.
//
// Minimal use:
//
//     class MyApp : public fw::App {
//     public:
//         MyApp() : fw::App(makeConfig()) {}
//     protected:
//         void onStart() override { pushState(std::make_unique<MyScreen>()); }
//     };
//     int main() { MyApp app; if(!app.init()) return 1; return app.run(); }
//
// Frame order (kept identical to the game this was extracted from):
//   1. apply queued push/pop commands          4. present
//   2. clear + render states, then overlays     5. poll events -> onEvent() -> overlays (top first) -> states (top first)
//   3. (onFrameBegin hook runs before 1)        6. update overlays, then states, then sleep to the fps target
//
// Push/pop requests are QUEUED and applied at the start of the next frame, never in the middle of an update. The state
// stack therefore does not change while a state's own update()/handleEvents() is running. Consequence: right after
// pushState() the new state is not on the stack yet, so do not read top() expecting it.
#pragma once
#include <SDL3/SDL.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "fw/core/State.h"
#include "fw/core/Settings.h"
#include "fw/gfx/PostProcessor.h"
#include "fw/audio/Audio.h"
#include "fw/assets/Assets.h"

namespace fw {

enum class RendererPolicy {
    Default,          // SDL_CreateRenderer(window, nullptr): SDL picks the best driver (works everywhere, no post-fx)
    GpuWithFallback,  // SDL_CreateGPURenderer first (enables PostProcessor), else SDL_CreateRenderer(window, fallbackDriver)
};

struct AppConfig {
    std::string title = "fw application";
    int  windowW = 1280, windowH = 720;     // ignored when fullscreen
    bool fullscreen = false;
    bool resizable  = true;
    bool highPixelDensity = false;          // request a native-resolution surface on HiDPI screens / phones (crisp text);
                                            // pair with SDL_LOGICAL_PRESENTATION_DISABLED and Settings::logicalW/H = pixel size

    int  logicalW = 1280, logicalH = 720;   // the coordinate system every state draws in
    SDL_RendererLogicalPresentation presentation = SDL_LOGICAL_PRESENTATION_LETTERBOX;

    int   targetFps = 60;
    float maxDelta  = 1.0f / 30.0f;         // dt is clamped to this so a hitch never explodes physics

    RendererPolicy rendererPolicy = RendererPolicy::Default;
    std::string    fallbackDriver;          // used by GpuWithFallback, e.g. "opengles2"; empty = SDL default
    bool           enablePostProcessor = false;
    std::string    shaderDir = "Shaders";

    bool initAudio    = true;               // create the mixer device
    bool initAudioHelper = true;            // construct fw::Audio on that mixer (disable if you drive the mixer yourself)
    bool initTTF      = true;               // TTF_Init (when built with FW_WITH_TTF)
    bool openGamepads = true;               // open pre-connected pads at start + handle hot-plug
    bool quitOnWindowClose = true;          // SDL_EVENT_QUIT ends the loop

    SDL_Color clearColor{33, 31, 48, 255};

    // 0 = run forever. N>0 = leave the loop after N frames (smoke tests / CI screenshots).
    int  maxFrames = 0;
};

enum class CommandType { PUSH, POP };

struct Command {
    CommandType type;
    std::unique_ptr<State> state;
};

class App {
public:
    explicit App(AppConfig config = {});
    virtual ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // Creates SDL subsystems, window, renderer, mixer. Returns false if the window or renderer could not be made.
    // Call once, before run().
    bool init();
    // Runs the main loop until quit(). Returns the process exit code (0 = clean).
    int  run();
    // Ask the loop to end after the current frame.
    void quit() { m_running = false; }
    bool isRunning() const { return m_running; }

    // ---- state stack (screens) --------------------------------------------------------------------------------
    void pushState(std::unique_ptr<State> s)   { m_stateCmds.push_back({CommandType::PUSH, std::move(s)}); }
    void popState()                            { m_stateCmds.push_back({CommandType::POP, nullptr}); }
    void changeState(std::unique_ptr<State> s) { popState(); pushState(std::move(s)); }

    // ---- overlay stack (HUD / controls / debug) ---------------------------------------------------------------
    void pushOverlay(std::unique_ptr<State> s)   { m_overlayCmds.push_back({CommandType::PUSH, std::move(s)}); }
    void popOverlay()                            { m_overlayCmds.push_back({CommandType::POP, nullptr}); }
    void changeOverlay(std::unique_ptr<State> s) { popOverlay(); pushOverlay(std::move(s)); }

    size_t stateCount() const   { return m_states.size(); }
    size_t overlayCount() const { return m_overlays.size(); }
    bool   statesEmpty() const  { return m_states.empty(); }
    bool   overlaysEmpty() const{ return m_overlays.empty(); }
    State* top() const          { return m_states.empty() ? nullptr : m_states.back().get(); }
    State* topOverlay() const   { return m_overlays.empty() ? nullptr : m_overlays.back().get(); }
    // Unchecked downcast of the top state. Prefer holding your own pointer; see the pitfall in the header comment.
    template<typename T> T* topAs()        { return static_cast<T*>(top()); }
    template<typename T> T* topOverlayAs() { return static_cast<T*>(topOverlay()); }

    // ---- services ---------------------------------------------------------------------------------------------
    const AppConfig& config() const { return m_config; }
    SDL_Window*    window()   const { return m_window; }
    SDL_Renderer*  renderer() const { return m_renderer; }
    SDL_GPUDevice* gpuDevice()const { return m_gpuDevice; }
    MIX_Mixer*     mixer()    const { return m_mixer; }
    PostProcessor& post()           { return m_post; }
    Audio&         audio()          { return m_audio; }
    Assets&        assets()         { return m_assets; }
    Settings&      settings()       { return Settings::get(); }
    int frameCount() const { return m_frame; }

protected:
    // ---- hooks (all optional) ---------------------------------------------------------------------------------
    virtual void onStart() {}                              // once, right before the first frame (push your first state here)
    virtual void onShutdown() {}                           // once, after the loop ends, before SDL is torn down
    virtual void onFrameBegin(float dt) { (void)dt; }      // every frame, before queued commands are applied
    virtual bool onEvent(SDL_Event& e) { (void)e; return false; }   // before dispatch; return true to swallow the event

    // Direct access for subclasses that need to patch the stacks (e.g. swap an overlay in place).
    std::vector<std::unique_ptr<State>>& stateStack()   { return m_states; }
    std::vector<std::unique_ptr<State>>& overlayStack() { return m_overlays; }
    std::vector<Command>& stateCommands()   { return m_stateCmds; }
    std::vector<Command>& overlayCommands() { return m_overlayCmds; }

private:
    void applyCommands(std::vector<Command>& cmds, std::vector<std::unique_ptr<State>>& stack);
    void handleGamepadHotplug(const SDL_Event& e);
    void shutdown();

    AppConfig m_config;
    bool m_initialised = false;
    bool m_running = true;
    int  m_frame = 0;

    SDL_Window*    m_window   = nullptr;
    SDL_Renderer*  m_renderer = nullptr;
    SDL_GPUDevice* m_gpuDevice = nullptr;
    MIX_Mixer*     m_mixer    = nullptr;

    std::vector<Command> m_stateCmds, m_overlayCmds;
    std::vector<std::unique_ptr<State>> m_states, m_overlays;

    PostProcessor m_post;
    Audio  m_audio;
    Assets m_assets;
};

} // namespace fw
