// fw/core/Settings.h - process-wide runtime settings that framework modules read.
//
// Plain data on purpose: the application (or its options menu) writes the fields, the framework reads them.
//   * logicalW/H      the fixed logical resolution (set by fw::App from AppConfig); input maps window pixels to it.
//   * master/music/sfxVolume   0..1 gains used by fw::Audio.
//   * updateOnlyTopState       true  -> only the top screen of the state stack is updated each frame
//                              false -> every screen on the stack is updated.
//   * debug           free flag for debug drawing, nothing in the framework depends on it.
#pragma once

namespace fw {

struct Settings {
    int   logicalW = 1280;
    int   logicalH = 720;

    float masterVolume = 1.0f;
    float musicVolume  = 1.0f;
    float sfxVolume    = 1.0f;

    bool  updateOnlyTopState = true;
    bool  debug = false;

    static Settings& get() { static Settings s; return s; }
};

} // namespace fw
