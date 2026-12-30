#include "game/gameplay/GameRenderer.h"

#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "engine/core/Perf.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/AttackFx.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyProjectiles.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics5.h"
#include "game/outremonde/VifDessin.h"
#include "game/powers/PowerFx.h"

namespace cosmic {

std::vector<AnimationSetPtr> moreProjectileSheets(ResourceManager& res) {
    std::vector<AnimationSetPtr> sheets;
    for (const char* rel : kMoreProjectiles)
        if (AnimationSetPtr sheet = res.animationIfExists(rel)) sheets.push_back(sheet);
    return sheets;
}

AnimationSetPtr projectileSheet(const AnimationSetPtr& first, const std::vector<AnimationSetPtr>& more, const std::string& clip) {
    if (first && first->clip(clip)) return first;
    for (const AnimationSetPtr& sheet : more)
        if (sheet->clip(clip)) return sheet;
    return first;
}

std::vector<std::string> projectileClips(ResourceManager& res) {
    std::vector<std::string> v;
    if (auto pa = res.animation("animations/projectiles.json"))
        for (const auto& [k, _] : pa->clips) v.push_back(k);
    for (const AnimationSetPtr& sheet : moreProjectileSheets(res))
        for (const auto& [k, _] : sheet->clips) v.push_back(k);
    return v;
}

void GameRenderer::build(Renderer& r, ResourceManager& res, const GameWorld& world) {
    const LevelData& lvl = world.level();
    loadBackdrops(res, lvl);
    terrain_.build(r, res, lvl);
    projectiles_ = res.animation("animations/projectiles.json");
    moreProjectiles_ = moreProjectileSheets(res);
    ringTex_ = res.texture("textures/fx/ring.png", false);
}

void GameRenderer::buildProgressive(ResourceManager& res, const GameWorld& world) {
    const LevelData& lvl = world.level();
    loadBackdrops(res, lvl);
    terrain_.prepare(res, lvl);
    projectiles_ = res.animation("animations/projectiles.json");
    moreProjectiles_ = moreProjectileSheets(res);
    ringTex_ = res.texture("textures/fx/ring.png", false);
}

void GameRenderer::rebuildTerrain(Renderer& r, ResourceManager& res, const GameWorld& world) {
    terrain_.build(r, res, world.level());
    const LevelData& lvl = world.level();
    loadBackdrops(res, lvl);
}

void GameRenderer::loadBackdrops(ResourceManager& res, const LevelData& lvl) {
    const float y = lvl.bounds.center().y;
    parallax_.load(res, lvl.background, y);
    // L'Outremonde: the regions that declare a backdrop of their own (any other level: none). The region shown is kept
    // (the terrain rebuilt mid-game); one this level does not know shows the level's own.
    regions_ = outremonde::Layout::of(lvl);
    looks_.clear();
    for (const outremonde::Region& reg : regions_.regions) {
        if (reg.id.empty() || (reg.background.empty() && !reg.backgroundColor && !reg.ambientLight)) continue;
        RegionLook& l = looks_[reg.id];
        l.ownPlanes = !reg.background.empty();
        if (l.ownPlanes) l.planes.load(res, reg.background, y);
        l.color = reg.backgroundColor;
        l.ambient = reg.ambientLight;
    }
}

void GameRenderer::setParallaxReference(float y) {
    parallax_.setReferenceY(y);
    for (auto& [id, l] : looks_) l.planes.setReferenceY(y);
}

void GameRenderer::showRegion(const std::string& id) {
    if (regionKnown_ && id == region_) return;
    regionFrom_ = regionKnown_ ? region_ : id;
    regionFade_ = regionKnown_ ? 0.0f : 1.0f;  // on arrival: no fade
    region_ = id;
    regionKnown_ = true;
}

void GameRenderer::followRegion(const GameWorld& world) {
    // The editor's canvas keeps a still picture of the level's own backdrop, as it always had (its world's shown
    // time runs, for the objects that move there): the planes at time 0, no region followed.
    const bool still = world.mode() == WorldMode::Editor;
    const float now = still ? 0.0f : world.shownTime();
    const float dt = regionClock_ < 0.0f ? 0.0f : std::clamp(now - regionClock_, 0.0f, 0.1f);
    regionClock_ = now;
    regionFade_ = std::min(1.0f, regionFade_ + dt / kRegionFade);
    // Between two rooms (a passage's wall): the last one's region stays.
    if (const int i = regions_.rooms.empty() || still ? -1 : regions_.roomAt(world.player().center()); i >= 0)
        showRegion(regions_.rooms[static_cast<size_t>(i)].region);
    parallax_.setTime(now);
    for (auto& [id, l] : looks_) l.planes.setTime(now);
}

const GameRenderer::RegionLook* GameRenderer::look(const std::string& region) const {
    const auto it = looks_.find(region);
    return it == looks_.end() ? nullptr : &it->second;
}

const ParallaxBackground& GameRenderer::planesOf(const std::string& region) const {
    const RegionLook* l = look(region);
    return l && l->ownPlanes ? l->planes : parallax_;
}

Color GameRenderer::backgroundColorShown(const LevelData& lvl) const {
    const RegionLook* from = look(regionFrom_);
    const RegionLook* to = look(region_);
    return Color::lerp(from && from->color ? *from->color : lvl.backgroundColor, to && to->color ? *to->color : lvl.backgroundColor, regionFade_);
}

Color GameRenderer::ambientLightShown(const LevelData& lvl) const {
    const RegionLook* from = look(regionFrom_);
    const RegionLook* to = look(region_);
    return Color::lerp(from && from->ambient ? *from->ambient : lvl.ambientLight, to && to->ambient ? *to->ambient : lvl.ambientLight, regionFade_);
}

void GameRenderer::drawPlanes(Renderer& r, const WorldView& view, bool foreground) const {
    const ParallaxBackground& from = planesOf(regionFrom_);
    const ParallaxBackground& to = planesOf(region_);
    if (regionFade_ >= 1.0f || &from == &to) {
        to.render(r, view, foreground);
        return;
    }
    // From one region to the next: the new planes appear over the old ones (in front of the world, one veil fades
    // out as the other fades in).
    const float opacity = r.opacity();
    if (foreground) r.setOpacity(opacity * (1.0f - regionFade_));
    from.render(r, view, foreground);
    r.setOpacity(opacity * regionFade_);
    to.render(r, view, foreground);
    r.setOpacity(opacity);
}

void GameRenderer::renderBackground(Renderer& r, const GameWorld& world, const WorldView& view, bool mapView) {
    followRegion(world);
    // Background colour + parallax
    const Color bg = backgroundColorShown(world.level());
    if (mapView) r.fillRect({view.origin.x, view.origin.y, static_cast<float>(view.screenW), static_cast<float>(view.screenH)}, bg);
    else r.fillRect({0, 0, static_cast<float>(r.width()), static_cast<float>(r.height())}, bg);
    PERF_SCOPE("Rendu : décor de fond");  // 2.143.1: « Rendu » told by its parts (docs/PERFORMANCE.md)
    drawPlanes(r, view, false);
}

void GameRenderer::render(Renderer& r, ResourceManager& res, GameWorld& world, const WorldView& view, float alpha,
                          const RenderOptions& opt) {
    const LevelData& lvl = world.level();
    r.setView(view);
    lights_.clear();
    // The bodies between their last two steps, at their last position after a step that froze them.
    RenderContext ctx{r, res, lights_, world.bodiesAlpha(alpha), world.shownTime(), opt.editor};  // 2.92: the time shown (a held start included)

    // Les passages cachés: what its form has found shows from now on (its cells given back to the room).
    for (const auto& c : terrain_.camouflage())
        if (!c.shown)
            if (const LevelEntity* e = world.entity(c.id); !e || e->removed || !e->camouflaged()) camoShown_.push_back(c.id);
    for (const std::string& id : camoShown_) terrain_.reveal(id);
    camoShown_.clear();

    if (opt.background) renderBackground(r, world, view, opt.mapView);
    else followRegion(world);  // the pause map's picture: its background is drawn apart, the same region

    // Secret areas fade the foreground decor covering them.
    std::vector<const SecretAreaEntity*> secrets;
    for (const auto& e : world.entities())
        if (auto* s = dynamic_cast<const SecretAreaEntity*>(e.get()); s && s->reveal() > 0.0f) secrets.push_back(s);

    const Rect vis = view.visibleWorld().expanded(96);
    auto inView = [&](const Rect& box) { return box.intersects(vis) && (!opt.shown || (*opt.shown)(box)); };
    auto drawTerrain = [&](const std::string& layerId) {
        if (opt.shown) terrain_.renderStill(r, layerId, *opt.shown);
        else terrain_.render(r, layerId);
    };
    auto drawLayerEntities = [&](const LevelLayer& layer) {
        if (!layer.visible) return;
        PERF_SCOPE("Rendu : objets du niveau");
        for (const auto& e : world.entities()) {
            if (e->removed || !e->visible) continue;
            if (e->object().layer != layer.id) continue;
            if (e->drawnOverActors() && !opt.editor) continue;  // 2.72: after the actors (drawActors)
            if (!inView(e->box.expanded(64)) && e->type() != "moving_platform" && e->type() != "laser") continue;
            if (layer.foreground && !secrets.empty()) {
                if (auto* d = dynamic_cast<DecorEntity*>(e.get())) {
                    float fade = 1.0f;
                    for (const auto* s : secrets)
                        if (s->box.expanded(24).intersects(d->box)) fade = std::min(fade, 1.0f - 0.85f * s->reveal());
                    d->fadeOverride = fade;
                }
            }
            e->render(ctx);
        }
    };

    bool actorsDrawn = false;
    auto drawActors = [&]() {
        if (actorsDrawn) return;
        actorsDrawn = true;
        PERF_SCOPE("Rendu : personnages et tirs");
        world.particles().render(r, false, view.visibleWorld());
        for (const auto& e : world.enemies())
            if (inView(e->box.expanded(64))) {
                e->render(ctx);
                renderFrozenEnemy(ctx, *e);  // Nova de givre (2.19)
            }
        // 2.155: the creatures left standing by their riders (they wait to be ridden again).
        for (const ParkedMount& m : world.parkedMounts()) {
            if (!m.anim.set() || !m.anim.set()->texture) continue;
            const Rect src = m.anim.sourceRect();
            const Rect dst = m.anim.destRect(m.feet, m.facing < 0.0f, m.def->scale);
            if (dst.intersects(vis)) r.drawWorldTexture(*m.anim.set()->texture, &src, dst, m.def->tint, BlendMode::Alpha, m.facing < 0.0f);
        }
        renderDecoy(ctx, world);  // Leurre holographique (2.19)
        if (world.coop())
            drawTeam(ctx, world);  // 2.62: every player of the team, souls and ghosts
        else {
            if (world.outremonde) outremonde::dessinerVif(world, ctx, false);  // the plates behind Nova
            world.player().render(ctx);
            if (world.outremonde) outremonde::dessinerVif(world, ctx, true);  // … and those in front
        }
        drawProjectiles(r, world, ctx.alpha, lights_, opt.threats);
        world.particles().render(r, true, view.visibleWorld());
        // 2.72: what covers the actors (the raids' rising magma): nothing shows through it.
        if (!opt.editor)
            for (const auto& e : world.entities())
                if (e->drawnOverActors() && !e->removed && e->visible && inView(e->box.expanded(64))) e->render(ctx);
    };

    for (const auto& layer : lvl.layers) {
        if (layer.foreground) drawActors();
        if (layer.visible) {
            PERF_SCOPE("Rendu : terrain");
            drawTerrain(layer.id);
        }
        drawLayerEntities(layer);
    }
    drawActors();
    // 2.172: the secret walls, over the actors: like the terrain they join, see-through while a player is behind them.
    {
        bool behind = false;
        for (const auto& o : lvl.objects)
            if (o.type == "solid" && o.prop<bool>("secret", false))
                for (int i = 0; i < world.teamSize() && !behind; ++i)
                    behind = world.playerAt(i).alive() && o.rect.expanded(4).intersects(world.playerAt(i).box);
        const float before = r.opacity();
        r.setOpacity(before * (opt.editor ? 0.6f : behind ? 0.3f : 1.0f));
        for (const auto& layer : lvl.layers)
            if (layer.visible) drawTerrain(layer.id + "#secret");
        r.setOpacity(before);
    }

    if (!opt.mapView) {
        // Lasting effects of the guardians' attacks (frost, lava, thorns, wells), then the
        // telegraphs, on top of everything in the world: the boss's threats (2.60: the HUD
        // fades over them, RenderOptions::threats).
        r.setListener(opt.threats);
        world.hazards().render(ctx);
        for (const auto& e : world.enemies())
            if (e->box.expanded(200).intersects(vis) && !e->frozen()) e->renderTelegraph(ctx);  // frozen: no threat
        r.setListener(nullptr);
        drawPlanes(r, view, true);
    }

    // Dynamic lighting (multiplied over the world)
    lastLights_ = lights_.count();
    if (opt.lighting) {
        // L'Outremonde: the light of the region shown, faded with its planes.
        Color ambient = ambientLightShown(lvl);
        if (opt.editor) ambient = Color::lerp(ambient, Color::white(), 0.45f);
        // A guardian that swallows the light (Nyxara, 2.19): the arena darkens from its phase.
        if (const Enemy* b = world.activeBoss(); b && b->alive() && b->def().darkPhase > 0 && b->phaseIndex() + 1 >= b->def().darkPhase)
            ambient = Color::lerp(ambient, Color{6, 4, 14, 255}, 0.6f);
        // 2.177: a dark zone around the watched player, only the lights left (Mechanics5.h).
        if (!opt.editor)
            for (const auto& e : world.entities())
                if (auto* z = dynamic_cast<const DarkZoneEntity*>(e.get()); z && z->darkness() > 0.0f)
                    ambient = Color::lerp(ambient, Color{4, 4, 10, 255}, std::min(1.0f, z->darkness()));
        PERF_SCOPE("Rendu : lumières");
        lights_.apply(r, view, ambient);
    }

    // The Phénix's ashes (2.56): over the lit world, under the flash and the HUD.
    if (!opt.mapView && !opt.editor) drawAshVeil(r, world, view, ctx.alpha);

    // Screen flash
    Color f = opt.mapView ? Color{0, 0, 0, 0} : world.flashColor();
    if (f.a > 0) r.fillRect({0, 0, static_cast<float>(r.width()), static_cast<float>(r.height())}, f, BlendMode::Additive);

    if (opt.debug) drawDebug(r, world);
}

std::vector<uint8_t> silhouetteOutline(const std::vector<uint8_t>& rgba, int w, int h, int frameW, int frameH) {
    std::vector<uint8_t> out;
    if (w <= 0 || h <= 0 || frameW <= 0 || frameH <= 0 || rgba.size() < static_cast<size_t>(w) * static_cast<size_t>(h) * 4) return out;
    out.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4, 0);
    // Seen as the game's other measures of the art do (ResourceManager::visibleCells): the faintest edges do not count.
    auto solid = [&](int x, int y) { return rgba[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4 + 3] > 24; };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (solid(x, y)) continue;
            // Its neighbours in its own frame only (a neighbouring frame's pose is not around it).
            const int fx = x % frameW, fy = y % frameH;
            const bool near = (fx > 0 && solid(x - 1, y)) || (fx + 1 < frameW && x + 1 < w && solid(x + 1, y)) ||
                              (fy > 0 && solid(x, y - 1)) || (fy + 1 < frameH && y + 1 < h && solid(x, y + 1));
            if (!near) continue;
            uint8_t* q = out.data() + (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
            q[0] = q[1] = q[2] = q[3] = 255;
        }
    return out;
}

const Texture* GameRenderer::outlineOf(Renderer& r, const AnimationSet& set) {
    if (set.textureFile.empty() || !r.sdl()) return nullptr;
    auto it = outlines_.find(set.textureFile);
    if (it == outlines_.end()) {
        TexturePtr made;
        SDL_Surface* loaded = IMG_Load(set.textureFile.c_str());
        // 2.151: a ×2 / ×4 sheet (docs/ASSET_OVERRIDES.md « Haute résolution ») outlined at the sheet's logical size, the
        // outline drawn with the same frame rectangles as the sprite (its scale over the texture's logical size).
        const int factor = loaded && set.texture && set.texture->width() > 0 ? loaded->w / set.texture->width() : 1;
        SDL_Surface* s = nullptr;
        if (loaded && factor > 1 && loaded->w == set.texture->width() * factor && loaded->h == set.texture->height() * factor)
            s = ResourceManager::downscaleArea(loaded, factor);
        else if (loaded)
            s = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
        if (loaded) SDL_DestroySurface(loaded);
        if (s && SDL_LockSurface(s)) {
            std::vector<uint8_t> px(static_cast<size_t>(s->w) * static_cast<size_t>(s->h) * 4);
            for (int y = 0; y < s->h; ++y)
                std::memcpy(px.data() + static_cast<size_t>(y) * static_cast<size_t>(s->w) * 4,
                            static_cast<const uint8_t*>(s->pixels) + static_cast<size_t>(y) * static_cast<size_t>(s->pitch), static_cast<size_t>(s->w) * 4);
            SDL_UnlockSurface(s);
            std::vector<uint8_t> o = silhouetteOutline(px, s->w, s->h, set.frameWidth, set.frameHeight);
            if (SDL_Surface* os = o.empty() ? nullptr : SDL_CreateSurfaceFrom(s->w, s->h, SDL_PIXELFORMAT_RGBA32, o.data(), s->w * 4)) {
                made = r.textureFromSurface(os, set.textureFile + "#outline", true);
                SDL_DestroySurface(os);
            }
        }
        if (s) SDL_DestroySurface(s);
        it = outlines_.emplace(set.textureFile, made).first;
    }
    return it->second.get();
}

Color GameRenderer::teamColor(int i) const {
    static const Color kDefault[3] = {{62, 230, 214, 255}, {255, 122, 184, 255}, {255, 210, 122, 255}};
    if (i >= 0 && i < static_cast<int>(teamColors_.size())) return teamColors_[static_cast<size_t>(i)];
    return kDefault[std::clamp(i, 0, 2)];
}

void GameRenderer::drawTeam(RenderContext& ctx, GameWorld& world) {
    using Presence = GameWorld::Presence;
    // 2.77: each soul glides from where its player died to where it waits (world time: it stops with
    // the game's pause; display only).
    const float dt = soulClock_ < 0.0f ? 0.0f : std::clamp(ctx.time - soulClock_, 0.0f, 0.1f);
    soulClock_ = ctx.time;
    if (souls_.size() != static_cast<size_t>(std::max(0, world.teamSize()))) souls_.assign(static_cast<size_t>(std::max(0, world.teamSize())), SoulGlide{});
    for (int i = 0; i < world.teamSize(); ++i) {
        const GameWorld::TeamMember& m = world.member(i);
        SoulGlide& g = souls_[static_cast<size_t>(i)];
        if (m.presence != Presence::Down) {
            g.down = false;
            g.seen = g.seen || m.presence == Presence::Playing;
            continue;
        }
        if (!g.down || (g.to - m.soul).lengthSq() > 0.25f) {
            // Just down (from its body, still where it died; a soul met already down: in place), or moved.
            g.from = !g.down ? (g.seen ? world.playerAt(i).feet() : m.soul) : g.at;
            g.to = m.soul;
            g.at = g.from;
            g.t = 0.0f;
            g.duration = soulGlideTime((g.to - g.from).length());
            g.down = true;
        }
        g.t += dt;
        const float k = g.duration > 0.0f ? std::clamp(g.t / g.duration, 0.0f, 1.0f) : 1.0f;
        const float e = 1.0f - (1.0f - k) * (1.0f - k) * (1.0f - k);  // eased out: it settles
        g.at = lerpv(g.from, g.to, e);
    }
    WorldFx fx(ctx);  // lot D: the souls, their seal and strand, the halo of a player set aside (textures)
    for (int i = 0; i < world.teamSize(); ++i) {
        const GameWorld::TeamMember& m = world.member(i);
        const Player& p = world.playerAt(i);
        const Color c = teamColor(i);
        // Rules of cooperation 5: a player choosing a power (set aside, frozen, untouchable) stays visible where it
        // stands, a slow halo of its colour around it (its « choisit un pouvoir » tag: the HUD).
        const bool aside = m.presence == Presence::Aside;
        if (aside && p.state() != PlayerState::Hidden) {
            // Lot D: a ring of light and its beads turning (revive_fx `aside`), never a plain circle.
            const float pulse = 0.5f + 0.5f * std::sin(ctx.time * 3.0f + static_cast<float>(i));
            revive::drawAside(fx, p.box.center(), c, pulse);
        }
        if (m.presence == Presence::Playing || aside) {
            const bool mine = i >= 32 || ((opaquePlayers_ >> i) & 1u);
            // 2.75: another computer's player (or a simulated one): an outline of its colour, then its body
            // semi-transparent (this computer's player is never hidden behind it). The outline goes AROUND its silhouette
            // only: four copies of its sprite added in its colour (before) covered the whole body, a figure of light of
            // the colour of its seat where its suit could not be seen. One PC with several players: each player of the
            // computer opaque, with the outline of its colour too.
            if ((!mine || outlineOpaque_) && p.state() != PlayerState::Hidden && !p.inPipe() && p.anim.set() && p.anim.set()->texture) {
                if (const Texture* outline = outlineOf(ctx.r, *p.anim.set())) {
                    const Rect src = p.anim.sourceRect();
                    const Rect dst = p.anim.destRect(p.spriteFeet(ctx.alpha), p.facing < 0.0f);
                    ctx.r.drawWorldTexture(*outline, &src, dst, Color{c.r, c.g, c.b, kOtherPlayerOutlineAlpha}, BlendMode::Alpha,
                                           p.facing < 0.0f);
                }
            }
            if (mine) {
                p.render(ctx);
                continue;
            }
            DrawGroup ghost(ctx.r, kOtherPlayerOpacity);
            p.render(ctx);
            continue;
        }
        if (m.presence == Presence::Down) {
            // Its soul: a flame of its colour, bobbing; the revival fills a seal of runes round it. 2.77: it glides
            // to where it waits (a wake behind it), where a mark on the ground shows where to revive it. Lot D: all of
            // it textures (revive_fx, game/gameplay/WorldFx.h), the ally reviving it joined to it by a strand of soul.
            const SoulGlide& g = souls_[static_cast<size_t>(i)];
            const bool gliding = g.t < g.duration && (g.to - g.from).lengthSq() > 1.0f;
            if (gliding) revive::drawGlide(fx, g.from + Vec2{0.0f, -16.0f}, g.at + Vec2{0.0f, -16.0f}, c, g.duration > 0.0f ? g.t / g.duration : 1.0f);
            const float bob = gliding || g.t < g.duration ? 0.0f : std::sin(ctx.time * 2.6f + static_cast<float>(i)) * 2.5f;
            revive::Soul soul;
            soul.at = g.at + Vec2{0.0f, -16.0f + bob};
            soul.ground = m.soul;
            soul.color = c;
            soul.canRevive = world.canRevive();
            soul.settled = !gliding;
            soul.progress = soul.canRevive && m.revive > 0.0f ? std::clamp(m.revive / GameWorld::kReviveSeconds, 0.0f, 1.0f) : -1.0f;
            soul.seed = i;
            if (soul.progress > 0.0f && m.reviver >= 0 && m.reviver < world.teamSize() && m.reviver != i &&
                world.member(m.reviver).presence == Presence::Playing) {
                const Player& ally = world.playerAt(m.reviver);
                revive::drawStrand(fx, lerpv(ally.prevBox.center(), ally.box.center(), ctx.alpha), soul.at, c, soul.progress);
            }
            revive::drawSoul(fx, soul, &ctx.lights);
            continue;
        }
        if (m.presence == Presence::Standby && p.anim.set() && p.anim.set()->texture) {
            // In standby: a grey ghost where it stopped, untouchable.
            const Texture& tex = p.skin ? *p.skin : *p.anim.set()->texture;
            const Rect src = p.anim.sourceRect();
            const Rect dst = p.anim.destRect(p.box.bottomCenter(), p.facing < 0.0f);
            const uint8_t pulse = static_cast<uint8_t>(70 + 30 * std::sin(ctx.time * 3.0f));
            ctx.r.drawWorldTexture(tex, &src, dst, Color{150, 165, 200, pulse}, BlendMode::Alpha, p.facing < 0.0f);
        }
    }
}

void GameRenderer::drawAshVeil(Renderer& r, GameWorld& world, const WorldView& view, float alpha) {
    const float now = world.shownTime();
    const float dt = ashClock_ < 0.0f ? 0.0f : std::clamp(now - ashClock_, 0.0f, 0.1f);
    ashClock_ = now;
    const Enemy* boss = world.activeBoss();
    const bool on = boss && boss->ashVeil();
    ashVeil_ = std::clamp(ashVeil_ + (on ? 0.6f : -0.9f) * dt, 0.0f, 1.0f);
    if (ashVeil_ <= 0.01f) return;
    const float k = ashVeil_;
    const float W = static_cast<float>(view.screenW), H = static_cast<float>(view.screenH);
    const Vec2 o = view.origin;
    const Player& p = world.player();
    const Vec2 nova = o + view.toScreen(lerpv(p.prevBox.center(), p.box.center(), alpha));
    // 2.128: the veil drawn with textures (animations/attack_soft.json): around Nova a veil clear in
    // its middle (`veil`: clear within 95 px, thick from 330 px), beyond it drifting fog (`fog`).
    AttackFx afx(r, world.resources(), now);
    const Texture* tex = nullptr;
    Rect src;
    const float thick = 330.0f * view.scale;
    const Color veil{77, 69, 64, static_cast<uint8_t>(158 * k)};
    const Rect hole = Rect::fromCenter(nova, {thick * 2.0f, thick * 2.0f});
    r.pushClip({o.x, o.y, W, H});
    // (each source a texel inside its frame: the linear filtering never reaches its neighbours).
    auto inset = [](Rect q, float k) { return Rect{q.x + k, q.y + k, q.w - 2.0f * k, q.h - 2.0f * k}; };
    if (afx.softFrame(AttackFx::Soft::Veil, 0, tex, src)) {
        const Rect in = inset(src, 1.0f);
        r.drawTexture(*tex, &in, hole, veil);
    }
    if (afx.softFrame(AttackFx::Soft::Fog, 0, tex, src)) {
        // Beyond the veil's square, the fog: even, as the veil's own edge (four bands round the square).
        const Rect fog = inset(src, 8.0f);
        const float x0 = o.x, x1 = o.x + W, y0 = o.y, y1 = o.y + H;
        const float hx0 = std::clamp(hole.x, x0, x1), hx1 = std::clamp(hole.right(), x0, x1);
        const float hy0 = std::clamp(hole.y, y0, y1), hy1 = std::clamp(hole.bottom(), y0, y1);
        const Rect bands[4] = {{x0, y0, W, hy0 - y0}, {x0, hy1, W, y1 - hy1}, {x0, hy0, hx0 - x0, hy1 - hy0}, {hx1, hy0, x1 - hx1, hy1 - hy0}};
        for (const Rect& b : bands)
            if (b.w >= 0.5f && b.h >= 0.5f) r.drawTexture(*tex, &fog, b, veil);
    }
    // The ash falling slantwise (screen space, wrapping): flakes, a few embers still glowing in it.
    const float t = now;
    for (int n = 0; n < 140; ++n) {
        const float fx = std::fmod(static_cast<float>(n) * 0.6180339f, 1.0f), fy = std::fmod(static_cast<float>(n) * 0.4142135f, 1.0f);
        const float speed = 0.06f + 0.05f * std::fmod(static_cast<float>(n) * 0.7548777f, 1.0f);
        float x = std::fmod(fx * W + t * speed * W * 0.35f + 9.0f * std::sin(t * 1.3f + static_cast<float>(n)), W);
        float y = std::fmod(fy * H + t * speed * H, H);
        if (x < 0.0f) x += W;
        const float size = (1.2f + 1.6f * std::fmod(static_cast<float>(n) * 0.3819660f, 1.0f)) * std::max(1.0f, view.scale * 0.5f);
        const bool ember = n % 9 == 0;
        const Color c = ember ? Color{255, 150, 80, static_cast<uint8_t>(220 * k)} : Color{170, 160, 152, static_cast<uint8_t>(200 * k)};
        const Vec2 at = o + Vec2{x + size * 0.5f, y + size * 0.5f};
        if (ember) {
            r.drawGlow(at, size * 3.0f, c.withAlpha(static_cast<uint8_t>(90 * k)));
            if (afx.softFrame(AttackFx::Soft::Spark, n, tex, src)) r.drawTexture(*tex, &src, Rect::fromCenter(at, {size * 4.0f, size * 4.0f}), c, BlendMode::Additive);
        } else if (afx.softFrame(AttackFx::Soft::Flake, n, tex, src)) {
            r.drawTexture(*tex, &src, Rect::fromCenter(at, {size * 2.6f, size * 2.6f}), c, BlendMode::Alpha, false, false, t * 40.0f + static_cast<float>(n) * 37.0f);
        }
    }
    r.popClip();
}

void GameRenderer::drawProjectiles(Renderer& r, GameWorld& world, float alpha, LightMap& lights, CoverageProbe* threats) {
    struct Quiet {  // the listener is off again after the shots, whatever path the loop takes
        Renderer& r;
        ~Quiet() { r.setListener(nullptr); }
    } quiet{r};
    for (const auto& p : world.projectiles()) {
        // 2.60: the enemies' shots are threats (the HUD fades over them), Nova's are not.
        r.setListener(p.fromPlayer ? nullptr : threats);
        Vec2 pos = lerpv(p.prevPos, p.pos, alpha);
        lights.add(pos, p.lightRadius, p.light);
        if (p.clip == "feather" || p.clip == "soul" || p.clip == "bone") {
            // 2.56, the Phénix's feathers of light; 2.57, the Liche's souls in torment and its bones.
            // 2.128: drawn from their sheet (animations/projectiles.json, boss_projectiles.py): the
            // feather and the soul pale, tinted with the light of the phase and along their flight;
            // the bone ivory, spinning.
            const AnimationClip* c = projectiles_ && projectiles_->texture ? projectiles_->clip(p.clip) : nullptr;
            if (!c) continue;
            const bool bone = p.clip == "bone";
            const float sp = p.vel.length();
            const Vec2 d = sp > 1.0f ? p.vel / sp : Vec2{1.0f, 0.0f};
            const int n = std::max(1, c->frameCount());
            const int frame = bone ? 0 : static_cast<int>(p.age * 14.0f) % n;  // the bone turned by the game
            const Rect src = projectiles_->frameRect(*c, frame);
            const float rad = std::max(4.0f, p.radius);
            const float size = bone ? rad * 4.2f : (p.clip == "feather" ? std::max(12.0f, p.radius * 3.2f) * 1.15f : rad * 4.4f);
            const float ang = bone ? radToDeg(p.age * 11.0f + p.pos.y * 0.01f) : radToDeg(std::atan2(d.y, d.x));
            r.drawWorldGlow(pos, bone ? rad * 2.0f : size * 0.8f, p.light.withAlpha(bone ? 90 : 110));
            const Color tint = bone ? Color::white()
                                    : Color{static_cast<uint8_t>(p.light.r * 0.6f + 102), static_cast<uint8_t>(p.light.g * 0.6f + 102),
                                            static_cast<uint8_t>(p.light.b * 0.6f + 102), 255};
            r.drawWorldTexture(*projectiles_->texture, &src, Rect::fromCenter(pos, {size, size}), tint, BlendMode::Alpha, false, ang);
            if (!bone) r.drawWorldGlow(pos + d * (size * 0.35f), size * 0.25f, Color{255, 255, 255, 170});
            continue;
        }
        if (p.clip == "shockwave") {
            // Its size follows its radius (2.52: the golem's waves are taller), its colour its light.
            float t = std::fmod(p.age * 3.0f, 1.0f);
            float k = std::max(1.0f, p.radius / 7.0f);
            if (ringTex_) {
                Rect dst = Rect::fromCenter(pos + Vec2{0, -2.0f * k}, {(18.0f + t * 4) * k, 14.0f * k});
                r.drawWorldTexture(*ringTex_, nullptr, dst, p.light.withAlpha(230), BlendMode::Additive);
            }
            r.drawWorldGlow(pos, 12.0f * k, k > 1.0f ? p.light.withAlpha(160) : Color{255, 200, 120, 160});
            continue;
        }
        const AnimationSetPtr sheet = projectileSheet(projectiles_, moreProjectiles_, p.clip);
        if (sheet && sheet->texture) {
            if (const AnimationClip* c = sheet->clip(p.clip)) {
                int frame = static_cast<int>(p.age * 14.0f) % std::max(1, c->frameCount());
                Rect src = sheet->frameRect(*c, frame);
                float ang = radToDeg(std::atan2(p.vel.y, p.vel.x));
                bool flip = false;
                if (p.vel.x < 0) {
                    flip = true;
                    ang = radToDeg(std::atan2(p.vel.y, -p.vel.x)) * -1.0f;
                }
                if (p.rules) EnemyShots::spriteAngle(p, ang, flip);  // lying, spinning (EnemyProjectiles.cpp)
                Rect dst = Rect::fromCenter(pos, {static_cast<float>(sheet->frameWidth), static_cast<float>(sheet->frameHeight)});
                r.drawWorldTexture(*sheet->texture, &src, dst, Color::white(), BlendMode::Alpha, flip, ang);
                r.drawWorldGlow(pos, p.radius * 2.2f, p.light.withAlpha(110));
                if (p.rules) EnemyShots::draw(r, world.resources(), lights, p, pos, world.shownTime());  // its countdown, its ring…
                continue;
            }
        }
        // No sprite for it: a glowing orb of its light (2.128: never a raw disc).
        r.drawWorldGlow(pos, p.radius * 2.4f, p.light.withAlpha(200));
        r.drawWorldGlow(pos, p.radius * 1.2f, Color{255, 255, 255, 200});
        if (p.rules) EnemyShots::draw(r, world.resources(), lights, p, pos, world.shownTime());
    }
}

void GameRenderer::drawDebug(Renderer& r, GameWorld& world) {
    const Rect vis = r.view().visibleWorld();
    for (const auto& c : world.physics().colliders()) {
        if (!c.box.intersects(vis)) continue;
        Color col = !c.enabled ? Color{120, 120, 120, 120}
                    : c.kind == ColliderKind::OneWay ? Color{255, 220, 0, 200}
                                                     : Color{0, 255, 120, 160};
        r.drawWorldRect(c.box, col, 1.0f);
    }
    const Player& p = world.player();
    r.drawWorldRect(p.box, {57, 240, 216, 255}, 2.0f);
    for (const auto& e : world.enemies()) {
        r.drawWorldRect(e->box, {255, 77, 109, 255}, 1.5f);
        r.drawWorldCircle(e->center(), e->def().detectionRange, {255, 200, 0, 60}, 1.0f);
        r.drawWorldCircle(e->center(), e->def().attackRange, {255, 60, 60, 90}, 1.0f);
    }
    for (const auto& e : world.entities()) {
        if (e->wantsPlayerOverlap() && e->overlapBox().intersects(vis)) r.drawWorldRect(e->overlapBox(), {200, 120, 255, 120});
    }
    for (const auto& pr : world.projectiles()) r.drawWorldCircle(pr.pos, pr.radius, {255, 255, 255, 200}, 1.0f);
}

}  // namespace cosmic
