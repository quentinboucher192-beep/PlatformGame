#pragma once

// 2.121: the parts of the co-op lobby (« COOPÉRATION », docs/COOP.md § 12, § 14) that the tests measure:
// a choice of two (« Privé » / « Public », « Invitations reçues » / « Salons publics ») made of buttons — never
// a tab bar (the lobby's tab bars already answer the gamepad's shoulders) —, a room's line (an invitation,
// a public room), an administrator's invitation to a test of a raid with « Accepter et rejoindre » /
// « Refuser », a friend's line of « Inviter un ami » with « Annuler l'invitation », and the lines of the
// level picker (a planet's heading, a level, locked or not, 2.145: the current one tagged « actuel »). Every text is measured, fitted or shortened,
// and placed one after the other: nothing overlaps.

#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "game/coop/CoopLevels.h"
#include "game/coop/CoopProtocol.h"

namespace cosmic {

class UIContext;

namespace coopui {

/// Buttons side by side, the chosen one selected (keyboard, gamepad and mouse alike: each is a button);
/// true when the choice changed. Each label fitted to its button.
bool segmented(UIContext& ui, const std::string& name, const Rect& r, const std::vector<std::string>& labels, int& active, bool enabled = true);

/// A room as a line shows it: an invitation of a friend, or a public room.
struct RoomLine {
    std::string host;   // a player's name (never translated)
    std::string title;  // the level's title
    bool titleTheirs = false;  // a community level's title: its author's words (never translated)
    bool community = false;
    int version = 0;
    bool extreme = false;
    bool showMode = false;  // « EXTRÊME · progression » or « au temps »
    bool started = false;   // its game started (an invitation: to come back)
    int players = 0, maxPlayers = 3;
    std::string why;        // why this game cannot join it ("" : it can)
    bool enabled = true;
};

/// Where a room's line puts its parts (inside `row`, one after the other, never over each other).
struct RoomLineLayout {
    Rect host, places, title, detail;
    float hostSize = 18, titleSize = 15;
};
RoomLineLayout layoutRoomLine(UIContext& ui, const Rect& row, const RoomLine& l);
/// The detail after the level's title: « Communauté v3 · au temps · partie commencée : revenir », the reason.
std::string roomDetail(const RoomLine& l);
/// « 2/3 joueurs », or « en cours ».
std::string roomPlaces(const RoomLine& l);
/// Draws it; true when chosen (Entrée, A, a click) and enabled.
bool drawRoomLine(UIContext& ui, const std::string& name, const Rect& row, const RoomLine& l);

/// The line of an invitation of GET /coop/invitations (`community`: its level is a community one).
RoomLine invitationLine(const Json& invitation);
/// The line of a public room of GET /coop/rooms/public: joinable, or why not — another version of the rules of
/// cooperation than `rules` (this game's), or of a campaign level than `campaignHash(id)` (this PC's fingerprint).
template <class HashOf>
RoomLine publicRoomLine(const Json& room, int rules, HashOf campaignHash);
/// The players the room's lobby (the relay's LOBBY) says invited and not seated yet, in its order: the host
/// cancels each one's invitation from a free place of the lobby.
std::vector<std::string> waitingInvites(const Json& lobby);

/// 0305 (docs/COOP.md § 15): « Changer de niveau… » in an online room (`online`: a room of Cosmic Online, `connected`
/// to its relay) as long as its lobby (the relay's LOBBY) does not say it started — for its host (place 0) or an
/// administrator seated in it. Only what the button shows: the server checks it again (the session's role, the room's
/// host and places, never this game's word).
bool mayChangeRoomLevel(bool online, bool connected, const Json& lobby, int seat, bool admin);
/// The body of PATCH /coop/rooms/{id} that gives the room `level` (a community level with its published version).
Json roomLevelPatch(const coopnet::RoomLevel& level);

/// An administrator's invitation to a test of a raid in « Invitations reçues ».
struct TestCard {
    std::string head = "Test d'Asterion";  // 0305: raidtest::testTitle (« Test de L'Horloger »), French
    std::string admin;  // the administrator's name (never translated)
    std::string what;   // raidtest::describe
    std::string state;  // raidtest::stateText
    bool open = true, accepted = false, busy = false;
};
enum class TestAnswer { None, Accept, Decline };
/// Its height (unscaled).
constexpr float kTestCardHeight = 150.0f;
struct TestCardLayout {
    Rect title, state, what, accept, decline;  // decline: empty once accepted (« Revenir dans le test » alone)
};
TestCardLayout layoutTestCard(UIContext& ui, const Rect& card, const TestCard& c);
TestAnswer drawTestCard(UIContext& ui, const std::string& name, const Rect& card, const TestCard& c);

/// A friend's line in « Inviter un ami »: the friend (a list item), and « Annuler l'invitation » at its right once invited.
struct FriendRow {
    Rect item, cancel;
};
FriendRow friendRow(UIContext& ui, const Rect& row, bool invited);

/// The level picker: a planet's heading, a level's line (locked: dimmed, its reason, never chosen). True when chosen.
/// 2.145: `tag` (« actuel »): a pill at the right of its first line (the name shortened before it, never under it).
void drawPlanetHeading(UIContext& ui, const Rect& r, const std::string& planet);
bool drawLevelRow(UIContext& ui, const std::string& name, const Rect& r, const CoopPickRow& row, bool selected, bool theirs,
                  const std::string& tag = {});
/// 2.145: where drawLevelRow puts its tag (empty without one) and how much room its name keeps.
Rect levelRowTag(UIContext& ui, const Rect& r, const std::string& tag);

// ------------------------------------------------------------------ implementation of the template

/// A Cosmic Online id (a community level's).
bool onlineId(const std::string& s);

template <class HashOf>
RoomLine publicRoomLine(const Json& v, int rules, HashOf campaignHash) {
    const Json lvl = v.value("level", Json::object());
    RoomLine line;
    line.host = jstr(v.value("host", Json::object()), "username");
    line.title = jstr(lvl, "title");
    line.community = jstr(lvl, "source") == "community";
    line.titleTheirs = line.community;
    line.version = jget<int>(lvl, "version", 0);
    line.extreme = jstr(v, "mode") == "extreme";
    line.showMode = true;
    line.players = jget<int>(v, "players", 0);
    line.maxPlayers = jget<int>(v, "max_players", 3);
    const int theirs = jget<int>(v, "rules", 0);
    if (theirs > 0 && theirs != rules) line.why = "autre version des règles : mettez le jeu à jour";
    else if (!line.community && !jstr(lvl, "hash").empty() && campaignHash(jstr(lvl, "id")) != jstr(lvl, "hash"))
        line.why = "autre version du niveau : mettez le jeu à jour";
    else if (line.players >= line.maxPlayers) line.why = "complet";
    line.enabled = line.why.empty();
    return line;
}

}  // namespace coopui
}  // namespace cosmic
