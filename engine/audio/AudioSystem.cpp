#include "engine/audio/AudioSystem.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <system_error>

#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "engine/core/Perf.h"
#include "engine/core/Tasks.h"

namespace cosmic {

namespace {
constexpr int kEffectTracks = 32;

void playTrack(MIX_Track* track, int loops, int fadeInMs) {
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetNumberProperty(props, MIX_PROP_PLAY_LOOPS_NUMBER, loops);
    if (fadeInMs > 0) SDL_SetNumberProperty(props, MIX_PROP_PLAY_FADE_IN_MILLISECONDS_NUMBER, fadeInMs);
    MIX_PlayTrack(track, props);
    SDL_DestroyProperties(props);
}
}  // namespace

bool AudioSystem::init() {
    owner_ = std::this_thread::get_id();  // 2.143.1: musics asked by another thread are handed here (hand)
    if (!MIX_Init()) {
        Log::warn("MIX_Init failed ({}); audio disabled", SDL_GetError());
        return false;
    }
    mixer_ = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!mixer_) {
        Log::warn("No audio device ({}); audio disabled", SDL_GetError());
        return false;
    }
    for (int i = 0; i < kEffectTracks; ++i) {
        if (MIX_Track* t = MIX_CreateTrack(mixer_)) effectTracks_.push_back(t);
    }
    for (auto& m : music_) m.track = MIX_CreateTrack(mixer_);
    ambience_ = MIX_CreateTrack(mixer_);
    setVolumes(volumes_);
    Log::info("Audio ready ({} effect voices)", effectTracks_.size());
    return true;
}

void AudioSystem::shutdown() {
    pendingMusic_.reset();
    pendingAmbience_.reset();
    durationJobs_.clear();  // 2.143.1: each length being read waited for (it uses the mixer)
    // 2.143: the sounds still loading (each waited for: a few milliseconds), then destroyed with the cache.
    for (Loading& l : loading_)
        if (auto a = takeWaiting(l.audio, "Chargement d'un son")) keep(l.path, *a, l.predecode);
    loading_.clear();
    if (mixer_) {
        MIX_StopAllTracks(mixer_, 0);
        for (auto* t : effectTracks_) MIX_DestroyTrack(t);
        effectTracks_.clear();
        for (auto& m : music_) {
            if (m.track) MIX_DestroyTrack(m.track);
            m.track = nullptr;
        }
        if (ambience_) MIX_DestroyTrack(ambience_);
        ambience_ = nullptr;
        if (preview_) MIX_DestroyTrack(preview_);
        preview_ = nullptr;
        if (previewAudio_) MIX_DestroyAudio(previewAudio_);
        previewAudio_ = nullptr;
        for (auto& [k, l] : loops_)
            if (l.track) MIX_DestroyTrack(l.track);
        loops_.clear();
        for (auto& [p, a] : cache_) MIX_DestroyAudio(a);
        cache_.clear();
        bytes_.clear();
        cachedBytes_ = 0;
        MIX_DestroyMixer(mixer_);
        mixer_ = nullptr;
    }
    MIX_Quit();
}

MIX_Audio* AudioSystem::load(const std::string& path, bool predecode) {
    if (!mixer_ || path.empty()) return nullptr;
    auto it = cache_.find(path);
    if (it != cache_.end()) return it->second;
    // 2.143: being loaded by a worker (prefetch): that loading only is waited for.
    for (auto l = loading_.begin(); l != loading_.end(); ++l) {
        if (l->path != path) continue;
        PERF_SCOPE("Chargement d'un son");
        std::optional<MIX_Audio*> got = takeWaiting(l->audio, "Chargement d'un son");
        const bool pre = l->predecode;
        loading_.erase(l);
        if (got && *got) {
            keep(path, *got, pre);
            return *got;
        }
        break;  // failed there: loaded here (and told) as before
    }
    PERF_SCOPE("Chargement d'un son");
    MIX_Audio* a = MIX_LoadAudio(mixer_, path.c_str(), predecode);
    if (!a) Log::warn("Cannot load audio {}: {}", path, SDL_GetError());
    keep(path, a, predecode);
    return a;
}

void AudioSystem::keep(const std::string& path, MIX_Audio* a, bool predecode) {
    if (auto old = cache_.find(path); old != cache_.end()) {  // loaded twice meanwhile: the first one kept
        if (a && a != old->second) MIX_DestroyAudio(a);
        return;
    }
    cache_[path] = a;
    // What it weighs: decoded, its frames; else its file, kept in memory as it is (SDL_mixer's « precache »).
    uint64_t bytes = 0;
    if (a) {
        SDL_AudioSpec spec{};
        const Sint64 frames = MIX_GetAudioDuration(a);
        if (predecode && frames > 0 && MIX_GetAudioFormat(a, &spec)) bytes = static_cast<uint64_t>(frames) * static_cast<uint64_t>(SDL_AUDIO_FRAMESIZE(spec));
        if (bytes == 0) {
            std::error_code ec;
            const auto size = std::filesystem::file_size(Paths::fromUtf8(path), ec);
            if (!ec) bytes = static_cast<uint64_t>(size);
        }
    }
    bytes_[path] = bytes;
    cachedBytes_ += bytes;
}

void AudioSystem::prefetch(const std::string& path, bool predecode) {
    if (!mixer_ || path.empty() || cache_.count(path)) return;
    for (const Loading& l : loading_)
        if (l.path == path) return;
    MIX_Mixer* mixer = mixer_;
    Loading l;
    l.path = path;
    l.predecode = predecode;
    l.audio = COSMIC_ASYNC([mixer, path, predecode] { return MIX_LoadAudio(mixer, path.c_str(), predecode); });
    loading_.push_back(std::move(l));
}

void AudioSystem::hand(Handed h) {
    std::lock_guard<std::mutex> lock(handedMutex_);
    handed_.push_back(std::move(h));
}

size_t AudioSystem::pumpPrefetch() {
    // 2.143.1: what a worker's world asked for, in its order, played here.
    std::vector<Handed> handed;
    {
        std::lock_guard<std::mutex> lock(handedMutex_);
        handed.swap(handed_);
    }
    for (const Handed& h : handed) switch (h.kind) {
            case Handed::Kind::Music: playMusic(h.play.path, h.play.fadeMs, h.play.loop); break;
            case Handed::Kind::Ambience: playAmbience(h.play.path, h.play.fadeMs); break;
            case Handed::Kind::StopMusic: stopMusic(h.play.fadeMs); break;
            case Handed::Kind::StopAmbience: stopAmbience(h.play.fadeMs); break;
        }
    for (auto l = loading_.begin(); l != loading_.end();) {
        if (!l->audio.valid() || l->audio.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            if (auto a = takeIfReady(l->audio, "Chargement d'un son"); a && *a) keep(l->path, *a, l->predecode);
            l = loading_.erase(l);  // failed: loaded (and told) when it is played, as before
        } else {
            ++l;
        }
    }
    // 2.143.1: a music or an ambience asked for, its file read meanwhile: started now (its loading failed: tried here,
    // and told, as before).
    auto loadingOf = [&](const std::string& path) {
        for (const Loading& l : loading_)
            if (l.path == path) return true;
        return false;
    };
    if (pendingMusic_ && !loadingOf(pendingMusic_->path)) {
        const PendingPlay p = *pendingMusic_;
        pendingMusic_.reset();
        startMusic(p.path, p.fadeMs, p.loop);
    }
    if (pendingAmbience_ && !loadingOf(pendingAmbience_->path)) {
        const PendingPlay p = *pendingAmbience_;
        pendingAmbience_.reset();
        startAmbience(p.path, p.fadeMs);
    }
    return loading_.size();
}

float AudioSystem::busGain(AudioBus bus) const {
    switch (bus) {
        case AudioBus::Music: return volumes_.music;
        case AudioBus::Effects: return volumes_.effects;
        case AudioBus::Ambience: return volumes_.ambience;
        case AudioBus::Interface: return volumes_.effects;
    }
    return 1.0f;
}

MIX_Track* AudioSystem::acquireEffectTrack() {
    if (effectTracks_.empty()) return nullptr;
    for (size_t i = 0; i < effectTracks_.size(); ++i) {
        size_t idx = (nextEffect_ + i) % effectTracks_.size();
        if (!MIX_TrackPlaying(effectTracks_[idx])) {
            nextEffect_ = idx + 1;
            return effectTracks_[idx];
        }
    }
    // All voices busy: steal the oldest round-robin voice.
    MIX_Track* t = effectTracks_[nextEffect_ % effectTracks_.size()];
    nextEffect_ = (nextEffect_ + 1) % effectTracks_.size();
    MIX_StopTrack(t, 0);
    return t;
}

void AudioSystem::playSound(const std::string& path, float volume, float pitch, float pan, AudioBus bus) {
    if (!mixer_) return;
    MIX_Audio* a = load(path, true);
    if (!a) return;
    MIX_Track* t = acquireEffectTrack();
    if (!t) return;
    MIX_SetTrackAudio(t, a);
    MIX_SetTrackGain(t, std::clamp(volume, 0.0f, 2.0f) * busGain(bus));
    MIX_SetTrackFrequencyRatio(t, std::clamp(pitch, 0.25f, 4.0f));
    pan = std::clamp(pan, -1.0f, 1.0f);
    MIX_StereoGains g{std::min(1.0f, 1.0f - pan), std::min(1.0f, 1.0f + pan)};
    MIX_SetTrackStereo(t, &g);
    playTrack(t, 0, 0);
}

void AudioSystem::applyMusicGain() {
    if (!mixer_) return;
    for (auto& m : music_)
        if (m.track) MIX_SetTrackGain(m.track, volumes_.music * duck_ * m.baseGain);
    if (ambience_) MIX_SetTrackGain(ambience_, volumes_.ambience);
}

void AudioSystem::playMusic(const std::string& path, int fadeMs, bool loop) {
    if (offThread()) return hand({Handed::Kind::Music, {path, fadeMs, loop}});
    if (path == musicPath_ && (loop || !musicEnded())) {
        // Same music: a paused jukebox track simply resumes.
        if (musicPaused()) resumeMusic();
        return;
    }
    musicPath_ = path;
    if (!path.empty() && onMusicStarted) onMusicStarted(path);
    if (!mixer_) return;
    pendingMusic_.reset();
    // 2.143.1 (docs/PERFORMANCE.md): a music not in memory is read by a worker (a file of several megabytes read whole
    // on the main thread, the antivirus reading it too); the one playing goes on until then (pumpPrefetch starts it).
    if (!path.empty() && !cached(path)) {
        prefetch(path, false);
        pendingMusic_ = PendingPlay{path, fadeMs, loop};
        return;
    }
    startMusic(path, fadeMs, loop);
}

void AudioSystem::startMusic(const std::string& path, int fadeMs, bool loop) {
    if (!mixer_ || path != musicPath_) return;  // another one asked for meanwhile
    MusicTrack& old = music_[activeMusic_];
    if (old.track && MIX_TrackPlaying(old.track))
        MIX_StopTrack(old.track, MIX_TrackMSToFrames(old.track, fadeMs));
    if (path.empty()) return;
    activeMusic_ = 1 - activeMusic_;
    MusicTrack& cur = music_[activeMusic_];
    MIX_Audio* a = load(path, false);
    if (!a || !cur.track) return;
    cur.path = path;
    MIX_SetTrackAudio(cur.track, a);
    applyMusicGain();
    playTrack(cur.track, loop ? -1 : 0, fadeMs);
}

void AudioSystem::pauseMusic() {
    if (mixer_ && music_[activeMusic_].track) MIX_PauseTrack(music_[activeMusic_].track);
}

void AudioSystem::resumeMusic() {
    if (mixer_ && music_[activeMusic_].track) MIX_ResumeTrack(music_[activeMusic_].track);
}

bool AudioSystem::musicPaused() const {
    return mixer_ && music_[activeMusic_].track && MIX_TrackPaused(music_[activeMusic_].track);
}

int64_t AudioSystem::musicPositionMs() const {
    MIX_Track* t = mixer_ ? music_[activeMusic_].track : nullptr;
    if (!t || musicPath_.empty()) return 0;
    Sint64 f = MIX_GetTrackPlaybackPosition(t);
    return f < 0 ? 0 : MIX_TrackFramesToMS(t, f);
}

int64_t AudioSystem::musicDurationMs() const {
    if (!mixer_ || musicPath_.empty()) return 0;
    auto it = cache_.find(musicPath_);
    if (it == cache_.end() || !it->second) return 0;
    Sint64 f = MIX_GetAudioDuration(it->second);
    return f < 0 ? 0 : MIX_AudioFramesToMS(it->second, f);
}

void AudioSystem::seekMusicMs(int64_t ms) {
    MIX_Track* t = mixer_ ? music_[activeMusic_].track : nullptr;
    if (!t) return;
    MIX_SetTrackPlaybackPosition(t, MIX_TrackMSToFrames(t, std::max<int64_t>(0, ms)));
}

int64_t AudioSystem::fileDurationMs(const std::string& path) {
    MIX_Audio* a = load(path, false);
    if (!a) return 0;
    Sint64 f = MIX_GetAudioDuration(a);
    return f < 0 ? 0 : MIX_AudioFramesToMS(a, f);
}

int64_t AudioSystem::fileDurationMsAsync(const std::string& path) {
    if (auto d = durations_.find(path); d != durations_.end()) return d->second;
    if (!mixer_ || path.empty()) return 0;
    if (auto c = cache_.find(path); c != cache_.end()) {
        const Sint64 f = c->second ? MIX_GetAudioDuration(c->second) : -1;
        return durations_[path] = f < 0 ? 0 : MIX_AudioFramesToMS(c->second, f);
    }
    if (auto j = durationJobs_.find(path); j != durationJobs_.end()) {
        if (j->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return -1;
        const std::optional<int64_t> ms = takeIfReady(j->second, "Durée d'une musique");
        durationJobs_.erase(j);
        return durations_[path] = ms ? *ms : 0;
    }
    if (!durationJobs_.empty()) return -1;  // one at a time
    MIX_Mixer* mixer = mixer_;
    durationJobs_[path] = COSMIC_ASYNC([mixer, path]() -> int64_t {
        MIX_Audio* a = MIX_LoadAudio(mixer, path.c_str(), false);
        if (!a) return 0;
        const Sint64 f = MIX_GetAudioDuration(a);
        const int64_t ms = f < 0 ? 0 : MIX_AudioFramesToMS(a, f);
        MIX_DestroyAudio(a);  // only its length kept
        return ms;
    });
    return -1;
}

bool AudioSystem::musicEnded() const {
    if (pendingMusic_) return false;  // 2.143.1: being read, not over
    MIX_Track* t = mixer_ ? music_[activeMusic_].track : nullptr;
    return t && !musicPath_.empty() && !MIX_TrackPlaying(t) && !MIX_TrackPaused(t);
}

void AudioSystem::stopMusic(int fadeMs) {
    if (offThread()) return hand({Handed::Kind::StopMusic, {{}, fadeMs, true}});
    musicPath_.clear();
    pendingMusic_.reset();
    if (!mixer_) return;
    for (auto& m : music_)
        if (m.track && MIX_TrackPlaying(m.track)) MIX_StopTrack(m.track, MIX_TrackMSToFrames(m.track, fadeMs));
}

void AudioSystem::setMusicDuck(float factor) {
    duck_ = std::clamp(factor, 0.0f, 1.0f);
    applyMusicGain();
}

void AudioSystem::playPreview(MIX_Audio* audio, AudioBus bus) {
    if (!audio) return;
    if (!mixer_) {
        MIX_DestroyAudio(audio);
        return;
    }
    if (!preview_) preview_ = MIX_CreateTrack(mixer_);
    if (!preview_) {
        MIX_DestroyAudio(audio);
        return;
    }
    MIX_StopTrack(preview_, 0);
    MIX_SetTrackAudio(preview_, audio);
    // SDL_mixer counts the references of an audio: the previous one may go now.
    if (previewAudio_) MIX_DestroyAudio(previewAudio_);
    previewAudio_ = audio;
    MIX_SetTrackGain(preview_, busGain(bus));
    playTrack(preview_, 0, 0);
}

void AudioSystem::stopPreview(int fadeMs) {
    if (mixer_ && preview_ && MIX_TrackPlaying(preview_)) MIX_StopTrack(preview_, fadeMs > 0 ? MIX_TrackMSToFrames(preview_, fadeMs) : 0);
}

bool AudioSystem::previewPlaying() const { return mixer_ && preview_ && MIX_TrackPlaying(preview_); }

int64_t AudioSystem::previewPositionMs() const {
    if (!previewPlaying()) return 0;
    Sint64 f = MIX_GetTrackPlaybackPosition(preview_);
    return f < 0 ? 0 : MIX_TrackFramesToMS(preview_, f);
}

int64_t AudioSystem::previewDurationMs() const {
    if (!mixer_ || !previewAudio_) return 0;
    Sint64 f = MIX_GetAudioDuration(previewAudio_);
    return f < 0 ? 0 : MIX_AudioFramesToMS(previewAudio_, f);
}

void AudioSystem::playAmbience(const std::string& path, int fadeMs) {
    if (offThread()) return hand({Handed::Kind::Ambience, {path, fadeMs, true}});
    if (path == ambiencePath_) return;
    ambiencePath_ = path;
    if (!path.empty() && onMusicStarted) onMusicStarted(path);
    if (!mixer_ || !ambience_) return;
    pendingAmbience_.reset();
    if (!path.empty() && !cached(path)) {  // 2.143.1: read by a worker, as a music
        prefetch(path, false);
        pendingAmbience_ = PendingPlay{path, fadeMs, true};
        return;
    }
    startAmbience(path, fadeMs);
}

void AudioSystem::startAmbience(const std::string& path, int fadeMs) {
    if (!mixer_ || !ambience_ || path != ambiencePath_) return;
    if (MIX_TrackPlaying(ambience_)) MIX_StopTrack(ambience_, 0);
    if (path.empty()) return;
    MIX_Audio* a = load(path, false);
    if (!a) return;
    MIX_SetTrackAudio(ambience_, a);
    applyMusicGain();
    playTrack(ambience_, -1, fadeMs);
}

void AudioSystem::sustainLoop(const std::string& key, const std::string& path, float volume) {
    if (!mixer_ || path.empty()) return;
    Loop& l = loops_[key];
    l.lastRefresh = SDL_GetTicks();
    if (!l.track) l.track = MIX_CreateTrack(mixer_);
    if (!l.track) return;
    MIX_SetTrackGain(l.track, std::clamp(volume, 0.0f, 2.0f) * busGain(AudioBus::Effects));
    if (l.playing && l.path == path && MIX_TrackPlaying(l.track)) return;
    MIX_Audio* a = load(path, true);
    if (!a) return;
    if (MIX_TrackPlaying(l.track)) MIX_StopTrack(l.track, 0);
    MIX_SetTrackAudio(l.track, a);
    l.path = path;
    l.playing = true;
    playTrack(l.track, -1, 60);
}

void AudioSystem::stopLoop(const std::string& key, int fadeMs) {
    auto it = loops_.find(key);
    if (it == loops_.end() || !it->second.playing || !mixer_) return;
    it->second.playing = false;
    if (it->second.track && MIX_TrackPlaying(it->second.track))
        MIX_StopTrack(it->second.track, MIX_TrackMSToFrames(it->second.track, fadeMs));
}

void AudioSystem::updateLoops() {
    uint64_t now = SDL_GetTicks();
    for (auto& [key, l] : loops_)
        if (l.playing && now - l.lastRefresh > 120) stopLoop(key);
}

void AudioSystem::stopAmbience(int fadeMs) {
    if (offThread()) return hand({Handed::Kind::StopAmbience, {{}, fadeMs, true}});
    ambiencePath_.clear();
    pendingAmbience_.reset();
    if (mixer_ && ambience_ && MIX_TrackPlaying(ambience_))
        MIX_StopTrack(ambience_, MIX_TrackMSToFrames(ambience_, fadeMs));
}

void AudioSystem::setVolumes(const AudioVolumes& v) {
    volumes_ = v;
    if (!mixer_) return;
    MIX_SetMixerGain(mixer_, std::clamp(v.master, 0.0f, 1.0f));
    applyMusicGain();
}

void AudioSystem::clearCache() {
    if (!mixer_) return;
    for (auto it = cache_.begin(); it != cache_.end();) {
        bool inUse = false;
        for (auto& m : music_)
            if (m.path == it->first) inUse = true;
        if (it->first == ambiencePath_) inUse = true;
        if (!inUse) {
            // MIX_DestroyAudio is safe while tracks play: SDL_mixer refcounts audio.
            if (it->second) MIX_DestroyAudio(it->second);
            if (auto b = bytes_.find(it->first); b != bytes_.end()) {
                cachedBytes_ -= std::min(cachedBytes_, b->second);
                bytes_.erase(b);
            }
            it = cache_.erase(it);
        } else {
            ++it;
        }
    }
}

}  // namespace cosmic
