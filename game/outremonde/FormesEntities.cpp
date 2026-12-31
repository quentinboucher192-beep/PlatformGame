// L'Outremonde, étape 3: the crack, the wire and the soft earth (FormesEntities.h).

#include "game/outremonde/FormesEntities.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include "engine/core/DetMath.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Formes.h"
#include "game/player/Player.h"

namespace cosmic {

namespace {
constexpr const char* kSheet = "sprites/objects/outremonde_formes";
constexpr const char* kBouleSheet = "sprites/objects/outremonde_boule";
constexpr float kTile = 16.0f;

/// A frame of a sheet turned by `angle` degrees about the middle of `dst` (mechart::drawSheet draws it upright).
void drawTurned(RenderContext& ctx, const std::string& name, const Rect& dst, Color tint, const Rect& part, float angle, const char* sheet = kSheet) {
    static std::map<std::string, std::map<std::string, Rect>> sheets;  // each read once
    std::map<std::string, Rect>& frames = sheets[sheet];
    if (frames.empty())
        if (auto j = ctx.res.json(std::string(sheet) + ".json"); j && j->contains("frames") && (*j)["frames"].is_object())
            for (auto& [k, v] : (*j)["frames"].items())
                if (v.is_array() && v.size() == 4) frames[k] = {v[0].get<float>(), v[1].get<float>(), v[2].get<float>(), v[3].get<float>()};
    auto it = frames.find(name);
    TexturePtr tex = ctx.res.texture(std::string(sheet) + ".png");
    if (it == frames.end() || !tex) return;
    const Rect src{it->second.x + part.x, it->second.y + part.y, std::min(part.w, it->second.w - part.x), std::min(part.h, it->second.h - part.y)};
    ctx.r.drawWorldTexture(*tex, &src, dst, tint, BlendMode::Alpha, false, angle);
}
/// Whether a player in `forme` is at `box` (within `reach` px of it): what shows a camouflaged passage of that form.
bool formAt(GameWorld& w, const Rect& box, outremonde::Forme forme, float reach) {
    bool at = false;
    w.forEachPlayer([&](Player& p) { at = at || (p.alive() && p.forme() == forme && p.box.expanded(reach).intersects(box)); });
    return at;
}
}  // namespace

// ----------------------------------------------------------------------------- crack / pipe

void CreviceEntity::init(GameWorld& w) {
    w.physics().add(box, ColliderKind::Solid, ColliderTag::MiniPass, this);
    look_ = mechart::lookNear(w, box);
    if (camouflaged()) hint_ = camo::hintFor(w, *this);
}

void CreviceEntity::update(GameWorld& w, float dt) {
    if (!camouflaged()) return;
    if (formAt(w, box, outremonde::Forme::Mini, 2.0f)) uncover();  // she walks in
    else camo::tick(w, *this, hint_, dt);
}

void CreviceEntity::render(RenderContext& ctx) {
    if (camouflaged() && !ctx.editor) return;  // the rock of the room (TerrainRenderer)
    // Its length in tiles of 16 px, each a variant; a crack keeps the tone of the rock around it, a pipe its metal.
    // The art runs left to right: turned a quarter for a passage that goes up.
    const bool up = upright(), pipe = tube();
    const uint32_t seed = mechart::seedOf(id());
    const Color tint = pipe ? mechart::metal(look_, {226, 226, 236, 255}) : Color::white();
    const char* base = pipe ? "tube" : "crack";
    const int variants = pipe ? 2 : 3;
    const float len = up ? box.h : box.w, thick = up ? box.w : box.h;
    int i = 0;
    for (float s = 0.0f; s < len - 0.01f; s += kTile, ++i) {
        const float l = std::min(kTile, len - s);
        const Rect part{0.0f, 0.0f, l, kTile};
        const std::string name = mechart::variant(base, variants, seed + static_cast<uint32_t>(i) * 7U);
        if (!up) {
            mechart::drawSheet(ctx, kSheet, name, {box.x + s, box.y, l, thick}, tint, &part);
            continue;
        }
        // A quarter turn about the cell's centre: the frame drawn lying, in a rect of the turned size.
        const Vec2 c{box.x + thick * 0.5f, box.y + s + l * 0.5f};
        drawTurned(ctx, name, {c.x - l * 0.5f, c.y - thick * 0.5f, l, thick}, tint, part, 90.0f);
    }
    // Something moves in it: dust in a crack, a draught in a pipe (one mote that travels its length).
    const float t = ctx.time * (pipe ? 1.6f : 0.7f) + static_cast<float>(seed % 97U) * 0.13f;
    const float k = t - std::floor(t);
    const int frame = static_cast<int>(ctx.time * 8.0f + static_cast<float>(seed % 4U)) & 3;
    const std::string mote = std::string(pipe ? "tube_air" : "crack_dust") + std::to_string(frame);
    const float span = std::max(0.0f, len - kTile);
    const Rect at = up ? Rect{box.x + (thick - kTile) * 0.5f, box.y + span * k, kTile, kTile} : Rect{box.x + span * k, box.y + (thick - kTile) * 0.5f, kTile, kTile};
    if (len >= kTile) mechart::drawSheet(ctx, kSheet, mote, at, Color{255, 255, 255, 200});
}

// ----------------------------------------------------------------------------- wire

void WireEntity::init(GameWorld& w) {
    collider_ = w.physics().add({box.x, box.y, box.w, std::max(4.0f, box.h)}, ColliderKind::OneWay, ColliderTag::LightOnly, this);
}

void WireEntity::fixedUpdate(GameWorld& w, float dt) {
    bool on = false;
    w.forEachPlayer([&](Player& p) {
        if (p.grounded() && p.groundCollider() == collider_) on = true, sagX_ = p.box.center().x;
    });
    sag_ = std::clamp(sag_ + (on ? dt : -dt) * 8.0f, 0.0f, 1.0f);  // display only
}

void WireEntity::render(RenderContext& ctx) {
    // Its line on the top edge (where she walks), a post at each end; it gives a pixel under her feet.
    const uint32_t seed = mechart::seedOf(id());
    int i = 0;
    for (float x = box.x; x < box.right() - 0.01f; x += kTile, ++i) {
        const float w = std::min(kTile, box.right() - x);
        const Rect part{0.0f, 0.0f, w, 8.0f};
        const float under = sag_ > 0.0f && std::abs(x + w * 0.5f - sagX_) < kTile ? std::round(sag_) : 0.0f;
        mechart::drawSheet(ctx, kSheet, mechart::variant("wire", 4, seed + static_cast<uint32_t>(i) * 5U), {x, box.y - 3.0f + under, w, 8.0f}, Color::white(), &part);
    }
    mechart::drawSheet(ctx, kSheet, "wire_post", {box.x - 4.0f, box.y - 4.0f, 8.0f, 16.0f});
    mechart::drawSheet(ctx, kSheet, "wire_post", {box.right() - 4.0f, box.y - 4.0f, 8.0f, 16.0f});
}

// ----------------------------------------------------------------------------- soft earth

void SoftEarthEntity::init(GameWorld& w) {
    cols_ = std::max(1, static_cast<int>(std::ceil(box.w / kCell - 0.01f)));
    rows_ = std::max(1, static_cast<int>(std::ceil(box.h / kCell - 0.01f)));
    cells_.assign(static_cast<size_t>(cols_ * rows_), {});
    for (int cy = 0; cy < rows_; ++cy)
        for (int cx = 0; cx < cols_; ++cx)
            cells_[static_cast<size_t>(cy * cols_ + cx)].collider = w.physics().add(cellRect(cx, cy), ColliderKind::Solid, ColliderTag::Soft, this);
    if (camouflaged()) hint_ = camo::hintFor(w, *this);
}

void SoftEarthEntity::update(GameWorld& w, float dt) {
    if (!camouflaged()) return;
    if (dug_ > 0) uncover();  // the Foreuse has dug into it
    else camo::tick(w, *this, hint_, dt);
}

void SoftEarthEntity::fixedUpdate(GameWorld& w, float dt) {
    for (Cell& c : cells_)
        if (c.dug) c.fresh += dt;
    w.forEachPlayer([&](Player& p) {
        if (p.forme() != outremonde::Forme::Foreuse || !p.alive()) return;
        // Touching it is enough to be carried: she goes in from a floor, a wall or a ceiling of earth.
        if (!p.box.expanded(1.0f).intersects(box)) return;
        p.markInEarth();
        const int x0 = std::max(0, static_cast<int>(std::floor((p.box.x - box.x) / kCell)));
        const int x1 = std::min(cols_ - 1, static_cast<int>(std::floor((p.box.right() - 0.01f - box.x) / kCell)));
        const int y0 = std::max(0, static_cast<int>(std::floor((p.box.y - box.y) / kCell)));
        const int y1 = std::min(rows_ - 1, static_cast<int>(std::floor((p.box.bottom() - 0.01f - box.y) / kCell)));
        for (int cy = y0; cy <= y1; ++cy)
            for (int cx = x0; cx <= x1; ++cx) {
                Cell& c = cells_[static_cast<size_t>(cy * cols_ + cx)];
                if (c.dug || !cellRect(cx, cy).intersects(p.box)) continue;
                c.dug = true;
                ++dug_;
                w.physics().setEnabled(c.collider, false);
                w.particles().emit("crumble_debris", cellRect(cx, cy).center(), 0.5f);
                if (dug_ % 3 == 1) w.playSound("sounds/crumble.wav", cellRect(cx, cy).center(), 0.35f, 1.5f);
            }
    });
}

void SoftEarthEntity::render(RenderContext& ctx) {
    if (camouflaged() && !ctx.editor) return;
    const uint32_t seed = mechart::seedOf(id());
    for (int cy = 0; cy < rows_; ++cy)
        for (int cx = 0; cx < cols_; ++cx) {
            const Cell& c = cells_[static_cast<size_t>(cy * cols_ + cx)];
            const Rect r = cellRect(cx, cy);
            const Rect part{0.0f, 0.0f, r.w, r.h};
            const uint32_t k = seed + static_cast<uint32_t>(cx) * 7U + static_cast<uint32_t>(cy) * 13U;
            const bool dug = c.dug && !ctx.editor;
            mechart::drawSheet(ctx, kSheet, mechart::variant(dug ? "earth_dug" : "earth", dug ? 2 : 3, k), r, Color::white(), &part);
            if (dug && c.fresh < 0.4f)  // crumbs fall from a cell just dug
                mechart::drawSheet(ctx, kSheet, "earth_fall" + std::to_string(std::min(3, static_cast<int>(c.fresh * 10.0f))), r, Color::white(), &part);
        }
}

// ----------------------------------------------------------------------------- gutter (the Boule's)

void GutterEntity::init(GameWorld&) {
    constexpr float r = 7.0f;     // half of the Boule: her centre runs this high over what carries her
    constexpr float kLevel = 8.0f;  // the level length at each end of a slope
    loop_ = obj_.propStr("style", "pente") == "looping";
    quarter_ = obj_.propStr("style", "pente") == "quart";
    hold_ = loop_ ? std::max(0.0f, obj_.prop<float>("vitesse_min", 0.0f)) : 0.0f;
    const float x0 = box.x, x1 = box.right(), top = box.y - r, bottom = box.bottom() - r;
    foot_ = bottom;
    pts_.clear();
    if (quarter_) {
        // Along its bottom, then a quarter of a ring up to its side, ending on 2 px straight up (she leaves it, and
        // falls back onto it, along that very line). « flip »: the ring on its left, the line still running left to right.
        const bool flip = obj_.prop<bool>("flip", false);
        ring_ = std::clamp(bottom - top - 2.0f, 8.0f, std::max(8.0f, box.w * 0.75f));
        constexpr int kArcs = 16;
        std::vector<Vec2> arc;
        for (int i = 0; i <= kArcs; ++i) {
            const float a = 1.5707963f * static_cast<float>(i) / static_cast<float>(kArcs);
            arc.push_back({ring_ * dmath::sin(a), ring_ * (1.0f - dmath::cos(a))});  // (the same line on every platform)
        }
        if (!flip) {
            pts_.push_back({x0, bottom});
            for (const Vec2& q : arc) pts_.push_back({x1 - ring_ + q.x, bottom - q.y});
            pts_.push_back({x1, bottom - ring_ - 2.0f});
        } else {
            pts_.push_back({x0, bottom - ring_ - 2.0f});
            for (auto q = arc.rbegin(); q != arc.rend(); ++q) pts_.push_back({x0 + ring_ - q->x, bottom - q->y});
            pts_.push_back({x1, bottom});
        }
        hub_ = bottom - ring_;
    } else if (loop_) {
        // Along its bottom to the middle, once around (up its far side first), and on along its bottom.
        ring_ = std::max(8.0f, (box.h - 2.0f * r) * 0.5f);
        const Vec2 c{box.center().x, bottom - ring_};
        hub_ = c.y;
        constexpr int kArcs = 48;
        pts_.push_back({x0, bottom});
        for (int i = 0; i <= kArcs; ++i) {
            const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(kArcs);
            pts_.push_back({c.x + ring_ * dmath::sin(a), c.y + ring_ * dmath::cos(a)});  // (the same line on every platform)
        }
        pts_.push_back({x1, bottom});
    } else {
        // The line runs left to right; « flip »: its high end is the left one.
        const bool flip = obj_.prop<bool>("flip", false);
        const float lead = std::min(kLevel, box.w * 0.25f);
        const float y0 = flip ? top : bottom, y1 = flip ? bottom : top;
        pts_ = {{x0, y0}, {x0 + lead, y0}, {x1 - lead, y1}, {x1, y1}};
    }
    along_.assign(pts_.size(), 0.0f);
    for (size_t i = 1; i < pts_.size(); ++i) along_[i] = along_[i - 1] + distance(pts_[i - 1], pts_[i]);
    len_ = along_.back();
    key_ = 2166136261u;
    for (const char ch : id()) key_ = (key_ ^ static_cast<uint8_t>(ch)) * 16777619u;
}

int GutterEntity::segment(float s) const {
    int lo = 0, hi = static_cast<int>(pts_.size()) - 2;
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        if (along_[static_cast<size_t>(mid)] <= s)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

Vec2 GutterEntity::at(float s) const {
    s = std::clamp(s, 0.0f, len_);
    const size_t i = static_cast<size_t>(segment(s));
    const float l = along_[i + 1] - along_[i];
    const float k = l > 0.0f ? (s - along_[i]) / l : 0.0f;
    return pts_[i] + (pts_[i + 1] - pts_[i]) * k;
}

Vec2 GutterEntity::tangent(float s) const {
    const size_t i = static_cast<size_t>(segment(std::clamp(s, 0.0f, len_)));
    const Vec2 d = pts_[i + 1] - pts_[i];
    const float l = d.length();
    return l > 0.0f ? d * (1.0f / l) : Vec2{1.0f, 0.0f};
}

float GutterEntity::ringSpeed(const PlayerConfig& boule, const outremonde::Reglages& r) const {
    // What her weight takes from her on the way to its top: v² = 2 g h, h twice its radius.
    return loop_ ? std::sqrt(4.0f * boule.gravity() * r[outremonde::Reglage::BouleGouttierePoids] * ring_) : 0.0f;
}

bool GutterEntity::holds(const PlayerConfig& boule, float s, float v) const {
    if (!loop_ || hold_ <= 0.0f) return true;
    const Vec2 c = at(s);
    if (c.y >= hub_) return true;  // its lower half carries her anyway
    // What she came in with: her speed now and the height she has climbed since its foot (v² + 2 g h is kept).
    const float g = boule.gravity() * outremonde::kRailGravity;
    return v * v + 2.0f * g * (foot_ - c.y) + 1.0f >= hold_ * hold_;
}

void GutterEntity::fixedUpdate(GameWorld& w, float dt) {
    shown_ = std::clamp(shown_ + (w.player().forme() == outremonde::Forme::Boule ? dt : -dt) * 3.0f, 0.0f, 1.0f);  // display only
    w.forEachPlayer([&](Player& p) {
        // A ring let go in its upper half by a Boule too slow for it (« vitesse_min »): she falls from there.
        if (p.formes().rail == this && !holds(p.config(), p.formes().railS, p.formes().railV)) return;
        p.holdRail(*this);
    });
    // It takes a Boule that rolls or falls onto its line: anywhere along a slope, on the two level ends of a ring.
    w.forEachPlayer([&](Player& p) {
        if (!p.rolling() || p.formes().rail || !p.alive() || p.state() == PlayerState::Hurt || p.state() == PlayerState::Dash) return;
        const Vec2 c = p.box.center(), was = p.prevBox.center();
        const size_t last = pts_.size() - 2;
        for (size_t i = 0; i <= last; ++i) {
            if (quarter_) {
                // A quarter pipe takes her anywhere along it, its steep part too: by her distance to each length of it.
                const Vec2 a = pts_[i], b = pts_[i + 1];
                const float l = distance(a, b);
                if (l < 0.01f) continue;
                const Vec2 t = (b - a) * (1.0f / l), n{-t.y, t.x};  // n: toward what carries her
                const float k = (c - a).x * t.x + (c - a).y * t.y;
                if (k < 0.0f || k > l) continue;
                const float under = (c - a).x * n.x + (c - a).y * n.y, before = (was - a).x * n.x + (was - a).y * n.y;
                if (under < -outremonde::kRailTouch || before > outremonde::kRailTouch) continue;
                const float v = p.vel.x * t.x + p.vel.y * t.y;
                if (std::abs(v) <= 20.0f && p.vel.y <= 20.0f) continue;
                const float s = along_[i] + k;
                if ((s >= len_ - 0.01f && v >= 0.0f) || (s <= 0.01f && v <= 0.0f)) continue;
                p.takeRail(*this, s, v);
                return;
            }
            if (loop_ && i != 0 && i != last) continue;
            const Vec2 a = pts_[i], b = pts_[i + 1];
            if (b.x - a.x < 0.5f || c.x < a.x || c.x > b.x) continue;
            const auto over = [&](Vec2 q) {  // how far under the line `q` is (px; negative: over it)
                const float k = std::clamp((q.x - a.x) / (b.x - a.x), 0.0f, 1.0f);
                return q.y - (a.y + (b.y - a.y) * k);
            };
            const float touch = w.formesReglages()[outremonde::Reglage::BouleGouttierePrise];
            if (over(c) < -touch || over(was) > touch) continue;  // not on it, or come from under it
            const Vec2 t = (b - a) * (1.0f / distance(a, b));
            const float v = p.vel.x * t.x + p.vel.y * t.y;
            if (std::abs(v) <= 20.0f && p.vel.y <= 20.0f) continue;  // at rest on its level end: not carried yet
            const float k = (c.x - a.x) / (b.x - a.x);
            const float s = along_[i] + (along_[i + 1] - along_[i]) * k;
            if ((s >= len_ - 0.01f && v >= 0.0f) || (s <= 0.01f && v <= 0.0f)) continue;  // leaving by this end
            p.takeRail(*this, s, v);
            return;
        }
    });
}

void GutterEntity::update(GameWorld& w, float) {
    if (!camouflaged()) return;
    bool ridden = false;
    w.forEachPlayer([&](Player& p) { ridden = ridden || p.formes().rail == this; });
    if (ridden) uncover();
}

void GutterEntity::render(RenderContext& ctx) {
    if (camouflaged() && !ctx.editor) return;  // nothing of it shows: no line, no strut, no light
    // Its channel under her line (7 px under her centre, turned along it), a length every 12 px; a slope stands on
    // struts down to the bottom of its rectangle. To Nova and the other forms: a faint line of the backdrop, nothing
    // to walk on; to the Boule: metal, and a light that runs along it.
    const float shown = ctx.editor ? 1.0f : shown_;
    const auto mix = [&](float a, float b) { return static_cast<uint8_t>(a + (b - a) * shown); };
    const Color tint{mix(92.0f, 255.0f), mix(108.0f, 255.0f), mix(150.0f, 255.0f), mix(105.0f, 255.0f)};
    const Color legs{mix(92.0f, 255.0f), mix(108.0f, 255.0f), mix(150.0f, 255.0f), mix(60.0f, 255.0f)};
    constexpr float r = 7.0f;
    const uint32_t seed = mechart::seedOf(id());
    if (!loop_)
        for (float x = box.x + 20.0f; x < box.right() - 12.0f; x += 32.0f) {
            // (the line over this x)
            float y = box.bottom();
            for (size_t i = 0; i + 1 < pts_.size(); ++i)
                if (x >= pts_[i].x && x <= pts_[i + 1].x && pts_[i + 1].x > pts_[i].x)
                    y = pts_[i].y + (pts_[i + 1].y - pts_[i].y) * (x - pts_[i].x) / (pts_[i + 1].x - pts_[i].x) + r + 3.0f;
            for (float sy = y; sy < box.bottom() - 0.01f; sy += kTile) {
                const float h = std::min(kTile, box.bottom() - sy);
                const Rect part{0.0f, 0.0f, 8.0f, h};
                mechart::drawSheet(ctx, kBouleSheet, "strut", {x - 4.0f, sy, 8.0f, h}, legs, &part);
            }
        }
    int i = 0;
    for (float s = 0.0f; s < len_; s += 12.0f, ++i) {
        const float mid = std::min(len_, s + 6.0f);
        const Vec2 t = tangent(mid), c = at(mid);
        const Vec2 n{-t.y, t.x};  // toward what carries her (under her on a level line)
        const Vec2 on = c + n * (r + 2.0f);
        const std::string name = mechart::variant("rail", 3, seed + static_cast<uint32_t>(i) * 7U);
        drawTurned(ctx, name, {on.x - 8.0f, on.y - 4.0f, 16.0f, 8.0f}, tint, {0.0f, 0.0f, 16.0f, 8.0f}, std::atan2(t.y, t.x) * 57.29578f, kBouleSheet);
    }
    // Lights run along it, the way it carries (display only).
    if (shown <= 0.0f) return;
    const int count = std::max(1, static_cast<int>(len_ / 110.0f));
    const float k = ctx.time * 120.0f / len_ + static_cast<float>(seed % 89U) * 0.11f;
    const int frame = static_cast<int>(ctx.time * 10.0f) & 3;
    for (int n = 0; n < count; ++n) {
        const float u = k + static_cast<float>(n) / static_cast<float>(count);
        const float s = (u - std::floor(u)) * len_;
        const Vec2 t = tangent(s), spark = at(s) + Vec2{-t.y, t.x} * (r + 1.0f);
        mechart::drawSheet(ctx, kBouleSheet, "rail_light" + std::to_string(frame), {spark.x - 5.0f, spark.y - 5.0f, 10.0f, 10.0f},
                           Color{255, 255, 255, static_cast<uint8_t>(235.0f * shown)});
        ctx.lights.add(spark, 26.0f, {57, 240, 216, static_cast<uint8_t>(150.0f * shown)});
    }
}

// ----------------------------------------------------------------------------- flap (the Boule's)

void FlapEntity::init(GameWorld& w) {
    collider_ = w.physics().add(box, ColliderKind::Solid, 0, this);
    look_ = mechart::lookNear(w, box);
    if (camouflaged()) hint_ = camo::hintFor(w, *this);
}

void FlapEntity::update(GameWorld& w, float dt) {
    if (!camouflaged()) return;
    if (open_) uncover();  // a Boule has pushed it
    else camo::tick(w, *this, hint_, dt);
}

bool FlapEntity::clear(GameWorld& w) const {
    bool taken = false;
    w.forEachPlayer([&](Player& p) { taken = taken || (p.alive() && p.box.intersects(box)); });
    for (const auto& e : w.enemies()) taken = taken || (e->alive() && e->box.intersects(box));
    w.physics().forEachIn(box, [&](const Collider& c) {  // a block pushed into it
        taken = taken || (c.id != collider_ && c.enabled && c.dynamic && c.kind == ColliderKind::Solid && c.box.intersects(box));
    });
    return !taken;
}

void FlapEntity::fixedUpdate(GameWorld& w, float dt) {
    bool pushed = false;
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || !p.rolling() || std::abs(p.vel.x) < w.formesReglages()[outremonde::Reglage::BouleBattant]) return;
        // Where she will be within two steps: it opens before she touches it, whoever moves first in a step.
        const float reach = std::abs(p.vel.x) * dt * 2.0f + 2.0f;
        Rect ahead = p.box;
        if (p.vel.x > 0.0f)
            ahead.w += reach;
        else
            ahead.x -= reach, ahead.w += reach;
        if (ahead.intersects(box)) pushed = true, side_ = signf(p.vel.x);
    });
    if (pushed && !open_) {
        open_ = true;
        w.physics().setEnabled(collider_, false);
        w.playSound("sounds/door_open.wav", box.center(), 0.6f, 1.4f);
        w.particles().emit("wall_dust", box.center(), 1.0f);
    }
    if (open_) {
        if (pushed || !clear(w)) {
            hold_ = 0.25f;
        } else if ((hold_ -= dt) <= 0.0f) {
            open_ = false;
            hold_ = 0.0f;
            w.physics().setEnabled(collider_, true);
            w.playSound("sounds/door_open.wav", box.center(), 0.4f, 0.8f);
        }
    }
    swing_ = std::clamp(swing_ + (open_ ? dt : -dt) * 9.0f, 0.0f, 1.0f);  // display only
}

void FlapEntity::render(RenderContext& ctx) {
    if (camouflaged() && !ctx.editor) return;
    // Its hinge on top, its plate hanging in tiles; pushed, the plate lifts to the side she went (turned about the hinge).
    const uint32_t seed = mechart::seedOf(id());
    const Color tint = mechart::metal(look_, {226, 226, 236, 255});
    const float angle = (ctx.editor ? 0.0f : swing_) * -78.0f * side_;
    const float rad = angle * 0.01745329f;
    const Vec2 hinge{box.center().x, box.y + 2.0f};
    int i = 0;
    for (float y = box.y; y < box.bottom() - 0.01f; y += kTile, ++i) {
        const float h = std::min(kTile, box.bottom() - y);
        // The middle of this tile, turned about the hinge.
        const Vec2 rel{0.0f, y + h * 0.5f - hinge.y};
        const Vec2 mid{hinge.x - rel.y * std::sin(rad), hinge.y + rel.y * std::cos(rad)};
        const std::string name = i == 0 ? "flap_top" : mechart::variant("flap", 2, seed + static_cast<uint32_t>(i) * 5U);
        drawTurned(ctx, name, {mid.x - box.w * 0.5f, mid.y - h * 0.5f, box.w, h}, tint, {0.0f, 0.0f, std::min(kTile, box.w), h}, angle, kBouleSheet);
    }
    mechart::drawSheet(ctx, kBouleSheet, "flap_hinge", {hinge.x - 8.0f, box.y - 4.0f, 16.0f, 8.0f}, tint);
}

// ----------------------------------------------------------------------------- grate

void GrilleEntity::init(GameWorld& w) {
    w.physics().add(box, ColliderKind::Solid, ColliderTag::ShadowPass, this);
    look_ = mechart::lookNear(w, box);
    if (camouflaged()) hint_ = camo::hintFor(w, *this);
}

void GrilleEntity::update(GameWorld& w, float dt) {
    if (!camouflaged()) return;
    if (formAt(w, box, outremonde::Forme::Ombre, 1.0f)) uncover();  // she slips into it
    else camo::tick(w, *this, hint_, dt);
}

void GrilleEntity::render(RenderContext& ctx) {
    if (camouflaged() && !ctx.editor) return;
    // Tiles of 16 px down from its top (the lintel first), across its width; iron in the tone of the place's metal.
    // A glint runs down one bar after another (display only).
    constexpr const char* kSheetOmbre = "sprites/objects/outremonde_ombre";
    const Color tint = mechart::metal(look_, {226, 226, 236, 255});
    const uint32_t seed = mechart::seedOf(id());
    int row = 0;
    for (float y = 0.0f; y < box.h - 0.01f; y += kTile, ++row) {
        const float h = std::min(kTile, box.h - y);
        for (float x = 0.0f; x < box.w - 0.01f; x += kTile) {
            const float w = std::min(kTile, box.w - x);
            const Rect part{0.0f, 0.0f, w, h};
            const std::string name = row == 0 ? std::string("grille_top") : mechart::variant("grille", 2, seed + static_cast<uint32_t>(row) * 5U);
            mechart::drawSheet(ctx, kSheetOmbre, name, {box.x + x, box.y + y, w, h}, tint, &part);
        }
    }
    const float t = ctx.time * 0.9f + static_cast<float>(seed % 89U) * 0.21f;
    const int bars = std::max(1, static_cast<int>(box.w / kTile)) * 3;
    const int which = static_cast<int>(t) % bars;
    const float k = t - std::floor(t);
    const float bx = box.x + static_cast<float>(which / 3) * kTile + (2.5f + 4.5f * static_cast<float>(which % 3)) - 1.0f;
    const int frame = std::min(3, static_cast<int>(k * 4.0f));
    if (box.h >= 2.0f * kTile)
        mechart::drawSheet(ctx, kSheetOmbre, "grille_glint" + std::to_string(frame), {bx, box.y + kTile * 0.5f + (box.h - 1.5f * kTile) * k, 4.0f, 8.0f},
                           Color{255, 255, 255, 200});
}

// ----------------------------------------------------------------------------- dust cloud

void PoussiereEntity::init(GameWorld& w) {
    collider_ = w.physics().add(box, ColliderKind::Solid, 0, this);
    look_ = mechart::lookNear(w, box);
    if (camouflaged()) hint_ = camo::hintFor(w, *this);
}

void PoussiereEntity::update(GameWorld& w, float dt) {
    if (!camouflaged()) return;
    if (blow_ > 0.0f || gone_) uncover();  // the rotor works at it
    else camo::tick(w, *this, hint_, dt);
}

void PoussiereEntity::fixedUpdate(GameWorld& w, float dt) {
    if (gone_) return;
    bool blown = false;  // the rotor's lift of her last step (her own step comes after the world's)
    w.forEachPlayer([&](Player& p) {
        blown = blown || (p.alive() && p.formes().spinning && p.box.expanded(w.formesReglages()[outremonde::Reglage::HelicoSouffle]).intersects(box));
    });
    blow_ = blown ? blow_ + dt : std::max(0.0f, blow_ - dt);
    blowTime_ = w.formesReglages()[outremonde::Reglage::HelicoSouffleTemps];
    if (blow_ < blowTime_) return;
    gone_ = true;
    w.physics().setEnabled(collider_, false);
    w.particles().emit("dust_run", box.center(), std::max(2.0f, box.w * box.h / 256.0f));
    w.playSound("sounds/glide_open.wav", box.center(), 0.7f, 0.8f);
}

void PoussiereEntity::render(RenderContext& ctx) {
    if (gone_ || (camouflaged() && !ctx.editor)) return;
    // Tiles of 16 px across it, each a frame further on so that it churns; thinner while the rotor works at it.
    constexpr const char* kSheetHelico = "sprites/objects/outremonde_helico";
    const Color base = mechart::metal(look_, {236, 230, 214, 255});
    const float thin = 1.0f - 0.5f * std::clamp(blow_ / blowTime_, 0.0f, 1.0f);
    const Color tint{base.r, base.g, base.b, static_cast<uint8_t>(255 * thin)};
    const uint32_t seed = mechart::seedOf(id());
    const int step = static_cast<int>(ctx.time * 5.0f + static_cast<float>(seed % 7U));
    int row = 0;
    for (float y = 0.0f; y < box.h - 0.01f; y += kTile, ++row) {
        const float h = std::min(kTile, box.h - y);
        int col = 0;
        for (float x = 0.0f; x < box.w - 0.01f; x += kTile, ++col) {
            const float w = std::min(kTile, box.w - x);
            const Rect part{0.0f, 0.0f, w, h};
            mechart::drawSheet(ctx, kSheetHelico, "dust" + std::to_string((step + row + col * 3) % 4), {box.x + x, box.y + y, w, h}, tint, &part);
        }
    }
    if (blow_ > 0.0f)  // puffs torn off its top
        for (int i = 0; i < 3; ++i) {
            const float k = std::fmod(ctx.time * 1.6f + i * 0.33f, 1.0f);
            mechart::drawSheet(ctx, kSheetHelico, "dust_puff" + std::to_string(std::min(2, static_cast<int>(k * 3.0f))),
                               {box.x + box.w * (0.2f + 0.3f * i) - 4.0f, box.y - 6.0f - k * 14.0f, 8.0f, 8.0f}, Color{255, 255, 255, 220});
        }
}

namespace outremonde {
void declarerFormes(std::map<std::string, EntityFactory::Creator>& registry) {
    registry["om_gouttiere"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<GutterEntity>(o); };
    registry["om_battant"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<FlapEntity>(o); };
    registry["crevice"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<CreviceEntity>(o); };
    registry["wire"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<WireEntity>(o); };
    registry["soft_earth"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<SoftEarthEntity>(o); };
    registry["om_grille"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<GrilleEntity>(o); };
    registry["om_poussiere"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<PoussiereEntity>(o); };
}
}  // namespace outremonde

}  // namespace cosmic
