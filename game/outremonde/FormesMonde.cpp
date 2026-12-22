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

}  // namespace cosmic::outremonde
