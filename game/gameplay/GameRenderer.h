#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/rendering/Parallax.h"
#include "engine/rendering/Renderer.h"
#include "game/levels/TerrainRenderer.h"
#include "game/outremonde/Outremonde.h"

namespace cosmic {

class GameWorld;
class ResourceManager;
struct RenderContext;

struct RenderOptions {
    bool lighting = true;
    bool editor = false;
    bool debug = false;          // colliders, hitboxes, AI states
    float zoomOverride = 0.0f;   // editor camera
    bool mapView = false;        // the level drawn small (pause map): no foreground planes, telegraphs or flash
    /// 2.60, display only: told about the shapes of the boss's attacks — the enemies' shots, the
    /// telegraphs and the lasting effects that hurt — to fade the blocks of the HUD over them
    /// (Hud::threatProbe). nullptr: none.
    CoverageProbe* threats = nullptr;
    /// 2.193, display only: the pause map's picture draws nothing whose box (world, as culled) this refuses, and its
    /// terrain without baking any (TerrainRenderer::renderStill). nullptr: everything in view, as ever.
    const std::function<bool(const Rect&)>* shown = nullptr;
    /// 2.193: false, the level alone, over what is already there (the pause map draws the background itself, behind).
    bool background = true;
};

/// Display only: the outline of a sheet's silhouettes — each transparent pixel touching an opaque one
/// (left, right, above or below) in the same frame of `frameW` × `frameH` — opaque white, every other
/// pixel transparent (RGBA8 rows, the sheet's size). The liseré of the other players of a team
/// (GameRenderer::drawTeam): around their body, never over it.
std::vector<uint8_t> silhouetteOutline(const std::vector<uint8_t>& rgba, int w, int h, int frameW, int frameH);

/// Draws a GameWorld: parallax planes, layered terrain and entities, enemies, player,
/// projectiles, particles, dynamic lighting and screen-space effects.
class GameRenderer {
public:
    void build(Renderer& r, ResourceManager& res, const GameWorld& world);
    /// The same, its terrain baked over several frames (a level drawn small in a menu): call
    /// bakeTerrain() each frame until it returns 0 (chunks left; those meeting `first` first).
    void buildProgressive(ResourceManager& res, const GameWorld& world);
    size_t bakeTerrain(Renderer& r, double budgetMs, const Rect* first = nullptr) { return terrain_.bakeSome(r, budgetMs, first); }
    /// Les passages cachés: false (the level editor), the objects « camoufle » show as they are. Before build().
    void setCamouflage(bool on) { terrain_.setCamouflage(on); }
    void rebuildTerrain(Renderer& r, ResourceManager& res, const GameWorld& world);
    /// The world height the planes are drawn around (ParallaxBackground::setReferenceY): the level's middle after a
    /// build; in L'Outremonde, GameScene gives the middle of the ROOM the player is in. The regions' planes follow.
    void setParallaxReference(float y);
    /// L'Outremonde (docs/OUTREMONDE.md, « Le décor d'une région »): the planes, the background colour and the ambient
    /// light shown are those of the region `id` (what it does not declare, and "" or an unknown region: the level's
    /// own), reached by a fade of kRegionFade seconds of the world's shown time — none for the first region shown.
    /// render() and renderBackground() call it with the region of the room the watched player is in (the pause map
    /// shows the same). Display only.
    void showRegion(const std::string& id);
    const std::string& shownRegion() const { return region_; }
    float regionFade() const { return regionFade_; }  // 0: the region left alone … 1: the region shown alone
    /// The background colour and the ambient light shown now (the fade between two regions included).
    Color backgroundColorShown(const LevelData& lvl) const;
    Color ambientLightShown(const LevelData& lvl) const;
    static constexpr float kRegionFade = 0.6f;
    /// The level's background colour and its far planes, laid out for `view` (2.193: the pause map, behind its picture).
    void renderBackground(Renderer& r, const GameWorld& world, const WorldView& view, bool mapView);
    void render(Renderer& r, ResourceManager& res, GameWorld& world, const WorldView& view, float alpha,
                const RenderOptions& opt);
    const TerrainRenderer& terrain() const { return terrain_; }
    /// 2.62, a team: the colour of each player (souls, standby ghosts). Display only.
    void setTeamColors(std::vector<Color> colors) { teamColors_ = std::move(colors); }
    Color teamColor(int i) const;
    /// 2.75, display only: the players of this computer (bit i: player i), drawn fully opaque; the
    /// others (online teammates, simulated players) semi-transparent with an outline of their colour,
    /// so that they never hide this computer's player. Every bit set (the default): all opaque.
    void setOpaquePlayers(uint32_t mask) { opaquePlayers_ = mask; }
    uint32_t opaquePlayers() const { return opaquePlayers_; }
    /// One PC with several players (display only): every player of this computer stays opaque, each with the outline of
    /// its colour too (its « J1 » … tag over it: the HUD), so that nobody takes another for themselves.
    void setOutlineOpaque(bool on) { outlineOpaque_ = on; }
    bool outlineOpaque() const { return outlineOpaque_; }
    /// The opacity of another player's body (display only; tests): clearly see-through (« je me confonds avec les
    /// autres »: at 0.5 it was taken for this computer's own player).
    static constexpr float kOtherPlayerOpacity = 0.35f;
    /// The opacity of the outline of its colour around it (display only; tests): only around its body
    /// (silhouetteOutline), never over it, so that its suit keeps its colours.
    static constexpr uint8_t kOtherPlayerOutlineAlpha = 235;
    /// 2.77, display only: where the soul of player `i` is drawn (its feet): it glides from where its
    /// player died to where it waits (GameWorld::TeamMember::soul), and again when it is moved (a liquid
    /// rising over it, a passage). `fallback` when it is not down.
    Vec2 soulShown(int i, Vec2 fallback) const {
        return i >= 0 && i < static_cast<int>(souls_.size()) && souls_[static_cast<size_t>(i)].down ? souls_[static_cast<size_t>(i)].at : fallback;
    }
    /// How long a soul takes to glide `distance` world pixels (seconds of the world).
    static float soulGlideTime(float distance) { return distance <= 0.5f ? 0.0f : std::min(1.0f, 0.3f + distance / 700.0f); }
    size_t lastLightCount() const { return lastLights_; }

private:
    void drawProjectiles(Renderer& r, GameWorld& world, float alpha, LightMap& lights, CoverageProbe* threats);
    void drawDebug(Renderer& r, GameWorld& world);
    /// 2.56, the Phénix's « Cendres »: ash falling over the arena and a grey veil away from Nova
    /// (around her the view stays clear; the HUD is drawn after the world, never veiled).
    void drawAshVeil(Renderer& r, GameWorld& world, const WorldView& view, float alpha);
    /// 2.62: the players of a team: in play as usual, a soul for a player down (its revival
    /// as a ring filling up), a grey ghost for a player in standby.
    void drawTeam(RenderContext& ctx, GameWorld& world);
    /// The outline of a sheet's silhouettes (silhouetteOutline), made once per sheet file; nullptr when
    /// it cannot be (no renderer, an unreadable file).
    const Texture* outlineOf(Renderer& r, const AnimationSet& set);
    std::vector<Color> teamColors_;
    uint32_t opaquePlayers_ = 0xFFFFFFFFu;
    bool outlineOpaque_ = false;
    std::unordered_map<std::string, TexturePtr> outlines_;  // display: by sheet file (TexturePtr null: none)
    struct SoulGlide {
        bool seen = false;  // drawn once on its feet: its next soul glides from where it died
        bool down = false;
        Vec2 from, to, at;
        float t = 0.0f, duration = 0.0f;
    };
    std::vector<SoulGlide> souls_;  // display: the souls as drawn (2.77)
    float soulClock_ = -1.0f;       // display: the world time of the last team drawn

    /// What a region declares of its backdrop (Region): its planes loaded, its colours.
    struct RegionLook {
        ParallaxBackground planes;
        bool ownPlanes = false;
        std::optional<Color> color, ambient;
    };
    void loadBackdrops(ResourceManager& res, const LevelData& lvl);
    /// The region of the watched player's room shown, its fade moved on by the world's shown time.
    void followRegion(const GameWorld& world);
    const RegionLook* look(const std::string& region) const;
    const ParallaxBackground& planesOf(const std::string& region) const;
    void drawPlanes(Renderer& r, const WorldView& view, bool foreground) const;

    TerrainRenderer terrain_;
    std::vector<std::string> camoShown_;  // (render(): the camouflaged objects found this frame)
    ParallaxBackground parallax_;
    outremonde::Layout regions_;                          // display: the rooms and regions of the level built
    std::unordered_map<std::string, RegionLook> looks_;   // display: by region id, those that declare something
    std::string region_, regionFrom_;                     // display: the region shown, the one it fades from
    bool regionKnown_ = false;                            // a first region was shown (the next one fades in)
    float regionFade_ = 1.0f;
    float regionClock_ = -1.0f;                           // display: the world time of the last backdrop drawn
    LightMap lights_;
    AnimationSetPtr projectiles_;
    std::vector<AnimationSetPtr> moreProjectiles_;  // the sheets after the first one (Projectile.h)
    TexturePtr ringTex_;
    size_t lastLights_ = 0;
    float ashVeil_ = 0.0f;     // display: how thick the Phénix's ashes are (fades in and out)
    float ashClock_ = -1.0f;   // display: the world time of the last frame drawn
};

}  // namespace cosmic
