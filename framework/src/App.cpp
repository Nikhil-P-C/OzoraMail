// fw/core/App.cpp
#include "fw/core/App.h"
#include "fw/core/Log.h"
#include "fw/core/PerfStats.h"

#if FW_WITH_TTF
  #include <SDL3_ttf/SDL_ttf.h>
#endif

namespace fw {

App::App(AppConfig config) : m_config(std::move(config)) {
    Settings& s = Settings::get();
    s.logicalW = m_config.logicalW;
    s.logicalH = m_config.logicalH;
}

App::~App() { shutdown(); }

bool App::init() {
    if (m_initialised) return true;

    Uint32 sdlFlags = SDL_INIT_VIDEO;
    if (m_config.openGamepads) sdlFlags |= SDL_INIT_GAMEPAD;
    if (!SDL_Init(sdlFlags)) FW_LOGE("SDL_Init failed: %s", SDL_GetError());

#if FW_WITH_MIXER
    if (m_config.initAudio && !MIX_Init()) FW_LOGE("MIX_Init failed: %s", SDL_GetError());
#endif
#if FW_WITH_TTF
    if (m_config.initTTF && !TTF_Init()) FW_LOGE("TTF_Init failed: %s", SDL_GetError());
#endif

    // pads that were already connected at launch fire their ADDED event during SDL_Init, before any state exists to
    // see it - open them here so SDL delivers their input from the start.
    if (m_config.openGamepads) {
        int n = 0;
        if (SDL_JoystickID* ids = SDL_GetGamepads(&n)) {
            for (int i = 0; i < n; ++i)
                if (!SDL_OpenGamepad(ids[i])) FW_LOGE("cannot open gamepad %d: %s", (int)ids[i], SDL_GetError());
            SDL_free(ids);
        }
    }

    // ---- window ----
    SDL_WindowFlags flags = 0;
    if (m_config.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
    else if (m_config.resizable) flags |= SDL_WINDOW_RESIZABLE;
    if (m_config.highPixelDensity) flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    m_window = m_config.fullscreen
        ? SDL_CreateWindow(m_config.title.c_str(), 0, 0, flags)
        : SDL_CreateWindow(m_config.title.c_str(), m_config.windowW, m_config.windowH, flags);
    if (!m_window) { FW_LOGE("window creation failed: %s", SDL_GetError()); return false; }

    // ---- renderer ----
    if (m_config.rendererPolicy == RendererPolicy::GpuWithFallback) {
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
        m_gpuDevice = SDL_CreateGPUDeviceWithProperties(props);
        SDL_DestroyProperties(props);
        if (!m_gpuDevice) FW_LOGI("no SDL_GPU device (%s), using the classic renderer", SDL_GetError());
        if (m_gpuDevice) {
            m_renderer = SDL_CreateGPURenderer(m_gpuDevice, m_window);
            if (m_renderer) FW_LOGI("GPU renderer, backend: %s", SDL_GetGPUDeviceDriver(m_gpuDevice));
            else {
                FW_LOGI("SDL_CreateGPURenderer failed: %s", SDL_GetError());
                SDL_DestroyGPUDevice(m_gpuDevice);
                m_gpuDevice = nullptr;
            }
        }
        if (!m_renderer)
            m_renderer = SDL_CreateRenderer(m_window, m_config.fallbackDriver.empty() ? nullptr : m_config.fallbackDriver.c_str());
    } else {
        m_renderer = SDL_CreateRenderer(m_window, nullptr);
    }
    if (!m_renderer) { FW_LOGE("renderer creation failed: %s", SDL_GetError()); return false; }
    FW_LOGI("renderer: %s", SDL_GetRendererName(m_renderer));

    SDL_SetRenderLogicalPresentation(m_renderer, m_config.logicalW, m_config.logicalH, m_config.presentation);
    if (m_config.enablePostProcessor)
        m_post.init(m_renderer, m_gpuDevice, m_config.logicalW, m_config.logicalH, m_config.shaderDir.c_str());

    // ---- audio / assets ----
#if FW_WITH_MIXER
    if (m_config.initAudio) {
        m_mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (!m_mixer) FW_LOGE("mixer creation failed: %s", SDL_GetError());
        else if (m_config.initAudioHelper) m_audio.init(m_mixer);
    }
#endif
    m_assets.init(m_renderer);

    m_initialised = true;
    return true;
}

void App::applyCommands(std::vector<Command>& cmds, std::vector<std::unique_ptr<State>>& stack) {
    if (cmds.empty()) return;
    // Work on a copy of the queue: onEnter()/onExit() may queue more commands, those run next frame.
    std::vector<Command> work;
    work.swap(cmds);
    for (Command& c : work) {
        if (c.type == CommandType::PUSH) {
            if (!c.state) continue;
            stack.push_back(std::move(c.state));
            stack.back()->onEnter();
        } else if (!stack.empty()) {
            stack.back()->onExit();
            stack.pop_back();
        }
    }
}

void App::handleGamepadHotplug(const SDL_Event& e) {
    if (e.type == SDL_EVENT_GAMEPAD_ADDED) {
        if (!SDL_GetGamepadFromID(e.gdevice.which) && !SDL_OpenGamepad(e.gdevice.which))
            FW_LOGE("cannot open gamepad: %s", SDL_GetError());
    } else if (e.type == SDL_EVENT_GAMEPAD_REMOVED) {
        if (SDL_Gamepad* gp = SDL_GetGamepadFromID(e.gdevice.which)) SDL_CloseGamepad(gp);
    }
}

int App::run() {
    if (!m_initialised && !init()) return 1;

    onStart();

    Settings& settings = Settings::get();
    audio().applyVolumes();
    float lastMaster = settings.masterVolume, lastMusic = settings.musicVolume;

    Uint64 lastTime = SDL_GetTicks();
    const Uint64 frameDelay = m_config.targetFps > 0 ? 1000 / (Uint64)m_config.targetFps : 0;

    while (m_running) {
        PerfStats::get().beginFrame();

        const Uint64 now = SDL_GetTicks();
        float dt = (float)(now - lastTime) / 1000.0f;
        lastTime = now;
        if (dt > m_config.maxDelta) dt = m_config.maxDelta;

        if (settings.masterVolume != lastMaster || settings.musicVolume != lastMusic) {
            m_audio.applyVolumes();
            lastMaster = settings.masterVolume;
            lastMusic  = settings.musicVolume;
        }

        onFrameBegin(dt);
        applyCommands(m_stateCmds, m_states);
        applyCommands(m_overlayCmds, m_overlays);

        // ---- render ----
        SDL_SetRenderDrawColor(m_renderer, m_config.clearColor.r, m_config.clearColor.g, m_config.clearColor.b, m_config.clearColor.a);
        SDL_RenderClear(m_renderer);
        {
            PerfStats::Scope t(PerfStats::RENDER_STATES);
            for (auto& s : m_states) s->render(m_renderer);
        }
        {
            PerfStats::Scope t(PerfStats::RENDER_OVERLAYS);
            for (auto& s : m_overlays) s->render(m_renderer);
        }
        {
            PerfStats::Scope t(PerfStats::PRESENT);
            SDL_RenderPresent(m_renderer);
        }

        // ---- events ----
        {
            PerfStats::Scope t(PerfStats::EVENTS);
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (m_config.openGamepads) handleGamepadHotplug(e);
                if (e.type == SDL_EVENT_QUIT && m_config.quitOnWindowClose) { m_running = false; continue; }
                if (onEvent(e)) continue;
                for (auto it = m_overlays.rbegin(); it != m_overlays.rend(); ++it)
                    if ((*it)->handleEvents(e)) goto eventDone;
                for (auto it = m_states.rbegin(); it != m_states.rend(); ++it)
                    if ((*it)->handleEvents(e)) break;
                eventDone:;
            }
        }

        // ---- update ----
        {
            PerfStats::Scope t(PerfStats::UPDATE);
            for (auto& s : m_overlays) s->update(dt);
            if (settings.updateOnlyTopState) {
                if (!m_states.empty()) m_states.back()->update(dt);
            } else {
                for (auto& s : m_states) s->update(dt);
            }
        }

        ++m_frame;
        if (m_config.maxFrames > 0 && m_frame >= m_config.maxFrames) m_running = false;

        PerfStats::get().endWork();
        const Uint64 spent = SDL_GetTicks() - now;
        if (spent < frameDelay) {
            PerfStats::Scope t(PerfStats::SLEEP);
            SDL_Delay((Uint32)(frameDelay - spent));
        }
    }

    onShutdown();
    shutdown();
    return 0;
}

void App::shutdown() {
    if (!m_initialised) return;
    m_initialised = false;

    // states first: they may own textures / tracks that need the renderer and mixer to still exist
    m_overlayCmds.clear();
    m_stateCmds.clear();
    while (!m_overlays.empty()) { m_overlays.back()->onExit(); m_overlays.pop_back(); }
    while (!m_states.empty())   { m_states.back()->onExit();   m_states.pop_back(); }

    m_assets.clear();
    m_audio.shutdown();
#if FW_WITH_MIXER
    if (m_mixer) { MIX_DestroyMixer(m_mixer); m_mixer = nullptr; }
#endif
    if (m_renderer) { SDL_DestroyRenderer(m_renderer); m_renderer = nullptr; }
    if (m_gpuDevice) { SDL_DestroyGPUDevice(m_gpuDevice); m_gpuDevice = nullptr; }
    if (m_window) { SDL_DestroyWindow(m_window); m_window = nullptr; }
#if FW_WITH_TTF
    if (m_config.initTTF) TTF_Quit();
#endif
    SDL_Quit();
}

} // namespace fw
