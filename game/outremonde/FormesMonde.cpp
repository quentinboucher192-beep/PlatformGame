#include "game/outremonde/FormesMonde.h"

namespace cosmic::outremonde {

uint16_t formesEarned(const LevelData& built, const Layout& layout, const Save& save) {
    uint16_t earned = 0;
    for (const Room& room : layout.rooms) {
        const Forme f = formeOfRoom(built.metadata, room.id);
        if (f == Forme::Count) continue;
        int guardians = 0, beaten = 0;
        for (const LevelObject& o : built.objects)
            if (o.type == "enemy" && o.prop<bool>("boss", false) && room.rect.contains(o.rect.center())) {
                ++guardians;
                if (save.taken.contains(o.id)) ++beaten;
            }
        if (guardians > 0 && beaten == guardians) earned |= formeBit(f);
    }
    return earned;
}

uint16_t formesOffered(const LevelData& built) {
    uint16_t offered = 0;
    const Json rooms = jfield(jfield(built.metadata, "outremonde"), "rooms");
    if (!rooms.is_array()) return 0;
    for (const Json& r : rooms) {
        if (!r.is_object()) continue;
        const Forme f = formeFromId(jstr(r, "forme"));
        if (f != Forme::Count && f != Forme::Nova && formeInfo(f).ready) offered |= formeBit(f);
    }
    // Grand monde, step 5: the forms the world's other files give.
    if (const Json a = jfield(jfield(jfield(built.metadata, "outremonde"), "ailleurs"), "formes"); a.is_array())
        for (const Json& v : a)
            if (const Forme f = v.is_string() ? formeFromId(v.get<std::string>()) : Forme::Count; f != Forme::Count && f != Forme::Nova && formeInfo(f).ready)
                offered |= formeBit(f);
    return offered;
}

}  // namespace cosmic::outremonde
