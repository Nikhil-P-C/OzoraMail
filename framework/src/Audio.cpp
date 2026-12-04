// fw/audio/Audio.cpp
#include "fw/audio/Audio.h"
#include "fw/core/Log.h"
#include "fw/core/Settings.h"
#include <algorithm>

namespace fw {

#if FW_WITH_MIXER

void SDLCALL Audio::postMixThunk(void* user, MIX_Mixer*, const SDL_AudioSpec* spec, float* pcm, int samples) {
    static_cast<Audio*>(user)->m_hearing.process(pcm, samples, spec->channels, spec->freq);
}

bool Audio::init(MIX_Mixer* mixer) {
    if (!mixer) return false;
    m_mixer = mixer;
    m_pool.assign(SFX_VOICES, Voice{});
    MIX_SetPostMixCallback(m_mixer, &Audio::postMixThunk, this);
    applyVolumes();
    return true;
}

void Audio::shutdown() {
    // The mixer owns tracks and audio objects; destroying the mixer (done by fw::App) releases them all.
    m_sounds.clear();
    m_pool.clear();
    m_musicTrack = nullptr;
    m_musicAudio = nullptr;
    m_musicPath.clear();
    m_mixer = nullptr;
}

bool Audio::load(const std::string& name, const std::string& path, bool predecode) {
    if (!m_mixer) return false;
    SDL_IOStream* io = SDL_IOFromFile(path.c_str(), "rb");
    if (!io) { FW_LOGE("audio: cannot open %s (%s)", path.c_str(), SDL_GetError()); return false; }
    // closeio = true: SDL_mixer closes the stream itself, on success and on failure.
    MIX_Audio* a = MIX_LoadAudio_IO(m_mixer, io, predecode, true);
    if (!a) { FW_LOGE("audio: cannot decode %s (%s)", path.c_str(), SDL_GetError()); return false; }
    auto it = m_sounds.find(name);
    if (it != m_sounds.end()) MIX_DestroyAudio(it->second);
    m_sounds[name] = a;
    return true;
}

Audio::Voice* Audio::acquireVoice() {
    if (!m_mixer) return nullptr;
    for (Voice& v : m_pool) {
        if (!v.track) {
            v.track = MIX_CreateTrack(m_mixer);          // created lazily, once, then reused forever
            if (!v.track) { FW_LOGE("audio: MIX_CreateTrack failed: %s", SDL_GetError()); return nullptr; }
            return &v;
        }
        if (!MIX_TrackPlaying(v.track)) {
            MIX_SetTrackFrequencyRatio(v.track, 1.0f);   // a pooled track may still carry an earlier pitch
            return &v;
        }
    }
    return nullptr;                                      // all voices busy: drop this sound
}

void Audio::play(const std::string& name, float gain, float pitch) {
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) return;
    Voice* v = acquireVoice();
    if (!v) return;
    v->audio = it->second;
    MIX_SetTrackAudio(v->track, it->second);
    MIX_SetTrack3DPosition(v->track, nullptr);           // pooled track may still be positional
    MIX_SetTrackFrequencyRatio(v->track, std::clamp(pitch, 0.25f, 4.0f));
    MIX_SetTrackGain(v->track, gain * Settings::get().sfxVolume);
    MIX_PlayTrack(v->track, 0);
}

void Audio::playAt(const std::string& name, float lx, float ly, float sx, float sy, float gain) {
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) return;
    Voice* v = acquireVoice();
    if (!v) return;
    v->audio = it->second;
    MIX_SetTrackAudio(v->track, it->second);
    MIX_Point3D pos{ (sx - lx) / PIXELS_PER_UNIT, -(sy - ly) / PIXELS_PER_UNIT, 0.0f };   // screen Y is down, mixer Y is up
    MIX_SetTrack3DPosition(v->track, &pos);
    MIX_SetTrackGain(v->track, gain * Settings::get().sfxVolume);
    MIX_PlayTrack(v->track, 0);
}

bool Audio::playIfIdle(const std::string& name, float gain) {
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) return false;
    for (const Voice& v : m_pool)
        if (v.track && v.audio == it->second && MIX_TrackPlaying(v.track)) return false;
    play(name, gain);
    return true;
}

unsigned Audio::durationMs(const std::string& name) const {
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !m_mixer) return 0;
    const Sint64 frames = MIX_GetAudioDuration(it->second);
    if (frames < 0) return 0;
    return (unsigned)MIX_AudioFramesToMS(it->second, frames);
}

bool Audio::playMusic(const std::string& path, float gain) {
    if (!m_mixer) return false;
    if (path.empty()) { stopMusic(); return false; }
    m_musicGain = gain;
    if (m_musicAudio && path == m_musicPath && m_musicTrack && MIX_TrackPlaying(m_musicTrack)) {
        MIX_SetTrackGain(m_musicTrack, Settings::get().musicVolume * m_musicGain);   // same file: just refresh the trim
        return true;
    }
    SDL_IOStream* io = SDL_IOFromFile(path.c_str(), "rb");
    if (!io) { FW_LOGE("audio: no music file %s (%s)", path.c_str(), SDL_GetError()); return false; }
    MIX_Audio* a = MIX_LoadAudio_IO(m_mixer, io, /*predecode*/false, /*closeio*/true);   // streamed: music is big
    if (!a) { FW_LOGE("audio: cannot decode music %s (%s)", path.c_str(), SDL_GetError()); return false; }
    if (!m_musicTrack) {
        m_musicTrack = MIX_CreateTrack(m_mixer);
        if (!m_musicTrack) { MIX_DestroyAudio(a); return false; }
    }
    MIX_StopTrack(m_musicTrack, 0);
    MIX_SetTrackAudio(m_musicTrack, a);
    if (m_musicAudio) MIX_DestroyAudio(m_musicAudio);    // the previous file is off the track now
    m_musicAudio = a;
    m_musicPath = path;
    MIX_SetTrack3DPosition(m_musicTrack, nullptr);
    MIX_SetTrackGain(m_musicTrack, Settings::get().musicVolume * m_musicGain);
    MIX_SetTrackLoops(m_musicTrack, -1);
    MIX_PlayTrack(m_musicTrack, 0);
    return true;
}

void Audio::fadeOutMusic(unsigned ms) {
    if (!m_musicTrack) return;
    if (ms == 0) { stopMusic(); return; }
    MIX_StopTrack(m_musicTrack, MIX_TrackMSToFrames(m_musicTrack, (Sint64)ms));
    m_musicPath.clear();                                  // so the same file can start again from the top
}

void Audio::stopMusic() {
    if (m_musicTrack) MIX_StopTrack(m_musicTrack, 0);
    m_musicPath.clear();
}

bool Audio::musicPlaying() const { return m_musicTrack && MIX_TrackPlaying(m_musicTrack); }

void Audio::setPitchRatio(float ratio) {
    if (m_mixer) MIX_SetMixerFrequencyRatio(m_mixer, std::clamp(ratio, 0.25f, 2.0f));
}

void Audio::applyVolumes() {
    if (!m_mixer) return;
    MIX_SetMixerGain(m_mixer, Settings::get().masterVolume);
    if (m_musicTrack) MIX_SetTrackGain(m_musicTrack, Settings::get().musicVolume * m_musicGain);
}

#else  // ---- built without SDL3_mixer: inert stubs -------------------------------------------------------------

bool Audio::init(MIX_Mixer*) { return false; }
void Audio::shutdown() {}
bool Audio::load(const std::string&, const std::string&, bool) { return false; }
Audio::Voice* Audio::acquireVoice() { return nullptr; }
void Audio::play(const std::string&, float, float) {}
void Audio::playAt(const std::string&, float, float, float, float, float) {}
bool Audio::playIfIdle(const std::string&, float) { return false; }
unsigned Audio::durationMs(const std::string&) const { return 0; }
bool Audio::playMusic(const std::string&, float) { return false; }
void Audio::fadeOutMusic(unsigned) {}
void Audio::stopMusic() {}
bool Audio::musicPlaying() const { return false; }
void Audio::setPitchRatio(float) {}
void Audio::applyVolumes() {}
void Audio::postMixThunk(void*, MIX_Mixer*, const SDL_AudioSpec*, float*, int) {}

#endif

} // namespace fw
