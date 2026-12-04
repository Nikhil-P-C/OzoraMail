// fw/core/Log.h - tiny leveled logger (logcat on Android, stderr elsewhere).
//
//   FW_LOGI("loaded %d sprites", n);     FW_LOGE("failed: %s", SDL_GetError());
//
// Logging is compiled out when FW_LOG_ENABLED is 0 (default: on in debug builds, off when NDEBUG is defined).
#pragma once
#include <cstdarg>
#include <cstdio>

#ifndef FW_LOG_ENABLED
  #ifdef NDEBUG
    #define FW_LOG_ENABLED 0
  #else
    #define FW_LOG_ENABLED 1
  #endif
#endif

#if defined(__ANDROID__)
  #include <android/log.h>
#endif

namespace fw::log {
    enum class Level { Info, Error };

    inline void vwrite(Level level, const char* fmt, va_list args) {
#if defined(__ANDROID__)
        __android_log_vprint(level == Level::Error ? ANDROID_LOG_ERROR : ANDROID_LOG_INFO, "fw", fmt, args);
#else
        std::fputs(level == Level::Error ? "[fw:error] " : "[fw:info]  ", stderr);
        std::vfprintf(stderr, fmt, args);
        std::fputc('\n', stderr);
#endif
    }

#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    inline void write(Level level, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        vwrite(level, fmt, args);
        va_end(args);
    }
}

#if FW_LOG_ENABLED
  #define FW_LOGI(...) ::fw::log::write(::fw::log::Level::Info,  __VA_ARGS__)
  #define FW_LOGE(...) ::fw::log::write(::fw::log::Level::Error, __VA_ARGS__)
#else
  #define FW_LOGI(...) ((void)0)
  #define FW_LOGE(...) ((void)0)
#endif
