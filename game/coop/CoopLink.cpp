#include "game/coop/CoopLink.h"

#include "game/coop/CoopProtocol.h"

namespace cosmic {

Color coopColor(int seat) {
    // As the lobby and the HUD show them (docs/COOP.md): 1 cyan, 2 pink, 3 gold.
    static const Color kColors[3] = {{62, 230, 214, 255}, {255, 122, 184, 255}, {255, 210, 122, 255}};
    return kColors[seat < 0 ? 0 : seat > 2 ? 2 : seat];
}

CompanionLook companionFromLobby(const Json& seat) {
    CompanionLook look;
    const auto it = seat.is_object() ? seat.find("companion") : seat.end();
    if (!seat.is_object() || it == seat.end() || !it->is_array() || it->size() != 4) return look;
    int v[4];
    for (size_t i = 0; i < 4; ++i) {
        if (!(*it)[i].is_number_integer()) return look;
        v[i] = (*it)[i].get<int>();
        if (v[i] < 0 || v[i] > 65535) return look;
    }
    const auto sp = static_cast<uint8_t>(v[0]), st = static_cast<uint8_t>(v[1]), co = static_cast<uint8_t>(v[2]);
    const auto stars = static_cast<uint16_t>(v[3]);
    if (v[0] > 255 || v[1] > 255 || v[2] > 255 || !coopnet::companionValid(sp, st, co, stars)) return look;
    look.species = sp;
    look.stage = st;
    look.colour = co;
    look.stars = stars;
    return look;
}

}  // namespace cosmic
