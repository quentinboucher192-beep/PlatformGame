#pragma once

// Watching a friend who plays a raid or an online coop room (docs/online/API.md §8.7 ter, docs/RAIDS.md §45,
// docs/COOP.md §11). SOCIAL › Amis › « Regarder »: the solo run streams itself (game/online/Spectate.h); a raid
// instance (Asterion: a clan raid, a world event) or a coop room runs on a relay, and the friend's spectator watches it
// there. The server finds the room the friend plays in (never a room id from this game), gives a watch key for it
// (POST /spectate/{id}/room, renewed every few seconds while the friendship allows it) and a socket that only receives
// the game (NetCoopLink::kWatcherSeat): this game re-simulates it from the relay's history as a raid's spectator does.
// It never sends an input, never takes a seat; the players watched are never told. LAN coop has no server: never.
//
// This file is the logic of the screen (ui/screens/RoomSpectateScene.cpp), without display: the server's answer read
// (never trusted: bounded, checked), whom the camera may follow, what is said of what the friend plays, why it ends.

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"

namespace cosmic::roomwatch {

/// A seat held in the room, as the server says it to a friend's spectator.
struct Seat {
    int seat = 0;
    std::string name;         // "": a player who does not let their friends watch them (« Joueur N »)
    bool friendSeat = false;  // the friend watched
    bool playing = false;     // in play now (else absent)
};

/// The room the friend plays in and the watch key for its socket (POST /spectate/{id}/room, live).
struct Room {
    std::string kind;  // "raid" or "coop"
    std::string room, key;
    int renewSeconds = 4;
    int players = 0;  // the relay's seats (8 in a raid)
    int friendSeat = 0;
    std::vector<Seat> seats;
    // The level: a coop room's (campaign: its id and ranked fingerprint; community: its online id, published version and
    // gameplay fingerprint, title as published), a raid's relay level (« raid:<branch> », its hash).
    std::string levelSource, levelId, levelHash, levelTitle;
    int levelVersion = 0;
    // A raid instance: its branch (the titan's part to load), names (the catalog's), the group, the friend's zone, the zone
    // its games started in (0: the armory), the kind of event (« world », « clan »).
    std::string branch, part, branchName, zoneName, event;
    int group = 0, zone = 0, startZone = 0;

    bool raid() const { return kind == "raid"; }
    const Seat* seatAt(int seat) const;
    /// The name shown for a seat: the pseudonym, else « Joueur N » (N = seat + 1).
    std::string nameOf(int seat) const;
    /// Whether the camera may follow this seat: held, and its player lets friends watch them (the friend always).
    bool followable(int seat) const;
};

/// POST /spectate/{id}/room's data when `live` is true; nullopt when something is missing or malformed.
std::optional<Room> readRoom(const Json& data);

/// The next (+1) or previous (−1) seat the camera may follow after `from`, among those `shown` keeps (a seat in play
/// in the world): it wraps; `from` itself when there is no other (−1 when none at all).
int stepSeat(const Room& r, int from, int dir, const std::function<bool(int)>& shown);

/// What the friend plays, as SOCIAL › Amis and the banner say it: « En raid · » and « Asterion · BRAS DROIT · zone 3 ·
/// Biceps de basalte », or « En coopération · » and the level's title (a community level's title as its author wrote
/// it: `verbatim`).
struct Playing {
    std::string prefix, title;
    bool verbatim = false;
};
/// From GET /friends' `room`.
Playing playingOf(const Json& room);
/// From the watch key's answer.
Playing playingOf(const Room& r);

/// The colour of a seat: a coop room's (1 cyan, 2 pink, 3 gold), a raid's eight (as the raid's screen colours them).
Color seatColor(int seat, bool raid);

/// Why watching stops, and what is said (the screen goes back to SOCIAL a moment after an end).
enum class Stop {
    None,
    NotPlaying,   // the friend plays neither a raid nor a coop room now (at the start)
    Over,         // the room's game is over, or the friend left it
    Completed,    // a coop room: the team finished the level
    Failed,       // a coop room: the attempt failed
    Wiped,        // a raid: the friend's group was wiped
    Forbidden,    // not (any more) allowed: friendship, block, setting, presence (the same whatever the reason)
    SignedOut,    // no account signed in
    Version,      // another version of the game or of the level: it would not replay the same
};
/// The title and the text of a stop (`name` the friend's pseudonym, shown as written).
struct StopText {
    std::string title, text;
};
StopText stopText(Stop s, const std::string& name);
/// Whether a stop is an end (the screen goes back by itself) rather than a problem to read.
bool stopReturns(Stop s);

/// The lease's renewals said `live: false` this many times in a row: the friend left the room (a short absence of their
/// game is forgiven: the room keeps their seat, the key is renewed again when they are back).
constexpr int kMissesToStop = 3;

}  // namespace cosmic::roomwatch
