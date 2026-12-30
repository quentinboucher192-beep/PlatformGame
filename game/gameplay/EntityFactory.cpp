#include "game/gameplay/EntityFactory.h"

#include "engine/core/ArenaHeap.h"

#include "game/gameplay/entities/BlackHole.h"
#include "game/gameplay/entities/ClockworkEntities.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/CrusherEntity.h"
#include "game/gameplay/entities/CrystalEntities.h"
#include "game/gameplay/entities/GeyserEntity.h"
#include "game/gameplay/entities/LavaSuitEntity.h"
#include "game/gameplay/entities/Mechanics3.h"
#include "game/gameplay/entities/Mechanics4.h"
#include "game/gameplay/entities/Mechanics5.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "game/gameplay/entities/Mechanics7.h"
#include "game/gameplay/entities/Mechanics8.h"
#include "game/gameplay/entities/Parcours.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/FormesEntities.h"

namespace cosmic {

namespace {
template <typename T>
EntityFactory::Creator make() {
    return [](const LevelObject& o) { return std::make_unique<T>(o); };
}
}  // namespace

std::map<std::string, EntityFactory::Creator>& EntityFactory::registry() {
    heap::ArenaOutside normalHeap;  // a global table: never in a savestate's arena (engine/core/ArenaHeap.h)
    static std::map<std::string, Creator> r = {
        {"moving_platform", make<MovingPlatformEntity>()},
        {"bubble", make<MovingPlatformEntity>()},  // 2.64: a carrying bubble (MovingPlatformEntity::bubble_)
        {"crumble_platform", make<CrumblePlatformEntity>()},
        {"altar", make<AltarEntity>()},  // 2.57: the Liche's crypt
        {"conveyor", make<ConveyorEntity>()},     // 2.58: the Titan's foundry
        {"press", make<PressEntity>()},
        {"valve_spot", make<ValveSpotEntity>()},
        {"power_gate", make<PowerGateEntity>()},
        {"bounce_pad", make<BouncePadEntity>()},
        {"ladder", make<LadderEntity>()},
        {"spikes", make<SpikesEntity>()},
        {"liquid", make<LiquidEntity>()},
        {"geyser", make<GeyserEntity>()},  // simulation 48
        {"crusher", make<CrusherEntity>()},      // simulation 50
        {"lava_suit", make<LavaSuitEntity>()},  // simulation 50
        {"crystal_block", make<CrystalBlockEntity>()},  // simulation 52: Les Cavernes de cristal
        {"crystal_melt", make<CrystalMeltEntity>()},
        {"crystal_regrow", make<CrystalRegrowEntity>()},
        {"crystal_chime", make<CrystalChimeEntity>()},    // simulation 52
        {"damage_zone", make<DamageZoneEntity>()},
        {"black_hole", make<BlackHoleEntity>()},  // simulation 47: La Mer de nuages
        {"slow_zone", make<SlowZoneEntity>()},
        {"laser", make<LaserEntity>()},
        {"checkpoint", make<CheckpointEntity>()},
        {"exit", make<ExitEntity>()},
        {"shard", make<CollectibleEntity>()},
        {"relic", make<CollectibleEntity>()},
        {"health_orb", make<CollectibleEntity>()},
        {"energy_orb", make<CollectibleEntity>()},
        {"power_unlock", make<PowerUnlockEntity>()},
        {"door", make<DoorEntity>()},
        {"lever", make<LeverEntity>()},
        {"receptor", make<ReceptorEntity>()},
        {"sign", make<SignEntity>()},
        {"trigger", make<TriggerEntity>()},
        {"combat_zone", make<CombatZoneEntity>()},
        {"camera_zone", make<CameraZoneEntity>()},
        {"secret_area", make<SecretAreaEntity>()},
        {"enemy", make<EnemySpawnEntity>()},
        {"decor", make<DecorEntity>()},
        {"light", make<LightEntity>()},
        {"emitter", make<EmitterEntity>()},
        {"heart_container", make<CollectibleEntity>()},
        {"grapple_point", make<GrapplePointEntity>()},
        {"updraft", make<UpdraftEntity>()},
        // Horlogerie (simulation 23): the mechanisms of the Échappement (ClockworkEntities.h).
        {"gear", make<GearEntity>()},
        {"pendulum", make<PendulumEntity>()},
        {"escapement", make<EscapementEntity>()},
        {"winding_key", make<WindingKeyEntity>()},
        {"time_field", make<TimeFieldEntity>()},
        {"flash_vine", make<FlashVineEntity>()},
        {"bud", make<BudEntity>()},
        {"thorn_wall", make<ThornWallEntity>()},
        {"snowflake", make<SnowflakeEntity>()},
        {"frozen_hourglass", make<FrozenHourglassEntity>()},
        {"time_loop", make<TimeLoopEntity>()},
        {"nova_echo", make<NovaEchoEntity>()},
        {"pressure_plate", make<PressurePlateEntity>()},
        {"rewind_stone", make<RewindStoneEntity>()},
        {"rising_rubble", make<RisingRubbleEntity>()},
        {"suspended_second", make<SuspendedSecondEntity>()},
        {"suspended_page", make<SuspendedPageEntity>()},
        {"clock_hand", make<ClockHandEntity>()},
        {"hour_clock", make<HourClockEntity>()},
        // 2.176: the mechanics of the editor (MechanicEntities.cpp).
        {"color_block", make<ColorBlockEntity>()},
        {"color_switch", make<ColorSwitchEntity>()},
        {"beat_platform", make<BeatPlatformEntity>()},
        {"boost_pad", make<BoostPadEntity>()},
        {"push_block", make<PushBlockEntity>()},
        {"melt_ice", make<MeltIceEntity>()},
        {"vanish_floor", make<VanishFloorEntity>()},
        {"current", make<CurrentEntity>()},
        {"gravity_zone", make<GravityZoneEntity>()},
        {"mini_planet", make<MiniPlanetEntity>()},
        {"color_key", make<ColorKeyEntity>()},
        {"key_door", make<KeyDoorEntity>()},
        {"portal", make<PortalEntity>()},
        {"cannon", make<CannonEntity>()},
        {"zipline", make<ZiplineEntity>()},
        {"pipe", make<PipeEntity>()},            // 2.186
        {"hit_block", make<HitBlockEntity>()},  // 2.186
        {"tide", make<TideEntity>()},
        {"balance", make<BalanceEntity>()},
        {"cracked_wall", make<CrackedWallEntity>()},
        {"bomb", make<BombEntity>()},
        {"dark_zone", make<DarkZoneEntity>()},
        {"circuit", make<CircuitEntity>()},
        {"carry_block", make<CarryBlockEntity>()},
        {"bounce_slope", make<BounceSlopeEntity>()},  // les parcours: a tilted bounce surface (Parcours.h)
    };
    static const bool omTypes = (outremonde::declarer(r), outremonde::declarerFormes(r), true);  // 2.192: L'Outremonde's own objects (never in the editor's list)
    (void)omTypes;
    return r;
}

std::unique_ptr<LevelEntity> EntityFactory::create(const LevelObject& obj) {
    auto it = registry().find(obj.type);
    if (it == registry().end()) return nullptr;
    return it->second(obj);
}

void EntityFactory::registerType(const std::string& type, Creator c) { registry()[type] = std::move(c); }

bool EntityFactory::knows(const std::string& type) { return registry().count(type) > 0; }

}  // namespace cosmic
