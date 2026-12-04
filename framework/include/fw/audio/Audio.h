// fw/audio/Audio.h - sound effects + streamed music on top of SDL3_mixer.
//
//   audio.load("jump", "sfx/jump.wav");          // decoded once, kept in RAM
//   audio.play("jump");                          // fire and forget, uses a pooled track
//   audio.play("jump", 0.8f, 1.2f);              // gain, pitch ratio
//   audio.playAt("hit", camX, camY, srcX, srcY); // positional: pans/attenuates by distance from the listener
//   audio.playMusic("music/theme.ogg");          // streamed, loops; same file again = no restart
//   audio.fadeOutMusic(800);
//
// Volumes come from fw::Settings (master / music / sfx). Call applyVolumes() after changing them; fw::App does it for
// you every frame the values differ.
//
// Built without SDL3_mixer (FW_WITH_MIXER=0) every method is a harmless no-op that returns false/0.
#pragma once
#include <SDL3/SDL.h>
#include <string>
#include <unordered_map>
#include <vector>

#include "fw/audio/HearingFx.h"

#ifndef FW_WITH_MIXER
#define FW_WITH_MIXER 1
#endif

#if FW_WITH_MIXER
  #include <SDL3_mixer/SDL_mixer.h>
#else
  struct MIX_Mixer; struct MIX_Audio; struct MIX_Track;
#endif

namespace fw {

class Audio {
public:
    static constexpr int   SFX_VOICES = 24;       // simultaneous sound effects; extra ones are dropped
    static constexpr float PIXELS_PER_UNIT = 150.0f; // distance scale for playAt()

    bool init(MIX_Mixer* mixer);
    void shutdown();
    bool ready() const { return m_mixer != nullptr; }

    // ---- sound effects ----
    bool load(const std::string& name, const std::string& path, bool predecode = true);
    bool has(const std::string& name) const { return m_sounds.count(name) != 0; }
    void play(const std::string& name, float gain = 1.0f, float pitch = 1.0f);
    void playAt(const std::string& name, float listenerX, float listenerY, float srcX, float srcY, float gain = 1.0f);
    // plays only when no voice of this sound is still running (footsteps, looping-ish effects)
    bool playIfIdle(const std::string& name, float gain = 1.0f);
    unsigned durationMs(const std::string& name) const;

    // ---- music (one stream at a time) ----
    bool playMusic(const std::string& path, float gain = 1.0f);
    void fadeOutMusic(unsigned ms);
    void stopMusic();
    bool musicPlaying() const;
    const std::string& musicPath() const { return m_musicPath; }

    // ---- global ----
    void setPitchRatio(float ratio);     // whole mix speed/pitch, clamped to 0.25..2 (slow-motion effects)
    void applyVolumes();                 // push fw::Settings volumes to the mixer / music track
    HearingFx& hearing() { return m_hearing; }   // muffle / heartbeat / boom DSP on the final mix

private:
    struct Voice { MIX_Track* track = nullptr; MIX_Audio* audio = nullptr; };   // audio = what it last played
    Voice* acquireVoice();
    static void postMixThunk(void* user, MIX_Mixer*, const SDL_AudioSpec* spec, float* pcm, int samples);

    MIX_Mixer* m_mixer = nullptr;
    std::unordered_map<std::string, MIX_Audio*> m_sounds;
    std::vector<Voice> m_pool;

    MIX_Track*  m_musicTrack = nullptr;
    MIX_Audio*  m_musicAudio = nullptr;
    std::string m_musicPath;
    float       m_musicGain = 1.0f;

    HearingFx m_hearing;
};

} // namespace fw
