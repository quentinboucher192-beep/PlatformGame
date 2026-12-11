#pragma once
// CLANS › RAIDS (phase 1 of the clan raids « ASTERION, LE DÉVOREUR DE MONDES », maquette
// « Onglet Raids du clan »): the hero card of the next world event (local time and UTC,
// countdown, format, difficulty, clans and players registered, my clan's count, « Voir
// l'événement » and the player's own button), the clan's events (the raids are events published
// by the game's team: 2.77.4 removed « Organiser un raid du clan… »; the clan raids scheduled
// before stay listed until their end), the invitations to raids in common, the rewards to claim
// (2.68: granted by the server from validated results, « Récupérer »), the clan's history, and
// the panel of the raid notifications (« Tout marquer lu », the player's reminders). 2.77.4: each
// event's card shows the players' reviews (★ average · count, ui/online/RaidReviewsPanel).
//
// The hero card follows its event's raid (game/online/Raids: raidName, sheetsLabel, introFilm): an event of Asterion shows
// the titan (a branch opens its map while it runs), « Fiches d'Asterion » and Asterion's film; an event of L'Horloger its
// Dôme (ui/screens/HorlogerFigure: opens the event's Dôme while it runs), « Fiches de L'Horloger » (only its bosses) and
// « LE BALANCIER », the film that presents its watch and its six worlds.
//
// Every rule is the server's (server/src/raids.ts); every read goes through OnlineService
// (never blocking, kept in the cache for offline display). The times are shown in the
// computer's own zone, with its daylight saving time, never stored; the game sends UTC.

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "game/online/RaidReviews.h"
#include "game/online/Raids.h"
#include "ui/screens/HorlogerFigure.h"
#include "ui/widgets/AsterionFigure.h"

namespace cosmic {

class GameServices;

class ClanRaids {
public:
    ClanRaids(GameServices& g, std::function<void(const std::string&, bool)> say);

    /// Reads the tab (again with `force`): GET /raids and the raid notifications.
    void enter(bool force = false);
    /// Read again every minute while `shown`.
    void update(float dt, bool shown);
    void draw(const Rect& body);
    /// Unread raid notifications (the tab's badge).
    int unread() const { return unread_; }
    bool fromCache() const { return cache_; }

private:
    void load();
    void loadNotes();
    void act(const raids::Action& a, const std::string& eventId);
    void answer(const std::string& eventId, bool accept);
    void openEvent(const std::string& id);
    void markAllRead();
    void openNote(const Json& n);
    void putPrefs(const Json& body);
    /// 2.68: POST /raids/rewards/claim (every reward waiting), then the claimed ones remembered.
    void claimRewards();
    void rememberClaimed(const Json& list);

    void drawHero(const Rect& r, const raids::TabLayout& lay);
    void drawClanRaids(const Rect& r, const raids::TabLayout& lay);
    void drawInvitations(const Rect& r, const raids::TabLayout& lay);
    void drawHistory(const Rect& r, const raids::TabLayout& lay);
    void drawNotes(const Rect& r);
    /// 2.73: the sheets of raid `raid` (ui/screens/RaidSheetsScene: « Fiches d'Asterion », « Fiches de L'Horloger »; no raid
    /// named: « Fiches des raids », a tab per raid shown, or « Fiches d'Asterion » when only Asterion's are), its measured width.
    void sheetsButton(const std::string& id, const Rect& r, const std::string& raid);
    float sheetsButtonWidth(const std::string& raid);
    std::string sheetsLabelOf(const std::string& raid);
    /// « Revoir la cinématique »: the introduction film of raid `raid` (Asterion: « LE DÉVOREUR DE MONDES »; L'Horloger:
    /// « LE BALANCIER », the watch, the old watchmaker and the six worlds), when its files could be read; its width.
    static bool hasIntroFilm(const std::string& raid);
    float filmButtonWidth();
    void filmButton(const std::string& id, const Rect& r, const std::string& raid);

    std::string clanId() const;
    std::string clanRole() const;
    std::string clanTag() const;
    /// 2.77.4: the players' reviews of an event of GET /raids (its « reviews »).
    raidreviews::Summary reviewsOf(const std::string& eventId) const;

    GameServices& g_;
    std::function<void(const std::string&, bool)> say_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);

    Json data_;  // GET /raids
    bool loaded_ = false, cache_ = false, acting_ = false, claiming_ = false;
    int gen_ = 0, unread_ = 0;
    int64_t skew_ = 0;
    AsterionFigure titan_;  // the titan of the hero card (an event of Asterion), its tooltip drawn last
    HorlogerFigure dome_;   // raid 2: the Dôme of the hero card (an event of L'Horloger)
    std::string error_;
    float timer_ = 0.0f;

    Json notes_ = Json::array();  // GET /notifications?filter=raids
    bool notesLoaded_ = false;
    int notesGen_ = 0;
};

}  // namespace cosmic
