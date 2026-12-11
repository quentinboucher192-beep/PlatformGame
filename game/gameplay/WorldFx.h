#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/Math.h"
#include "engine/rendering/Renderer.h"

namespace cosmic {

struct RenderContext;
class LightMap;
class ResourceManager;

/// Lot D of the textures (docs/ASSET_SPEC.md § 18): what the game world drew with plain shapes besides the bosses'
/// attacks (AttackFx) and the raids' marks (RaidMarkArt) — the revivals of the cooperation and of the raids first —
/// drawn with textures only: every call ends in Renderer::drawWorldTexture (or a soft glow). Display only: it reads
/// nothing of the simulation, it changes nothing in it.
///
/// The sheets are made by tools/assetgen/characters/world_fx.py:
///   animations/revive_fx.json         64x64 white frames (tinted by the game), drawn with linear filtering: the soul, its
///                                     heart, the strand of soul, the seal of the revival and its fill, the mark on the
///                                     ground, motes, the halo of a player choosing a power, the wake of a soul gliding;
///   animations/object_fx.json         64x64 white frames, linear filtering: the bubble and its burst, the frost nova, an
///                                     orb, a blade, the grapple's cord, the Maléfice's fetter, a gauge's bar, a star;
///   animations/level_parts.json       16x16 pixel art: the perch of embers, the belt, rollers, lamps, a needle, ice;
///   animations/level_parts_tall.json  16x32 pixel art: the housing of the Titan's press, its cylinders;
///   animations/crypt_altar.json       48x40 pixel art: the Liche's altar, its runes, eyes and candles; the foundry's valve;
///   animations/bip.json               32x32 pixel art: Bip, the tutorial's helper.
/// A missing sheet or clip draws nothing (never a fallback shape).
class WorldFx {
public:
    enum class Sheet : uint8_t { Revive, Objects, Parts, PartsTall, Altar, Bip, Count };

    explicit WorldFx(RenderContext& ctx);
    WorldFx(Renderer& r, ResourceManager& res, float time);

    Renderer& renderer() { return r_; }
    float time() const { return time_; }

    /// A frame of a clip (`frame` wraps round its frames) centred on `center`, `size` world px, turned `angleDeg`.
    void sprite(Sheet s, const char* clip, int frame, Vec2 center, Vec2 size, Color tint, BlendMode blend = BlendMode::Alpha,
                float angleDeg = 0.0f, bool flipX = false);
    /// The frame of a looping clip at the world's time (`fps` frames a second, `offset` seconds later).
    int frameAt(Sheet s, const char* clip, float fps, float offset = 0.0f);
    /// The frame count of a clip (0: missing).
    int frames(Sheet s, const char* clip);
    /// A clip seamless along x repeated from `a` to `b` (a square tile `width` world px a side), its pattern running
    /// toward `b` as `scroll` grows; `fadeEnds` world px at each end drawn fainter (its two ends soft).
    void tiled(Sheet s, const char* clip, int frame, Vec2 a, Vec2 b, float width, Color tint, float scroll = 0.0f,
               BlendMode blend = BlendMode::Additive, float fadeEnds = 0.0f);
    /// A clip stretched from `tail` to `head` (its frame's x along the segment), `width` world px across.
    void stretched(Sheet s, const char* clip, int frame, Vec2 tail, Vec2 head, float width, Color tint, BlendMode blend = BlendMode::Additive);
    /// A frame (or its part `sub`, in the frame's pixels) drawn into `dst` (world px), turned `angleDeg` round `pivot`
    /// (world px from dst's top left; null: its centre).
    void blit(Sheet s, const char* clip, int frame, const Rect& dst, Color tint = Color::white(), BlendMode blend = BlendMode::Alpha,
              const Rect* sub = nullptr, float angleDeg = 0.0f, const Vec2* pivot = nullptr);
    /// The part `sub` of a frame repeated along x across `dst`, each copy `tileW` world px wide, the pattern shifted
    /// `scroll` world px toward +x; the copies are cut at dst's two ends.
    void strip(Sheet s, const char* clip, int frame, const Rect& sub, const Rect& dst, float tileW, float scroll = 0.0f,
               Color tint = Color::white(), BlendMode blend = BlendMode::Alpha);
    /// A row of tiles across `dst`, each `tile` world px wide: `left`, `mid` (its frames in turn from `seed`, the last
    /// one cut), `right`; a single tile when dst is narrower than two.
    void row(Sheet s, const char* left, const char* mid, const char* right, const Rect& dst, float tile, Color tint = Color::white(),
             int seed = 0, BlendMode blend = BlendMode::Alpha);
    /// A frame drawn as a nine-slice into `dst`: its corners `border` frame px, `scale` world px for a frame px.
    void nineSlice(Sheet s, const char* clip, int frame, const Rect& dst, float border, float scale, Color tint = Color::white(),
                   BlendMode blend = BlendMode::Alpha);
    /// A gauge's bar (the capsule `bar` of object_fx) from `a` to `b`, `thick` world px thick, its ends round.
    void bar(Vec2 a, Vec2 b, float thick, Color tint, BlendMode blend = BlendMode::Alpha);
    /// A soft dot (the `orb` of object_fx) of radius `r` world px: a pip, a bead, a core of light.
    void dot(Vec2 c, float r, Color tint, BlendMode blend = BlendMode::Alpha);
    /// A soft zone (the nine-slice `zone` of object_fx: its body faint, its rim bright) filling `r`.
    void zone(const Rect& r, Color tint, BlendMode blend = BlendMode::Additive);
    /// A frame's texture and source rectangle, for drawing in screen space (the tutorial's Bip). False: missing.
    bool frameOf(Sheet s, const char* clip, int frame, const Texture*& tex, Rect& src);

private:
    struct Loaded {
        AnimationSetPtr set;
        TexturePtr tex;
        bool looked = false;
    };
    const AnimationSet* sheet(Sheet s, const Texture*& tex);
    const AnimationClip* clip(Sheet s, const char* name, const AnimationSet*& set, const Texture*& tex);

    Renderer& r_;
    ResourceManager& res_;
    float time_ = 0.0f;
    std::array<Loaded, static_cast<size_t>(Sheet::Count)> sheets_{};
};

/// The revivals (docs/COOP.md « Réanimer un allié »): a player down is a soul of its colour where it waits, over a mark
/// on the ground; the revival fills a seal of runes round it; while an ally holds « Interagir » near it, a strand of soul
/// joins them, motes running along it.
namespace revive {

/// One soul as drawn.
struct Soul {
    Vec2 at;                 // the soul's centre (it bobs)
    Vec2 ground;             // the feet where it waits (its mark on the ground)
    Color color;             // its seat's colour
    float progress = -1.0f;  // the revival (0..1), < 0: none under way
    bool canRevive = true;   // false: dimmed, no mark nor seal (no revival left)
    bool settled = true;     // false: still gliding to where it waits (no mark yet)
    int seed = 0;            // its seat: the motes and flicker of two souls never alike
};
/// The soul, its mark on the ground, its seal and its fill; its light added to `lights` (may be null).
void drawSoul(WorldFx& fx, const Soul& s, LightMap* lights);
/// The wake of a soul gliding from `from` to `at` (`k` 0..1 of its glide).
void drawGlide(WorldFx& fx, Vec2 from, Vec2 at, Color c, float k);
/// The strand of soul from the ally reviving (`hand`) to the soul (`soul`): `progress` 0..1 of the revival.
void drawStrand(WorldFx& fx, Vec2 hand, Vec2 soul, Color c, float progress);
/// The halo round a player choosing a power (set aside): `pulse` 0..1.
void drawAside(WorldFx& fx, Vec2 center, Color c, float pulse);

}  // namespace revive

/// Every sheet and the clips WorldFx draws (tests: each exists in its sheet, with at least this many frames).
const std::vector<std::pair<std::string, std::vector<std::pair<std::string, int>>>>& worldFxClipsUsed();

}  // namespace cosmic
