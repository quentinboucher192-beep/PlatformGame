#pragma once

#include <SDL3_mixer/SDL_mixer.h>

#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace cosmic {

enum class AudioBus { Music, Effects, Ambience, Interface };

struct AudioVolumes {
    float master = 0.9f;
    float music = 0.7f;
    float effects = 0.8f;
    float ambience = 0.6f;
};

/// Sound effects, music with cross-fades and ambience loops on top of SDL3_mixer.
/// If no audio device is available the system stays silent but fully functional.
class AudioSystem {
public:
    bool init();
    void shutdown();
    bool available() const { return mixer_ != nullptr; }

    /// Loads (and caches) a decoded sound. `path` is an absolute file path.
    MIX_Audio* load(const std::string& path, bool predecode);

    /// Plays a one-shot effect. `pan` in [-1, 1], `pitch` as frequency ratio.
    void playSound(const std::string& path, float volume = 1.0f, float pitch = 1.0f, float pan = 0.0f,
                   AudioBus bus = AudioBus::Effects);

    /// Starts a music with a cross-fade from the current one (looping unless `loop` is false).
    void playMusic(const std::string& path, int fadeMs = 1200, bool loop = true);
    /// Jukebox (2.19): pause / resume the current music, its position and length (ms),
    /// jump to a position, and whether it has reached its end (non-looping play).
    void pauseMusic();
    void resumeMusic();
    bool musicPaused() const;
    int64_t musicPositionMs() const;
    int64_t musicDurationMs() const;
    void seekMusicMs(int64_t ms);
    bool musicEnded() const;
    /// Length of a sound file in ms (loaded and cached; 0 if unknown or no audio device).
    int64_t fileDurationMs(const std::string& path);
    /// 2.143.1: the same, never waiting: the file read by a worker (one at a time; nothing kept but its length), -1 until
    /// it is known (a list of musics fills in without a frame read whole on the main thread).
    int64_t fileDurationMsAsync(const std::string& path);
    /// 2.143.1: a music (or an ambience) asked for is read by a worker; the one playing goes on until it is there.
    bool musicLoading() const { return pendingMusic_.has_value(); }
    /// Called with the file path of each music or ambience that starts (the collection).
    std::function<void(const std::string&)> onMusicStarted;
    void stopMusic(int fadeMs = 800);
    const std::string& currentMusic() const { return musicPath_; }
    /// Temporarily lowers music (e.g. pause menu); 1 = normal.
    void setMusicDuck(float factor);
    float musicDuck() const { return duck_; }

    /// Preview (2.63, ADMINISTRATION › Assets): one sound or music heard on its own track,
    /// whatever the music and the effects do, at the volume of `bus`. `audio` comes from
    /// MIX_LoadAudio(mixer(), …), which may run on any thread (load it off the main thread);
    /// the system owns it from here (also when it cannot be played). A new preview replaces
    /// the previous one.
    void playPreview(MIX_Audio* audio, AudioBus bus);
    void stopPreview(int fadeMs = 0);
    bool previewPlaying() const;
    int64_t previewPositionMs() const;
    int64_t previewDurationMs() const;
    /// The mixer the audio of a preview is loaded for (nullptr without an audio device).
    MIX_Mixer* mixer() const { return mixer_; }

    void playAmbience(const std::string& path, int fadeMs = 1500);
    void stopAmbience(int fadeMs = 800);

    /// Sustained looping effect (charging, gliding wind, updraft): starts it if needed and
    /// sets its volume. It keeps playing only while it is refreshed: updateLoops() fades out
    /// loops that were not refreshed recently (released button, paused game, closed level).
    void sustainLoop(const std::string& key, const std::string& path, float volume);
    void stopLoop(const std::string& key, int fadeMs = 150);
    /// Called once per frame by the application.
    void updateLoops();

    void setVolumes(const AudioVolumes& v);
    /// The gain of a bus (its volume of the settings; the master volume is the mixer's): 0 mutes
    /// whatever plays on it.
    float busGain(AudioBus bus) const;
    const AudioVolumes& volumes() const { return volumes_; }

    /// Releases cached sounds that are no longer playing.
    void clearCache();
    /// 2.132 (the reports): the sounds loaded in memory now.
    size_t cachedSounds() const { return cache_.size(); }
    /// 2.143 (the reports): what they weigh — an effect decoded in full, a music kept as its file.
    uint64_t cachedBytes() const { return cachedBytes_; }

    /// 2.143 (docs/PERFORMANCE.md « Mémoire et chargements »): a sound about to be played (a raid zone being entered)
    /// loaded by a worker (MIX_LoadAudio runs on any thread), put in the cache by pumpPrefetch(); played before, it
    /// waits for that loading only. `path` is an absolute file path.
    void prefetch(const std::string& path, bool predecode = true);
    /// Each frame: the sounds loaded meanwhile put in the cache. Returns how many are still loading.
    size_t pumpPrefetch();

private:
    struct MusicTrack {
        MIX_Track* track = nullptr;
        std::string path;
        float baseGain = 1.0f;
    };
    MIX_Track* acquireEffectTrack();
    void applyMusicGain();
    // 2.143.1: a music or an ambience whose file a worker reads (prefetch), started by pumpPrefetch() once it is there.
    struct PendingPlay {
        std::string path;
        int fadeMs = 0;
        bool loop = true;
    };
    std::optional<PendingPlay> pendingMusic_, pendingAmbience_;
    // 2.143.1: a world built by a worker (a raid's simulation, a replay's loading) asks for its music there: the
    // request is handed to the thread that called init() (pumpPrefetch), never played from the worker.
    struct Handed {
        enum class Kind : uint8_t { Music, Ambience, StopMusic, StopAmbience } kind = Kind::Music;
        PendingPlay play;
    };
    std::thread::id owner_;
    std::mutex handedMutex_;
    std::vector<Handed> handed_;
    bool offThread() const { return owner_ != std::thread::id{} && std::this_thread::get_id() != owner_; }
    void hand(Handed h);
    void startMusic(const std::string& path, int fadeMs, bool loop);
    void startAmbience(const std::string& path, int fadeMs);
    bool cached(const std::string& path) const { return cache_.count(path) > 0; }
    std::unordered_map<std::string, std::future<int64_t>> durationJobs_;
    std::unordered_map<std::string, int64_t> durations_;
    void keep(const std::string& path, MIX_Audio* a, bool predecode);  // in the cache, its weight counted
    struct Loading {
        std::string path;
        bool predecode = true;
        std::future<MIX_Audio*> audio;
    };
    std::vector<Loading> loading_;  // 2.143: prefetch()
    std::unordered_map<std::string, uint64_t> bytes_;
    uint64_t cachedBytes_ = 0;

    MIX_Mixer* mixer_ = nullptr;
    std::unordered_map<std::string, MIX_Audio*> cache_;
    std::vector<MIX_Track*> effectTracks_;
    size_t nextEffect_ = 0;
    MusicTrack music_[2];
    int activeMusic_ = 0;
    MIX_Track* ambience_ = nullptr;
    struct Loop {
        MIX_Track* track = nullptr;
        std::string path;
        uint64_t lastRefresh = 0;
        bool playing = false;
    };
    std::unordered_map<std::string, Loop> loops_;
    MIX_Track* preview_ = nullptr;
    MIX_Audio* previewAudio_ = nullptr;
    std::string musicPath_;
    std::string ambiencePath_;
    AudioVolumes volumes_;
    float duck_ = 1.0f;
};

}  // namespace cosmic
