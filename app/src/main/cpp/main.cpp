// main.cpp - Ozora Mail entry point (desktop and Android share it).
#include <SDL3/SDL_main.h>
#include <cstdio>
#include <cstdlib>
#include "MailApp.h"
#include "backend/MockBackend.h"

int main(int argc, char** argv) {
    using namespace om;
    AppOptions opts; fw::AppConfig cfg; bool useMock = false;
    cfg.title = "Ozora Mail";
    cfg.windowW = 480; cfg.windowH = 860;                       // phone-shaped window on desktop; ignored on Android (fullscreen)
    cfg.resizable = true; cfg.highPixelDensity = true;
    cfg.presentation = SDL_LOGICAL_PRESENTATION_DISABLED;       // MailApp draws in dp at native pixel size (see Painter)
    cfg.initAudio = false; cfg.initAudioHelper = false;         // a mail client plays no sound
    cfg.clearColor = SDL_Color{0, 0, 0, 255};
    cfg.targetFps = 60;

    for (int i = 1; i < argc; ++i) {                            // developer switches (headless tests, screenshots)
        const std::string a = argv[i]; auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--script") opts.script = next();
        else if (a == "--out") opts.outDir = next();
        else if (a == "--scale") opts.forcedScale = (float)std::atof(next());
        else if (a == "--size") std::sscanf(next(), "%dx%d", &cfg.windowW, &cfg.windowH);
        else if (a == "--now") opts.nowOverride = std::atoll(next());
        else if (a == "--mock") useMock = true;
        else if (a == "--ca") opts.caFile = next();
        else if (a == "--host") opts.host = next();
        else if (a == "--ports") opts.port = next();
        else if (a == "--frames") cfg.maxFrames = std::atoi(next());
    }
    if (opts.nowOverride) time::setNowOverride(opts.nowOverride);   // before the backend seeds its demo data
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");        // deliver the Back button as a key event instead of closing the activity

    // Real server by default (mail.ozorastudio.in); `--mock` runs the in-memory demo data instead.
    MailApp app(cfg, useMock ? std::unique_ptr<MailBackend>(std::make_unique<MockBackend>()) : nullptr, opts);
    if (!app.init()) { std::fprintf(stderr, "OzoraMail: init failed: %s\n", SDL_GetError()); return 1; }
    return app.run();
}
