// The level editor's notice about the entities deleted by an administrator (ADMINISTRATION › Ennemis,
// « Supprimer… », docs/ENEMY_FORMAT.md § 1): a player's own level that placed one had those objects removed when it
// was opened, and its file saved without them (LevelEditorScene::openLevel). The window says it once, with each
// object removed (the entity, where it was); « Compris » (Entrée, A, Échap, B, a click) closes it.

#include <cmath>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/GameServices.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

LevelEditorScene::DeletedNoticeLayout LevelEditorScene::deletedNoticeLayout(UIContext& ui, const Rect& c, const std::string& title,
                                                                            const std::string& text, const std::vector<std::string>& lines) {
    DeletedNoticeLayout L;
    L.titleSize = ui.fitFont(title, FontFace::Bold, 28, c.w, 0.7f);
    L.title = {c.x, c.y, c.w, ui.s(40)};
    float y = L.title.bottom() + ui.s(12);
    const float textH = ui.text().measureWrapped(text, FontFace::Body, ui.s(L.textSize), c.w).y;
    L.text = {c.x, y, c.w, textH};
    y += textH + ui.s(14);
    const float okH = ui.s(52);
    const float okW = std::min(c.w, ui.text().measure("Compris", FontFace::Bold, ui.s(L.okSize)).x + ui.s(60));
    L.ok = {c.right() - okW, c.bottom() - okH, okW, okH};
    // The list between the text and the button: as many lines as it holds (then « … et N autres »).
    const float lineH = ui.s(26);
    L.list = {c.x, y, c.w, std::max(0.0f, L.ok.y - ui.s(14) - y)};
    const size_t room = static_cast<size_t>(std::max(1.0f, std::floor(L.list.h / lineH)));
    const size_t shown = lines.size() <= room ? lines.size() : room - 1;
    for (size_t i = 0; i < shown; ++i) L.lines.push_back(ui.elide(lines[i], FontFace::Body, L.lineSize, c.w));
    if (shown < lines.size()) L.lines.push_back(ui.elide("… et " + std::to_string(lines.size() - shown) + " autres", FontFace::Body, L.lineSize, c.w));
    L.list.h = std::min(L.list.h, lineH * static_cast<float>(L.lines.size()));
    return L;
}

void LevelEditorScene::modalDeletedEnemies(const Rect& c) {
    UIContext& ui = g_.ui;
    const size_t n = removedObjects_.size();
    const std::string title = std::to_string(n) + (n > 1 ? " objets retirés : entité supprimée" : " objet retiré : entité supprimée");
    const std::string text =
        "Un administrateur a supprimé l'entité que ces objets plaçaient : elle n'existe plus pour les nouveaux niveaux. Ils ont été retirés de ce "
        "niveau et son fichier est enregistré sans eux.";
    std::vector<std::string> lines;
    for (const RemovedEnemyObject& o : removedObjects_)
        lines.push_back("« " + o.enemyName + " » (" + o.enemyId + ") · objet " + o.objectId + " · x " + std::to_string(static_cast<int>(std::lround(o.at.x))) +
                        ", y " + std::to_string(static_cast<int>(std::lround(o.at.y))));
    const DeletedNoticeLayout L = deletedNoticeLayout(ui, c, title, text, lines);
    ui.label(title, {L.title.x, L.title.center().y}, L.titleSize, ui.theme().warm, Align::Left, FontFace::Bold, VAlign::Middle);
    ui.labelWrapped(text, {L.text.x, L.text.y}, L.text.w, L.textSize, ui.theme().textDim);
    for (size_t i = 0; i < L.lines.size(); ++i)
        ui.label(L.lines[i], {L.list.x, L.list.y + ui.s(13) + ui.s(26) * static_cast<float>(i)}, L.lineSize, ui.theme().text, Align::Left, FontFace::Body,
                 VAlign::Middle);
    UIContext::ButtonStyle st;
    st.primary = true;
    st.small = true;
    st.fontSize = L.okSize;
    if (ui.button("deletedok", L.ok, "Compris", st)) modal_ = Modal::None;
}

}  // namespace cosmic
