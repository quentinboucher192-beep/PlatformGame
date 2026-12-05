#include "game/online/RoomWatch.h"

#include <algorithm>

#include "game/coop/CoopLink.h"

namespace cosmic::roomwatch {

namespace {

/// A lowercase UUID (8-4-4-4-12 hexadecimal digits), as the server writes its ids.
bool isUuid(const std::string& s) {
    if (s.size() != 36) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        const bool dash = i == 8 || i == 13 || i == 18 || i == 23;
        if (dash ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

/// A text of the server, bounded (shown, never trusted).
std::string bounded(const Json& j, const char* key, size_t max) {
    std::string s = jstr(j, key);
    if (s.size() > max) s.resize(max);
    return s;
}

int boundedInt(const Json& j, const char* key, int lo, int hi, int def) {
    const Json* v = j.is_object() && j.contains(key) ? &j[key] : nullptr;
    if (!v || !v->is_number_integer()) return def;
    const long long n = v->get<long long>();
    return n < lo || n > hi ? def : static_cast<int>(n);
}

}  // namespace

const Seat* Room::seatAt(int seat) const {
    for (const Seat& s : seats)
        if (s.seat == seat) return &s;
    return nullptr;
}

std::string Room::nameOf(int seat) const {
    const Seat* s = seatAt(seat);
    if (s && !s->name.empty()) return s->name;
    return "Joueur " + std::to_string(seat + 1);
}

bool Room::followable(int seat) const {
    const Seat* s = seatAt(seat);
    return s && (s->friendSeat || !s->name.empty());
}

std::optional<Room> readRoom(const Json& data) {
    if (!data.is_object() || !jget<bool>(data, "live", false)) return std::nullopt;
    Room r;
    r.kind = jstr(data, "kind");
    if (r.kind != "raid" && r.kind != "coop") return std::nullopt;
    r.room = jstr(data, "room");
    r.key = jstr(data, "key");
    if (!isUuid(r.room) || !isUuid(r.key)) return std::nullopt;
    r.renewSeconds = boundedInt(data, "renew_seconds", 1, 60, 4);
    const int maxSeats = r.raid() ? 8 : 3;
    r.players = boundedInt(data, "players", 2, maxSeats, 0);
    r.friendSeat = boundedInt(data, "friend_seat", 0, maxSeats - 1, -1);
    if (r.players == 0 || r.friendSeat < 0 || r.friendSeat >= r.players) return std::nullopt;
    const Json seats = jfield(data, "seats", Json::array());
    if (!seats.is_array()) return std::nullopt;
    for (const Json& s : seats) {
        Seat seat;
        seat.seat = boundedInt(s, "seat", 0, r.players - 1, -1);
        if (seat.seat < 0 || r.seatAt(seat.seat)) continue;  // out of the room, or twice: ignored
        if (s.contains("name") && s["name"].is_string()) seat.name = bounded(s, "name", 40);
        seat.friendSeat = seat.seat == r.friendSeat;
        seat.playing = jget<bool>(s, "playing", false);
        r.seats.push_back(std::move(seat));
    }
    std::sort(r.seats.begin(), r.seats.end(), [](const Seat& a, const Seat& b) { return a.seat < b.seat; });
    if (!r.seatAt(r.friendSeat)) return std::nullopt;
    const Json level = jfield(data, "level", Json::object());
    r.levelSource = bounded(level, "source", 16);
    r.levelId = bounded(level, "id", 64);
    r.levelHash = bounded(level, "hash", 64);
    r.levelTitle = bounded(level, "title", 80);
    r.levelVersion = boundedInt(level, "version", 0, 1000000, 0);
    if (r.levelId.empty() || r.levelHash.empty()) return std::nullopt;
    if (r.raid()) {
        const Json raid = jfield(data, "raid", Json::object());
        r.branch = bounded(raid, "branch", 64);
        r.part = bounded(raid, "part", 32);
        r.branchName = bounded(raid, "branch_name", 40);
        r.zoneName = bounded(raid, "zone_name", 60);
        r.event = bounded(raid, "event", 16);
        r.group = boundedInt(raid, "group", 0, 99, 0);
        r.zone = boundedInt(raid, "zone", 0, 32, 0);
        r.startZone = boundedInt(raid, "start_zone", 0, 32, 0);
        if (r.part.empty()) return std::nullopt;
    } else if (r.levelSource != "campaign" && r.levelSource != "community") {
        return std::nullopt;
    }
    return r;
}

int stepSeat(const Room& r, int from, int dir, const std::function<bool(int)>& shown) {
    const int n = std::max(1, r.players);
    auto ok = [&](int s) { return r.followable(s) && (!shown || shown(s)); };
    const int start = from >= 0 && from < n ? from : (dir > 0 ? n - 1 : 0);
    for (int k = 1; k <= n; ++k) {
        const int s = ((start + (dir > 0 ? k : -k)) % n + n) % n;
        if (ok(s)) return s;
    }
    return ok(from) ? from : -1;
}

namespace {

Playing raidPlaying(const std::string& branchName, int zone, const std::string& zoneName) {
    Playing p;
    p.prefix = "En raid · ";
    const std::string branch = branchName.empty() ? std::string("BRAS DROIT") : branchName;
    if (zone <= 0) p.title = "Asterion, " + branch;
    else if (zoneName.empty()) p.title = "Asterion, " + branch + ", zone " + std::to_string(zone);
    else p.title = "Asterion, " + branch + ", zone " + std::to_string(zone) + " (" + zoneName + ")";
    return p;
}

Playing coopPlaying(const std::string& title, const std::string& source) {
    Playing p;
    p.prefix = "En coopération · ";
    p.title = title;
    p.verbatim = source == "community";  // a campaign level's name is translated, a community title is its author's
    return p;
}

}  // namespace

Playing playingOf(const Json& room) {
    if (!room.is_object()) return {};
    if (jstr(room, "kind") == "raid") return raidPlaying(bounded(room, "branch_name", 40), boundedInt(room, "zone", 0, 32, 0), bounded(room, "zone_name", 60));
    if (jstr(room, "kind") == "coop") return coopPlaying(bounded(room, "level_title", 80), jstr(room, "level_source"));
    return {};
}

Playing playingOf(const Room& r) {
    if (r.raid()) return raidPlaying(r.branchName, r.zone, r.zoneName);
    return coopPlaying(r.levelTitle, r.levelSource);
}

Color seatColor(int seat, bool raid) {
    if (!raid) return coopColor(seat);
    // The eight colours of a raid group (ui/screens/RaidGameScene.cpp: names over the players).
    static const Color kSeats[8] = {{62, 230, 214, 255},  {255, 122, 184, 255}, {124, 240, 168, 255}, {159, 216, 255, 255},
                                    {255, 176, 74, 255},  {201, 168, 255, 255}, {255, 236, 140, 255}, {255, 138, 138, 255}};
    return kSeats[std::clamp(seat, 0, 7)];
}

StopText stopText(Stop s, const std::string& name) {
    switch (s) {
        case Stop::None:
            return {};
        case Stop::NotPlaying:
            return {name + " ne joue ni en raid ni en coopération en ce moment.",
                    "« Regarder » réapparaît dans SOCIAL › Amis dès que " + name + " joue une partie que vous pouvez regarder."};
        case Stop::Over:
            return {"La partie de " + name + " est terminée.", name + " l'a quittée, ou elle s'est arrêtée pour tout son groupe."};
        case Stop::Completed:
            return {"L'équipe de " + name + " a terminé le niveau !", "La partie suivie est terminée."};
        case Stop::Failed:
            return {"La partie de " + name + " s'est arrêtée sur un échec.", "La partie suivie est terminée."};
        case Stop::Wiped:
            return {"Le groupe de " + name + " a été éliminé.", "Ses joueurs ne font plus que regarder les autres groupes : la partie suivie est terminée."};
        case Stop::Forbidden:
            return {"Vous ne pouvez pas regarder la partie de " + name + ".",
                    "Seuls ses amis peuvent regarder un joueur, et seulement s'il l'autorise dans ses paramètres en ligne."};
        case Stop::SignedOut:
            return {"Connectez-vous à Cosmic Online pour regarder vos amis.", {}};
        case Stop::Version:
            return {"Votre version du jeu diffère de celle de " + name + ".", "Sa partie ne peut pas être rejouée à l'identique ici : mettez le jeu à jour."};
    }
    return {};
}

bool stopReturns(Stop s) { return s == Stop::NotPlaying || s == Stop::Over || s == Stop::Completed || s == Stop::Failed || s == Stop::Wiped; }

}  // namespace cosmic::roomwatch
