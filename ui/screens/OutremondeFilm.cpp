#include "ui/screens/OutremondeFilm.h"

#include <string>
#include <utility>

#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/content/BossStories.h"
#include "game/outremonde/Outremonde.h"
#include "ui/screens/BossStoryScene.h"

namespace cosmic::outremondefilm {

std::shared_ptr<const BossStory> film() {
    static fs::path from;  // 2.216: read again when the world downloaded holds another
    static std::shared_ptr<const BossStory> cached;
    const fs::path file = outremonde::fileOf("outremonde/film_seuil.json");
    if (file == from) return cached;
    from = file;
    cached = nullptr;
    std::string err;
    if (auto f = story::loadFilm(file, &err)) cached = std::make_shared<const BossStory>(std::move(*f));
    else Log::warn("Film de l'Outremonde : {}", err);
    return cached;
}

std::unique_ptr<Scene> make(GameServices& g) {
    auto f = film();
    return f ? makeFilm(g, f, false) : nullptr;
}

void play(GameServices& g, std::function<void()> then) {
    // The automated runs (the tests, the measures) never stop for a film.
    auto f = film();
    if (g.app.headless() || !f) {
        if (then) then();
        return;
    }
    // FilmPlay::onClose comes however the film ends (watched, skipped, left); makeFilm's onEnd would not when it is skipped.
    FilmPlay p;
    p.onClose = [then](bool) {
        if (then) then();
    };
    if (auto s = makeFilmPlay(g, f, std::move(p))) g.app.pushScene(std::move(s));
    else if (then) then();
}

}  // namespace cosmic::outremondefilm
