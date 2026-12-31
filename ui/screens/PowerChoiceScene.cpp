#include "ui/screens/PowerChoiceScene.h"

#include <algorithm>
#include <optional>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Easing.h"
#include "game/GameServices.h"
#include "game/gameplay/InputFrame.h"
#include "game/powers/Power.h"
#include "ui/screens/GameScene.h"
#include "ui/widgets/Glyphs.h"

namespace cosmic {

namespace {
/// The offer the window answers: this player's own (a team, a raid), else the world's (alone).
const GameWorld::PowerOffer* offerOf(GameWorld* w, int seat) {
    if (!w) return nullptr;
    if (seat >= 0) return w->powerOfferFor(seat);
    return w->powerOffer() ? &*w->powerOffer() : nullptr;
}
}  // namespace

const char* PowerChoiceScene::waitText() {
    return "Le jeu attend votre choix. Un pouvoir remplacé reste sur la tablette : revenez le reprendre quand vous voulez.";
}

const char* PowerChoiceScene::goesOnText() {
    return "Les autres continuent de jouer : vous restez immobile et à l'abri le temps de choisir. Un pouvoir remplacé reste sur la tablette : "
           "revenez le reprendre quand vous voulez.";
}

void PowerChoiceScene::onEnter() {
    // Rules of cooperation 5: the others play on — the music is not lowered for a choice that stops nothing.
    if (!game_.worldGoesOn()) g_.app.audio().setMusicDuck(0.45f);
    g_.ui.setFocus("pchoice/slot0");
    padIndex_ = 0;
    if (const GameWorld::PowerOffer* offer = offerOf(game_.world(), game_.offerSeat()); offer && offer->conflictSlot >= 0) {
        g_.ui.setFocus("pchoice/slot" + std::to_string(offer->conflictSlot));
        padIndex_ = offer->conflictSlot;
    }
}

void PowerChoiceScene::onExit() {
    if (!game_.worldGoesOn()) g_.app.audio().setMusicDuck(1.0f);
}

void PowerChoiceScene::answer(uint8_t choice) {
    if (answered_) return;
    answered_ = true;
    game_.answerPowerOffer(choice);
    g_.uiSound(choice == InputFrame::kChoiceLeave ? "ui_back" : "ui_confirm", 0.6f);
    g_.app.popScene();
}

void PowerChoiceScene::render(float /*alpha*/) {
    UIContext& ui = g_.ui;
    ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
    HudArt art(ui.r(), ui.app().resources());
    GameWorld* w = game_.world();
    const GameWorld::PowerOffer* offer = offerOf(w, game_.offerSeat());
    const PowerDefinition* def = offer ? g_.content.power(offer->powerId) : nullptr;
    if (!w || !offer || !def || game_.offerAnsweredByAi()) {
        // Nothing to choose any more (level restarted...), or the AI plays this seat (2.95): just close.
        if (!answered_) {
            answered_ = true;
            g_.app.popScene();
        }
        ui.end();
        return;
    }
    float k = std::min(1.0f, t_ / 0.22f);
    art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{3, 5, 12, 255}.withAlphaF(0.72f * k));
    const auto& powers = w->playerAt(offer->player).powers();  // 2.75: the player it was offered to (a raid: any seat)
    int n = static_cast<int>(powers.size());
    // One PC with several players: only the pad of the player offered drives the window (the keyboard, the mouse
    // and the others' pads keep playing); the same cards, the same focus, the glyphs of that pad.
    PowerChoiceHost::PadNav nav;
    const bool padDriven = game_.padDriven(nav);
    const bool savedInput = ui.inputEnabled;
    std::optional<Glyphs::PadGlyphs> padGlyphs;
    auto enabledCard = [&](int i) { return i >= n || offer->conflictSlot < 0 || offer->conflictSlot == i; };
    bool padConfirm = false, padBack = false;
    if (padDriven) {
        padGlyphs.emplace(nav.style);
        ui.inputEnabled = false;
        padIndex_ = std::clamp(padIndex_, 0, n);
        if (!enabledCard(padIndex_)) padIndex_ = offer->conflictSlot >= 0 ? offer->conflictSlot : 0;
        const int step = nav.next ? 1 : nav.prev ? -1 : 0;
        for (int guard = 0; step != 0 && guard <= n; ++guard) {
            padIndex_ = (padIndex_ + step + n + 1) % (n + 1);
            if (enabledCard(padIndex_)) break;
        }
        padConfirm = nav.confirm && t_ > 0.15f;
        padBack = nav.back && t_ > 0.15f;
        ui.setFocus(padIndex_ >= n ? "pchoice/leave" : "pchoice/slot" + std::to_string(padIndex_));
    }
    const PowerTriggerInfo newUse = powerTriggerInfo(*def);
    const bool newFree = newUse.kind != PowerTrigger::SlotKey;
    float cardW = ui.s(220), gap = ui.s(18);
    float w0 = std::max(ui.s(1000), n * cardW + (n - 1) * gap + ui.s(80));
    // Heights measured first: the panel is as tall as what it holds.
    const float textX0 = ui.s(40) + ui.s(84) + ui.s(20);  // from the panel's left edge
    const float textRoom = w0 - textX0 - ui.s(40);
    const float descH = ui.text().measureWrapped(def->description, FontFace::Body, ui.s(20), textRoom).y;
    const float useH = ui.s(36);
    const float headH = std::max(ui.s(84), ui.s(50) + descH + ui.s(12) + useH);
    const float cardH = ui.s(214);
    const float footText = 17.0f;
    const std::string footer = game_.worldGoesOn() ? goesOnText() : waitText();
    const float footH = ui.text().measureWrapped(footer, FontFace::Body, ui.s(footText), w0 - ui.s(80)).y;
    float h0 = ui.s(34) + headH + ui.s(16) + ui.s(18) + ui.s(48) + cardH + ui.s(28) + ui.s(56) + ui.s(22) + footH + ui.s(26);
    h0 = std::min(h0, ui.screenH() - ui.s(20));
    Rect panel{(ui.screenW() - w0) * 0.5f, (ui.screenH() - h0) * 0.5f + (1.0f - applyEase(Ease::OutCubic, k)) * ui.s(30), w0, h0};
    ui.panel(panel, true, 18);
    art.rim(panel, ui.s(18), def->color.withAlpha(170), ui.s(2));

    // The new power, and how it is used: its own key in this level (2.31: whatever the slot it
    // takes), or (dashed gold frame) its move / « passif ».
    float x = panel.x + ui.s(40), y = panel.y + ui.s(34);
    Rect icon{x, y, ui.s(84), ui.s(84)};
    art.panel(icon, ui.s(14), {7, 11, 24, 255});
    if (newFree) Glyphs::drawFreePowerFrame(ui, icon, ui.s(14), ui.s(2.5f));
    else art.rim(icon, ui.s(14), def->color, ui.s(2));
    ui.icon("ui/icons_powers.png", def->icon, 32, icon.expanded(-ui.s(10)));
    const float tx = panel.x + textX0;
    const std::string title = "NOUVEAU POUVOIR : " + def->name;
    ui.label(title, {tx, y + ui.s(6)}, ui.fitFont(title, FontFace::Title, 30, textRoom), def->color, Align::Left, FontFace::Title);
    ui.labelWrapped(def->description, {tx, y + ui.s(50)}, textRoom, 20, ui.theme().textDim);
    const float uy = y + ui.s(50) + descH + ui.s(12) + useH * 0.5f;
    if (newFree) {
        const std::string how = newUse.kind == PowerTrigger::Passive ? "Passif : toujours actif" : newUse.how;
        Glyphs::drawFreePowerUse(ui, newUse.keys, how, {tx, uy}, ui.s(24));
    } else {
        const ResolvedPowerKey none;
        const ResolvedPowerKey* nk = game_.powerKeys().find(def->id);
        const float kh = ui.s(30), kw = Glyphs::drawPowerKey(ui, nk ? *nk : none, {tx, uy}, kh);
        const std::string t = "sa touche dans ce niveau, quel que soit son emplacement";
        const float troom = textRoom - kw - ui.s(10);
        ui.label(ui.elide(t, FontFace::Body, ui.fitFont(t, FontFace::Body, 18, troom), troom), {tx + kw + ui.s(10), uy}, ui.fitFont(t, FontFace::Body, 18, troom),
                 ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
    }
    y += headH + ui.s(16);
    ui.separator({panel.x + ui.s(40), y}, panel.w - ui.s(80));
    y += ui.s(18);
    std::string question;
    if (offer->conflictSlot >= 0 && offer->conflictSlot < n)
        question = powers[static_cast<size_t>(offer->conflictSlot)]->def().name + " utilise le même bouton : le remplacer ?";
    else
        question = "Vous portez déjà " + std::to_string(n) + " pouvoirs, le maximum de ce niveau. Lequel remplacer ?";
    ui.label(question, {panel.x + ui.s(40), y}, ui.fitFont(question, FontFace::Body, 22, panel.w - ui.s(80)), ui.theme().text);
    y += ui.s(48);

    // Carried powers, each with its own key (or, dashed gold frame, the move that uses it /
    // « passif »).
    ui.pushId("pchoice");
    float total = n * cardW + (n - 1) * gap;
    float cx = panel.center().x - total * 0.5f;
    for (int i = 0; i < n; ++i) {
        const Power& pw = *powers[static_cast<size_t>(i)];
        const PowerDefinition& pd = pw.def();
        Rect card{cx + i * (cardW + gap), y, cardW, cardH};
        UIContext::ButtonStyle st;
        st.enabled = offer->conflictSlot < 0 || offer->conflictSlot == i;
        bool chosen = ui.button("slot" + std::to_string(i), card, "", st);
        Rect ic{card.center().x - ui.s(30), card.y + ui.s(22), ui.s(60), ui.s(60)};
        const PowerTriggerInfo use = powerTriggerInfo(pw);
        const bool free = use.kind != PowerTrigger::SlotKey;
        art.panel(ic, ui.s(10), {7, 11, 24, 255});
        if (free) Glyphs::drawFreePowerFrame(ui, ic, ui.s(10), ui.s(2), st.enabled ? 1.0f : 0.4f);
        else art.rim(ic, ui.s(10), pd.color.withAlpha(st.enabled ? 255 : 90), ui.s(2));
        ui.icon("ui/icons_powers.png", pd.icon, 32, ic.expanded(-ui.s(8)), st.enabled ? Color::white() : Color{110, 120, 140, 255});
        float fs = ui.fitFont(pd.name, FontFace::Bold, 21, cardW - ui.s(20));
        ui.label(pd.name, {card.center().x, ic.bottom() + ui.s(12)}, fs, st.enabled ? ui.theme().text : ui.theme().textDim, Align::Center,
                 FontFace::Bold);
        // How it is used, centred, never wider than the card.
        const float kh = ui.s(26), ky = card.y + ui.s(146), room = cardW - ui.s(24);
        if (free) {
            const std::string t = use.kind == PowerTrigger::Passive ? "Passif" : "";
            float bw = Glyphs::drawFreePowerUse(ui, use.keys, t, {0.0f, 0.0f}, kh, 1.0f, false);
            float h = bw > room ? kh * room / bw : kh;
            bw = Glyphs::drawFreePowerUse(ui, use.keys, t, {0.0f, 0.0f}, h, 1.0f, false);
            Glyphs::drawFreePowerUse(ui, use.keys, t, {card.center().x - bw * 0.5f, ky}, h, st.enabled ? 1.0f : 0.5f);
        } else {
            const ResolvedPowerKey none;
            const ResolvedPowerKey* pk = game_.powerKeys().find(pd.id);
            float h = kh, kw = Glyphs::drawPowerKey(ui, pk ? *pk : none, {0.0f, 0.0f}, h, false);
            if (kw > room) {
                h = kh * room / kw;
                kw = Glyphs::drawPowerKey(ui, pk ? *pk : none, {0.0f, 0.0f}, h, false);
            }
            Glyphs::drawPowerKey(ui, pk ? *pk : none, {card.center().x - kw * 0.5f, ky}, h);
        }
        bool focusedNow = padDriven ? padIndex_ == i : ui.focused("slot" + std::to_string(i));
        const std::string action = st.enabled ? (focusedNow ? "Remplacer" : "Laisser ici en échange") : "Autre bouton";
        ui.label(action, {card.center().x, card.bottom() - ui.s(34)}, ui.fitFont(action, FontFace::Body, 17, cardW - ui.s(20)),
                 focusedNow ? ui.theme().accent : ui.theme().textDim, Align::Center);
        if (chosen && st.enabled) answer(static_cast<uint8_t>(i + 1));
        if (padDriven && padConfirm && padIndex_ == i && st.enabled) answer(static_cast<uint8_t>(i + 1));
    }
    y += cardH + ui.s(28);
    UIContext::ButtonStyle leave;
    bool doLeave = ui.button("leave", {panel.x + ui.s(40), y, ui.s(380), ui.s(56)}, "Laisser " + def->name + " ici", leave);
    ui.popId();
    ui.labelWrapped(footer, {panel.x + ui.s(40), y + ui.s(56) + ui.s(22)}, panel.w - ui.s(80), footText, ui.theme().textDim);
    float hx = panel.x + ui.s(40) + ui.s(380) + ui.s(36);
    hx += Glyphs::drawHint(ui, Action::MenuConfirm, "remplacer", {hx, y + ui.s(28)}, ui.s(28)) + ui.s(28);
    Glyphs::drawHint(ui, Action::MenuBack, "laisser", {hx, y + ui.s(28)}, ui.s(28));
    if (doLeave || (ui.backPressed() && t_ > 0.15f)) answer(InputFrame::kChoiceLeave);
    if (padDriven && (padBack || (padConfirm && padIndex_ >= n))) answer(InputFrame::kChoiceLeave);
    ui.end();
    ui.inputEnabled = savedInput;
}

}  // namespace cosmic
