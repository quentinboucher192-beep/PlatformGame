#pragma once

#include <algorithm>

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/rendering/Parallax.h"

namespace cosmic {

/// An object placed in a level (platform, enemy, decor, trigger...). Its behaviour is
/// defined by `type` (see ObjectTypes) and its `props`.
struct LevelObject {
    std::string id;
    std::string type;
    std::string layer;
    Rect rect;
    float rotation = 0.0f;  // degrees
    bool flipX = false;
    int z = 0;
    Json props = Json::object();

    template <typename T>
    T prop(const char* key, const T& def) const {
        return jget<T>(props, key, def);
    }
    std::string propStr(const char* key, const std::string& def = {}) const { return jstr(props, key, def); }

    Json toJson() const;
    static LevelObject fromJson(const Json& j);
};

struct LevelLayer {
    std::string id;
    std::string name;
    int order = 0;
    bool visible = true;
    bool locked = false;
    bool foreground = false;  // drawn over the player
    Color tint = Color::white();

    Json toJson() const;
    static LevelLayer fromJson(const Json& j);
};

enum class TimerMode { Limited, Unlimited, TimeAttack, Challenge };
const char* timerModeId(TimerMode m);
const char* timerModeLabel(TimerMode m);
TimerMode timerModeFromId(const std::string& s);

/// What happens when a limited timer reaches zero.
enum class ExpireAction { GameOver, RestartCheckpoint, Continue };
const char* expireActionId(ExpireAction a);
ExpireAction expireActionFromId(const std::string& s);

enum class Medal { None = 0, Bronze, Silver, Gold, Platinum };
const char* medalName(Medal m);

/// Condition for a medal tier. Unset constraints are ignored.
struct MedalRule {
    float maxTime = 0.0f;     // seconds, 0 = no time constraint
    int maxDeaths = -1;       // -1 = no constraint
    int minCollectiblesPercent = 0;
    Json toJson() const;
    static MedalRule fromJson(const Json& j);
};

struct EventAction {
    std::string type;    // open, close, toggle, enable, disable, spawnEnemy, showText, ...
    std::string target;  // object id (or comma-separated ids)
    Json params = Json::object();
    Json toJson() const;
    static EventAction fromJson(const Json& j);
};

/// "When <source> <trigger> then <actions>".
struct LevelEvent {
    std::string id;
    std::string name;
    std::string source;   // object id, power id, "level" ...
    std::string trigger;  // enter, exit, activate, cleared, killed, levelStart, time, powerUsed, collected, bossPhase, checkpoint
    Json params = Json::object();  // e.g. {"seconds": 30} or {"phase": 2}
    bool once = true;
    float delay = 0.0f;
    std::vector<EventAction> actions;
    Json toJson() const;
    static LevelEvent fromJson(const Json& j);
};

struct CinematicStep {
    std::string type;  // camera, zoom, wait, text, dialogue, spawnPlayer, playerAnim, playerWalk, shake, flash, fade, sound, music, letterbox, focus
    float duration = 1.0f;
    bool wait = true;  // block until finished
    Json params = Json::object();
    Json toJson() const;
    static CinematicStep fromJson(const Json& j);
};

struct CinematicDef {
    std::vector<CinematicStep> steps;
    bool skippable = true;
    bool letterbox = true;
    bool empty() const { return steps.empty(); }
    Json toJson() const;
    static CinematicDef fromJson(const Json& j);
};

/// Complete description of a level (data/levels/<id>.json or user / package levels).
/// 2.184 (simulation 33): a world of a level (« Monde 2 », an underground…): a band [x, x + w] of the level, its whole
/// height, walled on both sides; the worlds are reached through portals. A level without any is one world (its bounds).
struct LevelWorld {
    std::string id;
    std::string name;
    float x = 0.0f, w = 0.0f;
};

struct LevelData {
    static constexpr int kFormatVersion = 1;

    std::string id;
    std::string name;
    std::string description;
    std::string planet;
    std::string author;
    std::string version = "1.0";
    int difficulty = 1;  // 1..5

    std::string music;
    std::string bossMusic;
    std::string ambience;

    Rect bounds{0, 0, 3200, 1200};
    float killY = 0.0f;  // 0 = bounds bottom + 64
    Color ambientLight{110, 120, 160, 255};
    std::vector<ParallaxLayerDef> background;
    Color backgroundColor{11, 15, 30, 255};

    TimerMode timerMode = TimerMode::Limited;
    float timeLimit = 600.0f;
    ExpireAction onExpire = ExpireAction::GameOver;
    float referenceTime = 180.0f;  // developer reference time ("par")
    int challengeMaxDeaths = 0;    // challenge mode: deaths allowed
    /// Damage the player receives is multiplied by this (1 = normal), shown before playing.
    float damageFactor = 1.0f;
    /// Lives for the whole level (0 = unlimited): the run ends when they are all lost.
    int lives = 0;
    /// EXTRÊME level: one life (lives 1, or the challenge mode without a death allowed) and a
    /// « course à la vérification » (progress ranking) online. Not part of the gameplay: the
    /// ranked fingerprint leaves it out.
    bool extreme = false;
    /// 2.64: the tutorial of the first launch (« Le premier envol de Nova », data/tutorial): no
    /// deadly fall (Nova comes back on her last solid ground at once), a death brings her back
    /// to the last lantern at once. Written only when set: the other levels keep their fingerprints.
    bool tutorial = false;
    /// One life only: what an extreme level requires.
    bool oneLife() const { return livesAllowed() == 1; }
    /// Lives the player really has: `lives`, or what the challenge mode allows (0 = unlimited).
    int livesAllowed() const { return lives > 0 ? lives : (timerMode == TimerMode::Challenge ? challengeMaxDeaths + 1 : 0); }
    std::array<MedalRule, 4> medals;  // bronze, silver, gold, platinum

    std::vector<std::string> startPowers;
    /// Powers the player can carry at once (0 = no limit). Picking up a tablet with every
    /// slot taken asks to replace one of them or to leave the new power where it is.
    static constexpr int kDefaultMaxPowers = 4;
    static constexpr int kMaxPowerSlots = 8;
    int maxPowers = kDefaultMaxPowers;
    /// Slots actually available: never fewer than the start powers (older levels).
    int powerSlots() const {
        if (maxPowers <= 0) return 0;
        return std::max(maxPowers, static_cast<int>(startPowers.size()));
    }
    float cameraZoom = 1.0f;
    /// 2.31: the key of each power of the level used with a key of its own (start powers,
    /// tablets and stations): power id → {"key": <keyboard / mouse binding as the settings
    /// write it>, "pad": <gamepad binding as the settings write it>}, either may be missing.
    /// Chosen in the editor (« Touches des pouvoirs »); a power without one uses its suggested
    /// key, and each player may change it for themselves (game/powers/PowerKeys.h). Not part of
    /// the gameplay: the fingerprints leave it out, so records, replays and ghosts stay valid.
    Json powerKeys = Json::object();

    std::vector<LevelLayer> layers;
    std::vector<LevelObject> objects;
    std::vector<LevelEvent> events;
    CinematicDef intro;
    CinematicDef outro;
    Json metadata = Json::object();  // free-form (editor info, thumbnails...)

    // ---------------------------------------------------------------- helpers
    LevelObject* findObject(const std::string& objId);
    const LevelObject* findObject(const std::string& objId) const;
    const LevelLayer* findLayer(const std::string& layerId) const;
    std::string nextObjectId() const;
    std::string nextEventId() const;
    int countObjects(const std::string& type) const;
    void ensureDefaultLayers();
    /// 2.165: one of the four layers ensureDefaultLayers() always puts back (so they cannot be deleted).
    static bool isDefaultLayer(const std::string& id) { return id == "bg_decor" || id == "terrain" || id == "gameplay" || id == "fg_decor"; }
    void sortLayers();
    float effectiveKillY() const { return killY != 0.0f ? killY : bounds.bottom() + 64.0f; }
    /// 2.184: the worlds, left to right, kWorldGap of void between two (written only when set: the other levels
    /// keep their fingerprints).
    std::vector<LevelWorld> worlds;
    static constexpr float kWorldGap = 256.0f;
    static constexpr size_t kMaxWorlds = 12;
    Rect worldRect(size_t i) const { return {worlds[i].x, bounds.y, worlds[i].w, bounds.h}; }
    /// The world holding `p` (its band, the gap after it included), -1 without worlds.
    int worldAt(Vec2 p) const {
        for (size_t i = 0; i < worlds.size(); ++i)
            if (i + 1 == worlds.size() || p.x < worlds[i + 1].x) return static_cast<int>(i);
        return -1;
    }

    Json toJson() const;
    static std::optional<LevelData> fromJson(const Json& j, std::string* error = nullptr);
    /// 2.143: `extreme && oneLife()` of the level fromJson would read from `j`, without reading the rest (the content's
    /// catalogue keeps it: LevelEntry::extreme). False for what is not a level's object.
    static bool extremeOneLifeIn(const Json& j);
    static LevelData makeEmpty(const std::string& id, const std::string& name, const std::string& planet);
};

/// Keys of powers as a level (`powerKeys`) or a player's file holds them, kept to what they
/// can be: an object of at most 64 powers, each {"key": short string, "pad": {"button": …} or
/// {"axis": …, "dir": ±1}}; anything else is dropped (a damaged or hostile file).
Json sanitizePowerKeys(const Json& j);

}  // namespace cosmic
