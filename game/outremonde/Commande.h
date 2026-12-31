#pragma once

// L'Outremonde, étape 2 (docs/OUTREMONDE.md « Le canal des commandes »): what the player orders that is not a key —
// an object used, a pile moved, a purchase — rides on the input of its step (InputFrame::command), as the choice of a
// power does (InputFrame::choice): the world applies it at the step it arrives with, so a recording of the inputs plays
// the same visit again. One order per step: 7 bits name it, three bytes are its arguments.
//
//   bit 31      InputFrame::kCommandStill: the step applies the order and simulates nothing (pause, shop)
//   bits 24-30  the order (Ordre), 0: none
//   bits 16-23  a      bits 8-15  b      bits 0-7  c
//
// The orders 1 to 15 are the objects' (this file); 16 to 31 are kept for the base (étape 4), 32 to 47 for the
// companions (étape 5): Partie::surOrdre gives each its handler, with the same three bytes. 48 puts a power on or away
// (docs/OUTREMONDE_POUVOIRS.md), 49 to 63 are the vif's and its armours' (Vif.h; 53 and up free).

#include <cstdint>

#include "game/gameplay/InputFrame.h"

namespace cosmic::outremonde {

enum class Ordre : uint8_t {
    Aucun = 0,
    Utiliser = 1,  // a: container, b: its slot
    Deplacer = 2,  // a: slot taken, b: slot it goes to, c: container taken from << 4 | container it goes to
    Trier = 3,     // a: container
    Acheter = 4,   // a: shop (its place in the catalogue's list), b: ware (its place in the shop's list)
    Rapide = 5,    // a: bag slot whose object becomes the quick object (255: none)
    Jeter = 6,     // a: container, b: its slot (the whole pile, left on the ground where Nova stands)
    Barre = 7,     // the bar of objects — a: BarreOp, b: its slot, c: bag slot pinned there (255: none)
    /// 2.212, le mode admin de la pause (docs/OUTREMONDE_VOYAGE.md « Mode admin »): b << 8 | c, the rank of a room in
    /// the world's admin list (Monde::salleDeRang). The world makes the visit again; the scene places her there for an
    /// administrator's account only (GameScene::outremondePrepare). 2.220: a 1, a boss of the list: its guardians fought
    /// again even if beaten (Etat::rejouer). 2.232: a 2, « Toutes les formes à l'essai » turned on or off (Etat::essaiFormes),
    /// the visit made again in the room of that rank (0xFFFF: where it would have gone).
    Admin = 14,
    // 16..31: la base (étape 4) · 32..47: les compagnons (étape 5)
    Base = 16,
    /// docs/OUTREMONDE_VOYAGE.md: b << 8 | c, the rank of a balise in the world as built (Partie::reseau), 0xFFFF the Seuil.
    /// Among the base's numbers (the one kept for « Téléporter »), handled by Partie::ordre before the base is asked.
    Voyager = 22,
    Compagnons = 32,
    Pouvoir = 48,     // a: the power's rank in Partie::trouves, b: 1 carried, 0 put away
    // 49..63: le vif et les armures
    VifForger = 49,   // a: Armure
    VifVerser = 50,   // one vif toward the next plate
    VifReparer = 51,  // every plate whole again
    VifPorter = 52,   // a: Armure
    VifLier = 53,     // 2.244, a: Armure — the Unisson worn: this armour's effect joins it, or leaves it when it is already there
};

/// What an order on the bar of objects does (Ordre::Barre, its byte a).
enum class BarreOp : uint8_t { Utiliser = 0, Choisir = 1, Epingler = 2 };

/// The containers an order names: the bag, then the chest open in front of Nova (étape 4: a chest of the base, the
/// linked chest).
inline constexpr uint8_t kSac = 0;
inline constexpr uint8_t kCoffreOuvert = 1;

struct Commande {
    Ordre ordre = Ordre::Aucun;
    uint8_t a = 0, b = 0, c = 0;
    bool immobile = false;  // InputFrame::kCommandStill

    constexpr uint32_t pack() const {
        return (immobile ? InputFrame::kCommandStill : 0u) | (static_cast<uint32_t>(ordre) & 0x7Fu) << 24 | static_cast<uint32_t>(a) << 16 |
               static_cast<uint32_t>(b) << 8 | static_cast<uint32_t>(c);
    }
    static constexpr Commande unpack(uint32_t v) {
        return {static_cast<Ordre>((v >> 24) & 0x7Fu), static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v),
                (v & InputFrame::kCommandStill) != 0};
    }
    static constexpr Commande utiliser(uint8_t conteneur, int slot) { return {Ordre::Utiliser, conteneur, static_cast<uint8_t>(slot), 0, false}; }
    static constexpr Commande deplacer(uint8_t de, int slotDe, uint8_t vers, int slotVers) {
        return {Ordre::Deplacer, static_cast<uint8_t>(slotDe), static_cast<uint8_t>(slotVers), static_cast<uint8_t>((de & 15u) << 4 | (vers & 15u)), false};
    }
    static constexpr Commande trier(uint8_t conteneur) { return {Ordre::Trier, conteneur, 0, 0, false}; }
    static constexpr Commande acheter(int boutique, int article) {
        return {Ordre::Acheter, static_cast<uint8_t>(boutique), static_cast<uint8_t>(article), 0, false};
    }
    static constexpr Commande rapide(int slot) { return {Ordre::Rapide, static_cast<uint8_t>(slot), 0, 0, false}; }
    static constexpr Commande barre(BarreOp op, int slot, int sacSlot = 255) {
        return {Ordre::Barre, static_cast<uint8_t>(op), static_cast<uint8_t>(slot), static_cast<uint8_t>(sacSlot), false};
    }
    static constexpr Commande jeter(uint8_t conteneur, int slot) { return {Ordre::Jeter, conteneur, static_cast<uint8_t>(slot), 0, false}; }
    static constexpr Commande pouvoir(int rang, bool porter) {
        return {Ordre::Pouvoir, static_cast<uint8_t>(rang), static_cast<uint8_t>(porter ? 1 : 0), 0, false};
    }
    static constexpr Commande vif(Ordre o, int a = 0) { return {o, static_cast<uint8_t>(a), 0, 0, false}; }
    static constexpr Commande admin(int rang, bool rejouer = false) {
        return {Ordre::Admin, static_cast<uint8_t>(rejouer ? 1 : 0), static_cast<uint8_t>(rang >> 8), static_cast<uint8_t>(rang), false};
    }
    static constexpr Commande adminFormes(int rang) {
        const int r = rang < 0 ? 0xFFFF : rang;
        return {Ordre::Admin, 2, static_cast<uint8_t>(r >> 8), static_cast<uint8_t>(r), false};
    }
    static constexpr Commande voyager(int rang) { return {Ordre::Voyager, 0, static_cast<uint8_t>(rang >> 8), static_cast<uint8_t>(rang), false}; }
    /// The same order, applied without a step of the world (given from the pause or a shop).
    constexpr Commande surPlace() const {
        Commande k = *this;
        k.immobile = true;
        return k;
    }
};

}  // namespace cosmic::outremonde
