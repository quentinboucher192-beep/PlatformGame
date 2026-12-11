#include "ui/screens/HorlogerFilm.h"

#include <map>

#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/content/BossStories.h"
#include "game/progression/Progression.h"
#include "ui/screens/BossStoryScene.h"

namespace cosmic::horlogerfilm {

const std::vector<std::string>& ids() {
    static const std::vector<std::string> k{"horloger_innomme_revelation", "horloger_innomme_apparition", "horloger_innomme_victoire",
                                            "horloger_innomme_generique"};
    return k;
}

std::shared_ptr<const BossStory> film(const std::string& id) {
    static std::map<std::string, std::shared_ptr<const BossStory>> cached;
    if (const auto it = cached.find(id); it != cached.end()) return it->second;
    std::shared_ptr<const BossStory>& slot = cached[id];
    bool known = false;
    for (const std::string& k : ids()) known = known || k == id;
    if (!known) return nullptr;
    std::string err;
    if (auto f = story::loadFilm(Paths::dataDir() / "raids" / (id + ".json"), &err)) slot = std::make_shared<const BossStory>(std::move(*f));
    else Log::warn("Film de l'Horloger {} : {}", id, err);
    return slot;
}

int bit(const std::string& id) {
    const auto& k = ids();
    for (size_t i = 0; i < k.size(); ++i)
        if (k[i] == id) return 1 << i;
    return 0;
}

namespace {
void noteSeen(GameServices& g, int bits) {
    if ((g.progression.horlogerFilms & bits) == bits) return;
    g.progression.horlogerFilms |= bits;
    g.progression.save();
}
}  // namespace

std::unique_ptr<Scene> make(GameServices& g, const std::string& id) {
    auto f = film(id);
    return f ? makeFilm(g, f, false) : nullptr;
}

void playVictory(GameServices& g, bool overRaid, std::function<void()> then) {
    // The automated runs (the tests, the measures) never stop for a film.
    auto victory = film("horloger_innomme_victoire");
    if (g.app.headless() || !victory) {
        if (then) then();
        return;
    }
    noteSeen(g, bit("horloger_innomme_victoire") | bit("horloger_innomme_generique"));  // written once, for everyone of the raid
    FilmPlay play;
    play.keepBelow = overRaid;
    play.onClose = [&g, overRaid, then](bool) {
        // After the credits: the Horloger alone with his watch (« Tic. Tac. À SUIVRE. »), then the end screen.
        auto after = film("horloger_innomme_generique");
        FilmPlay p2;
        p2.keepBelow = overRaid;
        p2.onClose = [then](bool) {
            if (then) then();
        };
        if (after)
            if (auto s = makeFilmPlay(g, after, std::move(p2))) {
                g.app.pushScene(std::move(s));
                return;
            }
        if (then) then();
    };
    if (auto s = makeFilmPlay(g, victory, std::move(play))) g.app.pushScene(std::move(s));
    else if (then) then();
}

bool playArrival(GameServices& g, bool overRaid) {
    const int both = bit("horloger_innomme_revelation") | bit("horloger_innomme_apparition");
    auto revelation = film("horloger_innomme_revelation");
    if (g.app.headless() || !revelation || (g.progression.horlogerFilms & both) == both) return false;
    noteSeen(g, both);
    FilmPlay play;
    play.keepBelow = overRaid;
    play.onClose = [&g, overRaid](bool) {
        // The Horloger seen first, then the entity out of the dome.
        auto apparition = film("horloger_innomme_apparition");
        if (!apparition) return;
        FilmPlay p2;
        p2.keepBelow = overRaid;
        if (auto s = makeFilmPlay(g, apparition, std::move(p2))) g.app.pushScene(std::move(s));
    };
    auto s = makeFilmPlay(g, revelation, std::move(play));
    if (!s) return false;
    g.app.pushScene(std::move(s));
    return true;
}

}  // namespace cosmic::horlogerfilm
