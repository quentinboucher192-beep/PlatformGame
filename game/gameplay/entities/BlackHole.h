#pragma once
// La Mer de nuages (simulation 47, docs/OUTREMONDE.md « Le trou noir »): a black hole under a room that has no ground.
// Its band (the object's rect, the whole width of the room, about two tiles high) swallows whoever touches it: a short
// fall into its whirl (kSwallow s, her inputs ignored, she turns and shrinks toward its heart), « damage » hearts lost
// (the last one: the usual death), then she comes back on the last safe ground she stood on in this room (a platform or
// a cloud: the cloud where it is now), else where she came into the room, with the usual short invulnerability. Above
// it, « pull » tiles where Nova is drawn down, gently: a jump, the Dash or the Hélicoptère take her out of it. The
// creatures (bosses and flyers aside), the shots and the crates that fall into it are gone (no loot; a crate goes back
// to its place, never lost). Each player of a team for herself. Its rules run in fixedUpdate; its looks are display only
// (sprites/objects/black_hole.png, tools/assetgen/environment/black_hole.py).

#include <cstdint>
#include <vector>

#include "game/gameplay/Entity.h"

namespace cosmic {

class Player;

class BlackHoleEntity : public LevelEntity {
public:
    static constexpr int kMaxPlayers = 8;       // GameWorld::kMaxTeam
    static constexpr float kSwallow = 0.6f;     // s from the touch to the hearts lost
    static constexpr float kPullAccel = 260.0f;  // px/s² at the band (none at the top of the pull zone)

    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;

    /// The height of the pull zone above the band (px).
    float pullHeight() const;
    /// The area of the room above the band (a camera zone holding it, else the column over it up to the level's top).
    const Rect& room() const { return room_; }
    /// Player `i` (her index in the team) is being swallowed.
    bool swallowing(int i) const { return i >= 0 && i < kMaxPlayers && track_[i].t >= 0.0f; }
    /// Where player `i` would come back now (her last safe ground in the room, else her way in, else the level's).
    Vec2 comeBack(const GameWorld& w, int i) const;

private:
    struct Track {
        float t = -1.0f;      // ≥ 0: s since the band took her
        Vec2 from;            // her feet when it took her
        bool inRoom = false;  // she was in the room at the last step
        bool hasEntry = false;
        Vec2 entry;           // her feet when she came into the room
        bool hasGround = false;
        Vec2 ground;          // her feet on the last still ground she stood on there
        uint32_t cloud = 0;   // the moving ground she stood on last (0: the still one)
        float cloudX = 0.0f;  // her feet from its left edge
    };
    void step(GameWorld& w, Player& p, int i, float dt);
    void swallowStep(GameWorld& w, Player& p, Track& tr, float dt);
    void engulf(GameWorld& w);
    Track track_[kMaxPlayers];
    Rect room_;
};

}  // namespace cosmic
