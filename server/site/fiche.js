// The sheet of a texture (2.149, docs/online/SITE.md « Textures remplacées »), opened from the explorer's detail
// panel (#/assets?…&a=<path>&v=fiche): the original and every revision imported for its path, compared « avant /
// après » (side by side or one over the other with a slider, a sharp zoom, a checkerboard under the transparency;
// for a sheet, the clips of the animations that use it played on both versions); the server's checks; a PNG
// imported by dropping it or choosing it; the decisions (publish for every player, try in my own game first,
// reject, back to the original), each confirmed; the history, newest first, each revision clickable (a retired
// revision published again is the way back to it).
//
// Everything shown comes from the server (GET /site/assets/revisions); every decision is the server's to accept
// (it checks the status, the original, the lock) and answers with the history as it is after it.
//
// 2.150 (avis.js): the « Avis » under the asset (comments, replies, screenshots; never a decision), the card « Pour
// une IA d'images » (the sheet .zip) and, under the import, the command of the tool cosmic-assets that does the same.
//
// 2.151 (high resolution): a revision may be ×2 or ×4 of the original (the same grid at that scale; the server says
// its `scale` and, for the asset, the sizes it accepts). Every view shows both versions at the same size, the
// original's times the zoom: an image enlarged keeps sharp pixels, one made smaller (a ×4 at ×1) is smoothed.

import { clipsOf, loadImage, playClips } from "./anim.js";
import { ApiError, api, errorText, fileUrl, revisionFileUrl, uploadPng } from "./api.js";
import { closeAvis, renderAiCard, renderAvis } from "./avis.js";
import { fill, h } from "./dom.js";
import { N_, bytes, num, t, when } from "./i18n.js";

/** The checks' templates (server/src/pngCheck.ts CHECK_TEXTS): the site shows them in the language in use. */
const CHECK_TEMPLATES = new Set([
    N_("Asset du paquet actuel : image PNG de {0} × {1} pixels"),
    N_("Ce chemin n'est pas dans le paquet d'assets actuel."),
    N_("Aucun paquet d'assets n'est encore publié."),
    N_("Seules les images PNG peuvent être remplacées : cet asset est de type « {0} »."),
    N_("L'original n'est pas un fichier PNG lisible : il ne peut pas être remplacé."),
    N_("Affichage seulement : la simulation et les replays ne lisent pas ce fichier, les records restent valables."),
    N_("Fichier verrouillé ({0}) : le jeu s'en sert comme donnée (simulation, replays ou table), il ne peut pas être remplacé."),
    N_("Poids : {0} Ko, au plus 16 Mo"),
    N_("Fichier trop lourd : plus de 16 Mo."),
    N_("Fichier vide."),
    N_("Signature PNG"),
    N_("Pas un fichier PNG : sa signature manque."),
    N_("En-tête IHDR en premier : {0} × {1} pixels"),
    N_("En-tête IHDR absent ou mal placé : il doit suivre la signature."),
    N_("En-tête IHDR abîmé : CRC faux."),
    N_("En-tête IHDR invalide : méthode de compression, de filtre ou d'entrelacement inconnue."),
    N_("Image vide : 0 pixel de large ou de haut."),
    N_("{0} blocs entiers, CRC justes, jusqu'à IEND"),
    N_("Bloc « {0} » abîmé : CRC faux (octet {1})."),
    N_("Fichier tronqué : le bloc « {0} » dépasse la fin du fichier (octet {1})."),
    N_("Fichier tronqué : le bloc de fin IEND manque."),
    N_("Type de bloc invalide à l'octet {0}."),
    N_("{0} octets suivent la fin du PNG (IEND) : ils ne font pas partie de l'image."),
    N_("Bloc critique inconnu « {0} » : le jeu refuserait l'image."),
    N_("Bloc « {0} » répété."),
    N_("Bloc « {0} » mal placé : le jeu refuserait l'image."),
    N_("Données d'image (IDAT) coupées par d'autres blocs."),
    N_("Aucune donnée d'image (bloc IDAT)."),
    N_("Palette (PLTE) invalide pour ce format de couleur."),
    N_("Image à palette sans palette (PLTE)."),
    N_("Transparence (tRNS) invalide pour ce format : le jeu refuserait l'image."),
    N_("Bloc de fin IEND invalide (il doit être vide)."),
    N_("Image fixe (pas d'APNG)"),
    N_("PNG animé (APNG, bloc « {0} ») : le jeu n'en montrerait que la première image ; enregistre une image fixe."),
    N_("Format lu par le jeu : RVBA, {0} bits par canal"),
    N_("Format lu par le jeu : RVB, {0} bits par canal"),
    N_("Format lu par le jeu : niveaux de gris, {0} bits"),
    N_("Format lu par le jeu : gris avec transparence, {0} bits par canal"),
    N_("Format lu par le jeu : palette de {0} couleurs, {1} bits par pixel"),
    N_("Format de couleur que le jeu ne lit pas (type {0}, {1} bits)."),
    N_("16 bits par canal : le jeu les affiche en 8 bits."),
    N_("Mêmes dimensions que l'original : {0} × {1} pixels"),
    N_("Résolution ×{0} de l'original (acceptées : ×1, ×2 ou ×4)"),
    N_("Dimensions {0} × {1} : ce fichier n'accepte que la taille de l'original, {2} × {3} pixels (×2 dépasserait {4} pixels de côté ou {5} pixels en tout)."),
    N_("Dimensions {0} × {1} : tailles acceptées pour ce fichier : {2} × {3} (×1) ou {4} × {5} (×2), la même grille à l'échelle."),
    N_("Dimensions {0} × {1} : tailles acceptées pour ce fichier : {2} × {3} (×1), {4} × {5} (×2) ou {6} × {7} (×4), la même grille à l'échelle."),
    N_("Résolution ×{0} refusée : {1} × {2} pixels dépasse les limites du jeu ({3} pixels de côté, {4} pixels en tout) ; ce fichier accepte ×{5} au plus."),
    N_("Décompression complète : {0} octets de pixels, exactement la taille attendue"),
    N_("Données d'image illisibles : la décompression a échoué."),
    N_("Données d'image incomplètes : {0} octets décompressés pour {1} attendus."),
    N_("Données d'image en trop : plus que les {0} octets attendus."),
    N_("Filtre de ligne inconnu ({0}) dans les données d'image."),
    N_("Différent de l'original et des révisions déjà importées"),
    N_("Identique à l'original : rien à remplacer."),
    N_("Identique à la révision {0} de cet asset."),
    N_("Profil de couleur ({0}) ignoré par le jeu : il affiche les pixels tels quels, un navigateur peut les montrer un peu autrement."),
    N_("Capture trop lourde : plus de 2 Mo."),
    N_("Capture de {0} × {1} pixels : {2} × {3} au plus."),
]);
/** Checks that only inform (shown « i », not « ✓ »). */
const INFO_CHECKS = new Set(["unlocked", "depth16", "color_profile"]);

const STATUS = {
    original: N_("Original"),
    proposed: N_("En attente"),
    trial: N_("Essai en cours"),
    published: N_("En ligne"),
    retired: N_("Retirée"),
    rejected: N_("Refusée"),
};
const ZOOMS = ["fit", 1, 2, 4, 8];
const BACKGROUNDS = [
    ["checker", N_("Fond : damier")],
    ["dark", N_("Fond : sombre")],
    ["light", N_("Fond : clair")],
];
const ORIGINAL = "0";

let F = null;

/** A check in the language in use (its template when the site knows it, else the server's French text). */
export function checkText(c) {
    return CHECK_TEMPLATES.has(c.template) ? t(c.template, ...(Array.isArray(c.args) ? c.args : [])) : String(c.text ?? "");
}

function checkList(checks) {
    return h(
        "ul",
        { class: "checks" },
        checks.map((c) => {
            const info = c.ok && INFO_CHECKS.has(c.id);
            return h(
                "li",
                { class: c.ok ? (info ? "info" : "ok") : "bad" },
                h("span", { class: "check-mark", "aria-hidden": "true" }, c.ok ? (info ? "i" : "✓") : "✗"),
                h("span", { class: "sr-only" }, c.ok ? (info ? t("Information :") : t("Réussi :")) : t("Échoué :")),
                h("span", { class: "check-text" }, checkText(c)),
            );
        }),
    );
}

// ------------------------------------------------------------------ the revisions

const keyOf = (r) => (r.id === null ? ORIGINAL : String(r.id));
const revisionOf = (key) => F.data.revisions.find((r) => keyOf(r) === key) ?? null;
const named = (p) => (p?.username ? p.username : t("un compte supprimé"));

function labelOf(r) {
    if (!r) return "";
    return r.id === null ? t("Original") : t("Révision {0}", r.revision);
}

function statusText(r) {
    if (r.id === null) return r.live ? t("En ligne") : t("Remplacé");
    return t(STATUS[r.status] ?? STATUS.proposed);
}

function statusClass(r) {
    const s = r.id === null ? (r.live ? "published" : "retired") : r.status;
    return "pill state-" + s;
}

function srcOf(r, download = false) {
    if (!r) return null;
    if (r.id === null) return F.data.asset ? fileUrl(F.path, download) : null;
    return revisionFileUrl(r.id, r.sha256, download);
}

/** 2.151: the resolution of a version against the original's (1, 2 or 4; the original is ×1). */
function scaleOf(r) {
    return r && (r.scale === 2 || r.scale === 4) ? r.scale : 1;
}

/** The size of the PNG itself. */
function pngSizeOf(r) {
    const w = r?.width ?? 0;
    const hh = r?.height ?? 0;
    return w > 0 && hh > 0 ? { w, h: hh } : null;
}

/** The size the version is drawn at: the original's (a ×2 or ×4 counts each square of 2 × 2 or 4 × 4 pixels as one). */
function sizeOf(r) {
    const s = pngSizeOf(r);
    const k = scaleOf(r);
    return s ? { w: s.w / k, h: s.h / k } : null;
}

function metaOf(r) {
    const parts = [];
    const s = pngSizeOf(r);
    if (s) parts.push(`${num(s.w)} × ${num(s.h)} px`);
    if (scaleOf(r) > 1) parts.push(t("×{0} de l'original", scaleOf(r)));
    if (r.bytes > 0) parts.push(bytes(r.bytes));
    if (r.id === null) {
        if (r.game_version) parts.push(t("version du jeu {0}", r.game_version));
    } else parts.push(t("importée par {0} le {1}", named(r.by), when(r.created_at)));
    return parts.join(" · ");
}

/** The live revision (published), else the original. */
function liveKey() {
    const live = F.data.revisions.find((r) => r.id !== null && r.stored_status === "published");
    return live ? keyOf(live) : ORIGINAL;
}

/** What « après » shows first: my trial, else the newest proposal, else the live version. */
function defaultAfter() {
    const revs = F.data.revisions.filter((r) => r.id !== null);
    const mine = revs.find((r) => r.mine_trial);
    if (mine) return keyOf(mine);
    const pending = revs.filter((r) => r.stored_status === "proposed");
    if (pending.length) return keyOf(pending[pending.length - 1]);
    return liveKey();
}

/** What « avant » shows against `after`: what the players see now, or the original when `after` is what they see. */
function defaultBefore(after) {
    const live = liveKey();
    return after === live ? (after === ORIGINAL ? null : ORIGINAL) : live;
}

function choose(after) {
    F.after = after;
    F.before = defaultBefore(after);
    if (F.before === ORIGINAL && !F.data.asset) F.before = null;
}

// ------------------------------------------------------------------ the page

/**
 * Shows the sheet of the texture `path` in `box`. `env`: {manifest, byPath, trail(folder), starButton(asset),
 * failed(e), changed() — the explorer reads « Modifiés et propositions » again —, back(), importFile — a PNG to
 * import at once (« Remplacer par un PNG… » in the explorer), or null}.
 */
export async function renderFiche(box, path, env) {
    F = { path, env, box, data: null, mode: "side", zoom: "fit", bg: "checker", split: 50, upload: null, anim: null, observer: null };
    fill(box, h("p", { class: "dim" }, t("Lecture de la fiche…")));
    try {
        F.data = await api("GET", "/assets/revisions?path=" + encodeURIComponent(path));
    } catch (e) {
        if (e instanceof ApiError && e.sessionLost) return env.failed(e);
        fill(
            box,
            backBar(),
            h("p", { class: "error", role: "alert" }, errorText(e)),
        );
        return;
    }
    if (F?.box !== box) return;
    choose(defaultAfter());
    render();
    // A PNG chosen with « Remplacer par un PNG… » in the explorer's side panel: imported here, in view.
    if (env.importFile && F.importBox) {
        F.importBox.scrollIntoView({ block: "center" });
        if (!F.importBox.querySelector(".dropzone")) return;   // not replaceable after all: the box says why
        send(env.importFile);
    }
}

/** Stops what the sheet keeps running (its observer); the animations stop when their canvases leave the page. */
export function closeFiche() {
    F?.observer?.disconnect();
    F = null;
    closeAvis();
}

function backBar() {
    return h(
        "div",
        { class: "fiche-back" },
        h("button", { type: "button", class: "ghost", onclick: () => F.env.back() }, "← " + t("Retour à l'explorateur")),
    );
}

function render() {
    const d = F.data;
    const a = F.env.byPath.get(F.path) ?? null;
    F.compare = h("section", { class: "card compare", "aria-labelledby": "compare-title" });
    F.checksBox = h("section", { class: "card fiche-checks", "aria-labelledby": "checks-title" });
    F.importBox = h("section", { class: "card fiche-import", "aria-labelledby": "import-title" });
    F.decision = h("section", { class: "card fiche-decision", "aria-labelledby": "decision-title" });
    F.historyBox = h("aside", { class: "card fiche-history", "aria-labelledby": "history-title" });
    F.aiBox = isPng(d) ? h("section", { class: "card fiche-ai", "aria-labelledby": "ai-title" }) : null;
    F.avisBox = h("section", { class: "card fiche-avis", "aria-labelledby": "avis-title" });
    F.status = h("p", { class: "status-line", role: "status" });
    const pills = [];
    if (d.live_revision > 0) pills.push(h("span", { class: "pill state-published" }, t("Modifié · révision {0} en ligne", d.live_revision)));
    else pills.push(h("span", { class: "pill" }, t("Original en ligne")));
    const pending = d.revisions.filter((r) => r.id !== null && r.stored_status === "proposed").length;
    if (pending) pills.push(h("span", { class: "pill state-proposed" }, pending > 1 ? t("{0} propositions en attente", pending) : t("{0} proposition en attente", pending)));
    if (d.my_trial_revision) pills.push(h("span", { class: "pill state-trial" }, t("Essai dans mon jeu : révision {0}", d.my_trial_revision)));
    if (d.asset?.locked) pills.push(h("span", { class: "pill state-rejected" }, t("Verrouillé")));
    if (!d.asset) pills.push(h("span", { class: "pill state-rejected" }, t("Hors du paquet actuel")));
    const name = d.asset?.name ?? a?.name ?? F.path.slice(F.path.lastIndexOf("/") + 1);
    const crumbs = a && F.env.trail(a.folder) ? t("Assets") + " › " + F.env.trail(a.folder) : t("Assets");
    fill(
        F.box,
        backBar(),
        h(
            "header",
            { class: "fiche-head" },
            h("p", { class: "dim small crumbs" }, crumbs),
            h(
                "div",
                { class: "fiche-title" },
                h("h1", { class: "fiche-name", translate: "no" }, name),
                a ? F.env.starButton(a) : null,
            ),
            h("p", { class: "path", translate: "no" }, F.path),
            h("div", { class: "pills" }, pills),
        ),
        F.status,
        h(
            "div",
            { class: "fiche-body" },
            h("div", { class: "fiche-main" }, F.compare, h("div", { class: "fiche-pair" }, F.checksBox, F.importBox), F.decision, F.aiBox, F.avisBox),
            F.historyBox,
        ),
    );
    renderCompare();
    renderChecks();
    renderImport();
    renderDecision();
    renderHistory();
    if (F.aiBox)
        renderAiCard(F.aiBox, {
            path: F.path,
            anims: animationsOfSheet(),
            locked: !!d.asset?.locked,
            accepted: Array.isArray(d.asset?.accepted_sizes) ? d.asset.accepted_sizes : [],
            failed: (e) => F.env.failed(e),
        });
    renderAvis(F.avisBox, {
        path: F.path,
        revisions: d.revisions,
        revisionLabel: (r) => `${labelOf(r)} · ${statusText(r)}`,
        select: (key) => {
            if (!revisionOf(key)) return;
            choose(key);
            renderCompare();
            renderChecks();
            renderDecision();
            renderHistory();
            F.compare.scrollIntoView({ block: "start" });
            document.getElementById("fiche-after")?.focus({ preventScroll: true });
        },
        failed: (e) => F.env.failed(e),
    });
}

/** A PNG of the current pack: it has a sheet for an image AI, and may be replaced unless locked. */
function isPng(d) {
    return !!d.asset && d.asset.type === "image" && /\.png$/i.test(F.path);
}

function say(text, bad = false) {
    if (!F?.status) return;
    F.status.textContent = text;
    F.status.classList.toggle("error", bad);
    F.status.classList.toggle("ok", !bad && !!text);
}

// ------------------------------------------------------------------ compare

/** The animations of the manifest drawn from this sheet. */
function animationsOfSheet() {
    return F.env.manifest.assets.filter((x) => x.type === "animation" && x.sheet === F.path);
}

function chip(label, pressed, onclick, extra = {}) {
    return h("button", { type: "button", class: "chip small", "aria-pressed": pressed ? "true" : "false", onclick, ...extra }, label);
}

function revisionSelect(id, label, value, allowNone) {
    const options = [];
    if (allowNone) options.push(h("option", { value: "" }, t("(rien)")));
    for (const r of [...F.data.revisions].reverse()) {
        if (r.id === null && !F.data.asset) continue;
        options.push(h("option", { value: keyOf(r), selected: keyOf(r) === value }, `${labelOf(r)} · ${statusText(r)}`));
    }
    const select = h("select", { id }, options);
    select.addEventListener("change", () => {
        if (id === "fiche-after") F.after = select.value || null;
        else F.before = select.value || null;
        renderCompare();
        renderChecks();
        renderDecision();
        renderHistory();
        document.getElementById(id)?.focus();
    });
    return h("div", { class: "pick" }, h("label", { for: id }, label), select);
}

function renderCompare() {
    F.observer?.disconnect();
    F.observer = null;
    const anims = animationsOfSheet();
    if (F.mode === "anim" && !anims.length) F.mode = "side";
    const modes = h(
        "div",
        { class: "chips", role: "group", "aria-label": t("Affichage") },
        chip(t("Côte à côte"), F.mode === "side", () => setMode("side"), { "data-k": "mode-side" }),
        chip(t("Curseur superposé"), F.mode === "overlay", () => setMode("overlay"), { "data-k": "mode-overlay" }),
        anims.length ? chip(t("Animations"), F.mode === "anim", () => setMode("anim"), { "data-k": "mode-anim" }) : null,
    );
    const zooms = h(
        "div",
        { class: "chips", role: "group", "aria-label": t("Zoom") },
        ZOOMS.map((z) => chip(z === "fit" ? t("Ajuster") : `×${z}`, F.zoom === z, () => setZoom(z), { "data-k": `zoom-${z}` })),
    );
    const bgIndex = BACKGROUNDS.findIndex(([k]) => k === F.bg);
    const bgButton = h(
        "button",
        {
            type: "button",
            class: "ghost small",
            title: t("Change le fond sous les pixels transparents"),
            "data-k": "bg",
            onclick: () => {
                F.bg = BACKGROUNDS[(bgIndex + 1) % BACKGROUNDS.length][0];
                renderCompare();
                refocus(F.compare, "bg");
            },
        },
        t(BACKGROUNDS[bgIndex][1]),
    );
    const body = h("div", { class: "compare-body" });
    fill(
        F.compare,
        h("div", { class: "compare-head" }, h("h2", { id: "compare-title" }, t("Avant / après")), modes),
        h("div", { class: "compare-tools" }, zooms, bgButton),
        h(
            "div",
            { class: "picks" },
            revisionSelect("fiche-before", t("Avant"), F.before, true),
            revisionSelect("fiche-after", t("Après"), F.after, true),
        ),
        body,
    );
    const before = F.before ? revisionOf(F.before) : null;
    const after = F.after ? revisionOf(F.after) : null;
    if (!before && !after) {
        body.append(h("p", { class: "dim" }, t("Choisis une version à montrer.")));
        return;
    }
    if (F.mode === "overlay" && before && after) overlay(body, before, after);
    else if (F.mode === "anim") animations(body, anims, before, after);
    else sideBySide(body, before, after);
    if (F.mode === "overlay" && !(before && after)) body.prepend(h("p", { class: "dim small" }, t("Le curseur compare deux versions : choisis-en une « avant » et une « après ».")));
}

function setMode(m) {
    F.mode = m;
    renderCompare();
    refocus(F.compare, `mode-${m}`);
}

function setZoom(z) {
    F.zoom = z;
    renderCompare();
    refocus(F.compare, `zoom-${z}`);
}

/** After a part of the sheet is drawn again, the keyboard stays on the control that was used. */
function refocus(box, key) {
    for (const el of box.querySelectorAll("[data-k]")) if (el.dataset.k === key) return el.focus();
}

function bgClass() {
    return F.bg === "checker" ? "checker" : F.bg === "dark" ? "bg-dark" : "bg-light";
}

/** The scale of an image w × h in a stage `room` pixels wide: whole when it fits (sharp pixels), at most ×8. */
function scaleFor(w, hh, room) {
    if (F.zoom !== "fit") return F.zoom;
    if (w <= 0) return 1;
    const usable = Math.max(48, room);
    if (w > usable) return usable / w;
    return Math.max(1, Math.min(8, Math.floor(usable / w), Math.max(1, Math.floor(480 / Math.max(1, hh)))));
}

/**
 * Sizes the images of `stages` at the zoom chosen; again when the page changes width (zoom « Ajuster »). `size` is the
 * original's (sizeOf), `k` the image's resolution: a ×2 or ×4 shown smaller than its own pixels is smoothed.
 */
function sizeStages(stages) {
    const apply = () => {
        for (const { stage, img, size, k = 1 } of stages) {
            if (!size) continue;
            const room = stage.clientWidth - 16;
            const s = scaleFor(size.w, size.h, room);
            img.style.width = `${Math.max(1, Math.round(size.w * s))}px`;
            img.style.height = `${Math.max(1, Math.round(size.h * s))}px`;
            img.classList.toggle("pixelated", k === 1 || s >= k);
        }
    };
    apply();
    if (F.zoom === "fit" && typeof ResizeObserver === "function") {
        F.observer = new ResizeObserver(() => apply());
        for (const { stage } of stages) F.observer.observe(stage);
    }
}

function caption(side, r) {
    return h(
        "div",
        { class: "stage-caption" },
        h("p", { class: "stage-title" }, h("strong", {}, side), " · ", labelOf(r), " ", h("span", { class: statusClass(r) }, statusText(r))),
        h("p", { class: "dim small" }, metaOf(r)),
    );
}

function picture(r, label) {
    const src = srcOf(r);
    const img = src ? h("img", { src, alt: label, class: scaleOf(r) === 1 ? "pixelated" : "", decoding: "async", draggable: "false" }) : null;
    if (img) img.addEventListener("error", () => img.replaceWith(h("p", { class: "error small" }, t("L'image n'a pas pu être lue."))));
    return img;
}

function sideBySide(body, before, after) {
    const stages = [];
    const panel = (side, r) => {
        if (!r) return h("div", { class: "side-panel" }, h("p", { class: "stage-title" }, h("strong", {}, side)), h("p", { class: "dim small" }, t("(rien)")));
        const stage = h("div", { class: "stage " + bgClass(), tabindex: "0", "aria-label": `${side} · ${labelOf(r)}` });
        const img = picture(r, `${side} · ${labelOf(r)}`);
        if (img) stage.append(img);
        else stage.append(h("p", { class: "dim small" }, t("Pas de fichier pour cette version.")));
        stages.push({ stage, img, size: sizeOf(r), k: scaleOf(r) });
        return h("div", { class: "side-panel" }, caption(side, r), stage);
    };
    body.append(h("div", { class: "side-by-side" }, panel(t("Avant"), before), panel(t("Après"), after)));
    sizeStages(stages.filter((s) => s.img));
    // The two stages scroll together (a zoomed image: the same pixels side by side).
    if (stages.length === 2) {
        let busy = false;
        for (const [a, b] of [
            [stages[0].stage, stages[1].stage],
            [stages[1].stage, stages[0].stage],
        ])
            a.addEventListener("scroll", () => {
                if (busy) return;
                busy = true;
                b.scrollLeft = a.scrollLeft;
                b.scrollTop = a.scrollTop;
                requestAnimationFrame(() => (busy = false));
            });
    }
}

function overlay(body, before, after) {
    const stage = h("div", { class: "stage " + bgClass() });
    const imgBefore = picture(before, `${t("Avant")} · ${labelOf(before)}`);
    const imgAfter = picture(after, `${t("Après")} · ${labelOf(after)}`);
    const line = h("div", { class: "overlay-line", "aria-hidden": "true" });
    const layer = h("div", { class: "overlay" }, imgBefore, imgAfter ? h("div", { class: "overlay-after" }, imgAfter) : null, line);
    stage.append(layer);
    const range = h("input", {
        type: "range",
        id: "fiche-split",
        min: "0",
        max: "100",
        step: "1",
        value: String(F.split),
        "aria-valuetext": t("{0} % d'avant", F.split),
    });
    const place = () => {
        const x = Number(range.value);
        F.split = x;
        const after = layer.querySelector(".overlay-after");
        if (after) after.style.clipPath = `inset(0 0 0 ${x}%)`;
        line.style.left = `${x}%`;
        range.setAttribute("aria-valuetext", t("{0} % d'avant", x));
    };
    range.addEventListener("input", place);
    body.append(
        h("div", { class: "overlay-captions" }, caption(t("Avant"), before), caption(t("Après"), after)),
        stage,
        h(
            "div",
            { class: "split" },
            h("label", { for: "fiche-split" }, t("Curseur : avant à gauche, après à droite")),
            range,
        ),
    );
    // The size of the layer is the original's (a ×2 or ×4 is drawn at it too): the « after » layer sits on it.
    const size = sizeOf(before) ?? sizeOf(after);
    const stages = [];
    if (imgBefore) stages.push({ stage, img: imgBefore, size, k: scaleOf(before) });
    if (imgAfter) stages.push({ stage, img: imgAfter, size, k: scaleOf(after) });
    sizeStages(stages);
    place();
}

async function animations(body, anims, before, after) {
    const which = anims.find((x) => x.path === F.anim?.path) ?? anims[0];
    const animChips =
        anims.length > 1
            ? h(
                  "div",
                  { class: "chips", role: "group", "aria-label": t("Animation") },
                  anims.map((x) =>
                      chip(x.name, x === which, () => {
                          F.anim = { path: x.path, clip: null };
                          renderCompare();
                          refocus(F.compare, "anim-" + x.path);
                      }, { translate: "no", "data-k": "anim-" + x.path }),
                  ),
              )
            : h("p", { class: "dim small", translate: "no" }, which.name);
    body.append(animChips);
    const note = h("p", { class: "dim small" }, t("Lecture des clips…"));
    body.append(note);
    let def = null;
    let images;
    try {
        const r = await fetch(fileUrl(which.path), { credentials: "same-origin" });
        def = r.ok && which.bytes <= 1024 * 1024 ? await r.json() : null;
        images = await Promise.all([before, after].map((x) => (x && srcOf(x) ? loadImage(srcOf(x)).catch(() => null) : Promise.resolve(null))));
    } catch {
        def = null;
    }
    if (!body.isConnected) return;
    const { fw, fh, clips } = clipsOf(def, which);
    if (!def || !clips.length || fw <= 0 || fh <= 0) {
        note.textContent = t("Les clips de cette animation n'ont pas pu être lus.");
        note.classList.add("error");
        return;
    }
    note.remove();
    const clip = clips.find((c) => c.name === F.anim?.clip) ?? clips[0];
    F.anim = { path: which.path, clip: clip.name };
    const room = Math.max(64, Math.floor((body.clientWidth - 48) / 2));
    const scale = F.zoom === "fit" ? Math.max(1, Math.min(8, Math.floor(room / fw), Math.floor(320 / fh))) : F.zoom;
    const views = [];
    const panel = (side, r, image) => {
        if (!r) return h("div", { class: "side-panel" }, h("p", { class: "stage-title" }, h("strong", {}, side)), h("p", { class: "dim small" }, t("(rien)")));
        const canvas = h("canvas", { width: fw * scale, height: fh * scale, class: "anim", role: "img", "aria-label": t("{0} · {1}, clip {2}", side, labelOf(r), clip.name) });
        if (image) views.push({ canvas, image, k: scaleOf(r) });
        return h(
            "div",
            { class: "side-panel" },
            caption(side, r),
            h("div", { class: "stage " + bgClass() }, image ? canvas : h("p", { class: "error small" }, t("L'image n'a pas pu être lue."))),
        );
    };
    const panels = h("div", { class: "side-by-side" }, panel(t("Avant"), before, images[0]), panel(t("Après"), after, images[1]));
    const player = playClips(views, fw, fh, scale, clip);
    const pause = h("button", { type: "button", class: "ghost small", "aria-pressed": "false" }, t("Pause"));
    let playing = true;
    pause.addEventListener("click", () => {
        playing = !playing;
        player.setPlaying(playing);
        pause.textContent = playing ? t("Pause") : t("Lecture");
        pause.setAttribute("aria-pressed", playing ? "false" : "true");
    });
    const clipButtons = clips.map((c) =>
        chip(c.name, c === clip, (ev) => {
            F.anim.clip = c.name;
            player.setClip(c);
            for (const b of ev.currentTarget.parentElement.children) b.setAttribute("aria-pressed", b === ev.currentTarget ? "true" : "false");
        }, { translate: "no" }),
    );
    body.append(h("div", { class: "clip-bar" }, pause, h("div", { class: "chips", role: "group", "aria-label": t("Clips") }, clipButtons)), panels);
}

// ------------------------------------------------------------------ checks

function renderChecks() {
    const r = F.after ? revisionOf(F.after) : null;
    const title = h("h2", { id: "checks-title" }, t("Vérifications du serveur"));
    if (!r) {
        fill(F.checksBox, title, h("p", { class: "dim" }, t("Choisis une version « après » pour voir ses vérifications.")));
        return;
    }
    if (r.id === null) {
        const lines = [h("p", {}, F.data.asset ? t("Le fichier livré avec le jeu, dans son paquet d'assets (version {0}).", r.game_version ?? "—") : t("Cet asset n'est plus dans le paquet d'assets actuel."))];
        if (F.data.asset?.locked) lines.push(h("p", { class: "warn" }, t("Fichier verrouillé ({0}) : le jeu s'en sert comme donnée (simulation, replays ou table), il ne peut pas être remplacé.", F.data.asset.locked)));
        fill(F.checksBox, title, lines);
        return;
    }
    const extra = [];
    if (r.base_matches === false)
        extra.push(h("p", { class: "warn" }, t("Faite sur un autre original (une autre version du jeu) : elle ne peut plus être essayée ni publiée.")));
    else if (r.base_matches === null) extra.push(h("p", { class: "warn" }, t("Cet asset n'est plus dans le paquet d'assets actuel.")));
    fill(
        F.checksBox,
        title,
        h("p", { class: "dim small" }, t("{0}, à l'import du {1} :", labelOf(r), when(r.created_at))),
        r.checks.length ? checkList(r.checks) : h("p", { class: "dim" }, t("Aucune vérification enregistrée.")),
        extra,
    );
}

// ------------------------------------------------------------------ import

function renderImport() {
    const d = F.data;
    const title = h("h2", { id: "import-title" }, t("Importer une nouvelle version"));
    if (!d.asset) {
        fill(F.importBox, title, h("p", { class: "dim" }, t("Cet asset n'est plus dans le paquet d'assets actuel.")));
        return;
    }
    if (d.asset.type !== "image" || !/\.png$/i.test(F.path)) {
        fill(F.importBox, title, h("p", { class: "dim" }, t("Seules les images PNG peuvent être remplacées.")));
        return;
    }
    if (d.asset.locked) {
        fill(F.importBox, title, h("p", { class: "warn" }, t("Fichier verrouillé ({0}) : le jeu s'en sert comme donnée (simulation, replays ou table), il ne peut pas être remplacé.", d.asset.locked)));
        return;
    }
    const input = h("input", { type: "file", accept: "image/png,.png", class: "sr-only", id: "fiche-file", tabindex: "-1" });
    input.addEventListener("change", () => {
        const file = input.files?.[0];
        input.value = "";
        if (file) send(file);
    });
    const choose = h("button", { type: "button", class: "button", onclick: () => input.click() }, t("Choisir un fichier…"));
    const busy = !!F.upload?.busy;
    choose.disabled = busy;
    const zone = h(
        "div",
        { class: "dropzone" + (busy ? " busy" : "") },
        h("p", {}, t("Glisse un PNG ici")),
        h("p", { class: "dim small" }, t("ou")),
        choose,
        input,
    );
    zone.addEventListener("dragover", (ev) => {
        ev.preventDefault();
        if (ev.dataTransfer) ev.dataTransfer.dropEffect = busy ? "none" : "copy";
        zone.classList.add("over");
    });
    zone.addEventListener("dragleave", () => zone.classList.remove("over"));
    zone.addEventListener("drop", (ev) => {
        ev.preventDefault();
        zone.classList.remove("over");
        const file = ev.dataTransfer?.files?.[0];
        if (file && !F.upload?.busy) send(file);
    });
    // 2.151: the sizes the server accepts for this file (×1, and ×2 or ×4 within the game's limits).
    const accepted = (Array.isArray(d.asset.accepted_sizes) ? d.asset.accepted_sizes : []).filter((x) => x.width > 0 && x.height > 0);
    const size = accepted.length
        ? t("Tailles acceptées pour ce fichier : {0} ; 16 Mo au plus.", accepted.map((x) => `${num(x.width)} × ${num(x.height)} (×${x.scale})`).join(", "))
        : d.asset.width > 0
          ? t("PNG de {0} × {1} pixels, comme l'original ; 16 Mo au plus.", d.asset.width, d.asset.height)
          : t("PNG de la taille de l'original ; 16 Mo au plus.");
    const hires =
        accepted.length > 1
            ? h("p", { class: "dim small" }, t("×2 ou ×4 : la même image, plus détaillée, sur la même grille à l'échelle ; le jeu la dessine à la taille de l'original."))
            : null;
    const result = [];
    if (F.upload?.message) result.push(h("p", { class: F.upload.bad ? "error" : "ok", role: F.upload.bad ? "alert" : null }, F.upload.message));
    if (F.upload?.checks?.length) result.push(checkList(F.upload.checks));
    // 2.150: the same import with the command-line tool (« Clés API et outil »), the next file name suggested.
    const next = Math.max(0, ...d.revisions.map((r) => r.revision ?? 0)) + 2;
    const stem = F.path.slice(F.path.lastIndexOf("/") + 1).replace(/\.png$/i, "");
    const tool = [
        h("p", { class: "dim small" }, t("Ou envoie-le avec l'outil en ligne de commande :")),
        h("pre", { class: "command", translate: "no" }, `cosmic-assets propose ${F.path} --file ${stem}_v${next}.png`),
    ];
    fill(F.importBox, title, h("p", { class: "dim small" }, size), hires, zone, tool, result);
}

async function send(file) {
    const max = F.data.max_bytes ?? 16 * 1024 * 1024;
    if (file.size > max) {
        F.upload = { busy: false, bad: true, message: t("Fichier trop lourd : plus de 16 Mo."), checks: null };
        renderImport();
        return;
    }
    F.upload = { busy: true, bad: false, message: t("Envoi de {0}…", file.name), checks: null };
    renderImport();
    const box = F.box;
    try {
        const res = await uploadPng(F.path, file);
        if (F?.box !== box) return;
        F.upload = { busy: false, bad: false, message: t("Révision {0} importée : elle attend une décision.", res.revision.revision), checks: null };
        await reload(String(res.revision.id));
        focusAfterRender();
        F.env.changed();
    } catch (e) {
        if (F?.box !== box) return;
        if (e instanceof ApiError && e.sessionLost) return F.env.failed(e);
        const checks = e instanceof ApiError && Array.isArray(e.details?.checks) ? e.details.checks : null;
        F.upload = { busy: false, bad: true, message: errorText(e), checks };
        renderImport();
    }
}

/** The whole sheet was drawn again: the keyboard goes on to the next decision, else the version chosen. */
function focusAfterRender() {
    (F.decision.querySelector("button:not(:disabled)") ?? F.historyBox.querySelector('.history-open[aria-pressed="true"]'))?.focus({ preventScroll: true });
}

/** Reads the history again (after an import or a decision), « après » on `after` when given. */
async function reload(after) {
    F.data = await api("GET", "/assets/revisions?path=" + encodeURIComponent(F.path));
    keepOrChoose(after);
    render();
}

function keepOrChoose(after) {
    if (after && revisionOf(after)) choose(after);
    else if (F.after && revisionOf(F.after)) {
        if (F.before && !revisionOf(F.before)) F.before = defaultBefore(F.after);
    } else choose(defaultAfter());
}

// ------------------------------------------------------------------ decisions

/** Asks before a decision: a modal dialog (Échap or « Annuler » cancels); `extra`: an element under the text. */
export function confirmAction(title, text, confirmLabel, danger = false, extra = null) {
    return new Promise((resolve) => {
        const ok = h("button", { type: "button", class: danger ? "button danger" : "button primary" }, confirmLabel);
        const cancel = h("button", { type: "button", class: "button ghost" }, t("Annuler"));
        const dialog = h(
            "dialog",
            { class: "confirm card", "aria-labelledby": "confirm-title" },
            h("h2", { id: "confirm-title" }, title),
            h("p", {}, text),
            extra,
            h("div", { class: "actions" }, ok, cancel),
        );
        let answer = false;
        ok.addEventListener("click", () => {
            answer = true;
            dialog.close();
        });
        cancel.addEventListener("click", () => dialog.close());
        dialog.addEventListener("close", () => {
            dialog.remove();
            resolve(answer);
        });
        document.body.append(dialog);
        dialog.showModal();
        cancel.focus();
    });
}

async function decide(route, body, done) {
    const box = F.box;
    for (const b of F.decision.querySelectorAll("button")) b.disabled = true;
    say(t("Envoi…"));
    try {
        F.data = await api("POST", route, body);
        if (F?.box !== box) return;
        F.upload = null;
        keepOrChoose(F.after);
        render();
        say(done);
        focusAfterRender();
        F.env.changed();
    } catch (e) {
        if (F?.box !== box) return;
        if (e instanceof ApiError && e.sessionLost) return F.env.failed(e);
        if (e instanceof ApiError && (e.code === "REVISION_CHANGED" || e.status === 409)) {
            try {
                await reload(F.after);
            } catch {
                // The message below still says why.
            }
        } else renderDecision();
        say(errorText(e), true);
    }
}

/** 2.151: who gets a ×2 or ×4 (a game of 2.149 or 2.150 only reads textures at the original's size). */
function hiresNote(r) {
    return t("×{0} de l'original : seuls les jeux 2.151 ou plus récents la reçoivent ; un jeu plus ancien l'ignore et garde la taille de l'original.", scaleOf(r));
}

function renderDecision() {
    const d = F.data;
    const r = F.after ? revisionOf(F.after) : null;
    const title = h("h2", { id: "decision-title" }, t("Décision"));
    const buttons = [];
    const notes = [];
    const applicable = !!d.asset && !d.asset.locked && d.asset.type === "image" && /\.png$/i.test(F.path);
    if (r && r.id !== null) {
        const label = labelOf(r);
        const usable = applicable && r.base_matches === true;
        if (r.stored_status === "proposed" || r.stored_status === "retired") {
            const republish = r.stored_status === "retired";
            const publish = h(
                "button",
                {
                    type: "button",
                    class: "button primary",
                    disabled: !usable,
                    onclick: async () => {
                        const live = d.live_revision > 0 ? t("La révision {0}, en ligne aujourd'hui, sera retirée (elle reste dans l'historique).", d.live_revision) : t("L'original ne sera plus montré.");
                        if (
                            await confirmAction(
                                republish ? t("Republier la révision {0} ?", r.revision) : t("Publier la révision {0} ?", r.revision),
                                t("Tous les joueurs verront cette version de {0}. {1}", F.path, live),
                                republish ? t("Republier pour tous les joueurs") : t("Publier pour tous les joueurs"),
                            )
                        )
                            decide("/assets/revision/publish", { id: r.id }, t("{0} est en ligne pour tous les joueurs.", label));
                    },
                },
                republish ? t("Republier cette révision") : t("Publier pour tous les joueurs"),
            );
            buttons.push(publish);
            if (r.mine_trial)
                buttons.push(
                    h(
                        "button",
                        {
                            type: "button",
                            class: "button",
                            onclick: async () => {
                                if (await confirmAction(t("Arrêter l'essai ?"), t("Ton jeu montrera de nouveau ce que voient les joueurs pour {0}.", F.path), t("Arrêter l'essai")))
                                    decide("/assets/revision/end-trial", { id: r.id }, t("Essai arrêté : ton jeu montre ce que voient les joueurs."));
                            },
                        },
                        t("Arrêter l'essai dans mon jeu"),
                    ),
                );
            else
                buttons.push(
                    h(
                        "button",
                        {
                            type: "button",
                            class: "button",
                            disabled: !usable,
                            onclick: async () => {
                                if (
                                    await confirmAction(
                                        t("Essayer la révision {0} dans ton jeu ?", r.revision),
                                        t("Seul ton jeu, connecté avec ce compte administrateur, la recevra ; les joueurs gardent ce qu'ils voient. Un essai d'une autre révision de cet asset est remplacé."),
                                        t("Essayer dans mon jeu"),
                                    )
                                )
                                    decide("/assets/revision/try", { id: r.id }, t("{0} : essai dans ton jeu.", label));
                            },
                        },
                        republish ? t("Essayer dans mon jeu") : t("Essayer d'abord dans mon jeu"),
                    ),
                );
            if (r.stored_status === "proposed")
                buttons.push(
                    h(
                        "button",
                        {
                            type: "button",
                            class: "button danger-outline",
                            onclick: async () => {
                                if (
                                    await confirmAction(
                                        t("Refuser la révision {0} ?", r.revision),
                                        t("Elle reste dans l'historique mais ne sera jamais servie au jeu ; les essais en cours s'arrêtent."),
                                        t("Refuser la proposition"),
                                        true,
                                    )
                                )
                                    decide("/assets/revision/reject", { id: r.id }, t("{0} refusée.", label));
                            },
                        },
                        t("Refuser la proposition"),
                    ),
                );
            if (!applicable) notes.push(h("p", { class: "warn small" }, d.asset ? t("Cet asset ne peut pas être remplacé.") : t("Cet asset n'est plus dans le paquet d'assets actuel.")));
            else if (r.base_matches === false) notes.push(h("p", { class: "warn small" }, t("Faite sur un autre original (une autre version du jeu) : elle ne peut plus être essayée ni publiée.")));
            if (r.trials.length) notes.push(h("p", { class: "dim small" }, t("Essayée par : {0}", r.trials.map((x) => (x.mine ? t("moi") : named(x.player))).join(", "))));
            if (scaleOf(r) > 1) notes.push(h("p", { class: "dim small" }, hiresNote(r)));
        } else if (r.stored_status === "published") {
            notes.push(h("p", {}, t("En ligne pour tous les joueurs depuis le {0} (par {1}).", when(r.published_at), named(r.published_by))));
            if (scaleOf(r) > 1) notes.push(h("p", { class: "dim small" }, hiresNote(r)));
        } else if (r.stored_status === "rejected") {
            notes.push(h("p", {}, t("Refusée le {0} par {1} : jamais servie au jeu.", when(r.decided_at), named(r.decided_by))));
        }
    } else if (r) {
        notes.push(h("p", {}, d.live_revision > 0 ? t("Les joueurs voient la révision {0} à la place de l'original.", d.live_revision) : t("C'est la version que voient les joueurs.")));
    } else notes.push(h("p", { class: "dim" }, t("Choisis une version « après » pour décider.")));
    const anyTrial = d.revisions.some((x) => x.id !== null && x.trials.length);
    if (d.live_revision > 0 || anyTrial)
        buttons.push(
            h(
                "button",
                {
                    type: "button",
                    class: "button danger-outline",
                    onclick: async () => {
                        const what = d.live_revision > 0 ? t("La révision {0} est retirée (elle reste dans l'historique et pourra être republiée).", d.live_revision) : "";
                        if (
                            await confirmAction(
                                t("Revenir à l'original ?"),
                                t("Plus aucun remplacement pour {0} : tous les jeux reprennent le fichier livré avec le jeu. {1} Les essais en cours s'arrêtent.", F.path, what),
                                t("Revenir à l'original"),
                                true,
                            )
                        )
                            decide("/assets/restore-original", { path: F.path }, t("Retour à l'original : plus aucun remplacement pour cet asset."));
                    },
                },
                t("Revenir à l'original"),
            ),
        );
    fill(
        F.decision,
        title,
        r && r.id !== null ? h("p", { class: "dim small" }, t("Pour : {0} ({1})", labelOf(r), statusText(r))) : null,
        notes,
        buttons.length ? h("div", { class: "actions" }, buttons) : null,
        h(
            "p",
            { class: "dim small note" },
            t(
                "Publier : le serveur sert ce fichier à tous les jeux, qui le téléchargent en arrière-plan ; un jeu hors ligne le reçoit à sa prochaine connexion, et un jeu dont l'original diffère (autre version du jeu) garde le sien. Essayer : seul ton jeu le reçoit. Affichage seulement : les parties, les replays et les records ne changent pas. Chaque décision va au Journal.",
            ),
        ),
    );
}

// ------------------------------------------------------------------ history

function renderHistory() {
    const items = [...F.data.revisions].reverse().map((r) => {
        const key = keyOf(r);
        const lines = [h("span", { class: "history-line" }, h("strong", {}, labelOf(r)), " ", h("span", { class: statusClass(r) }, statusText(r)))];
        if (r.id === null) lines.push(h("span", { class: "dim small" }, r.game_version ? t("Livré avec la version {0} du jeu", r.game_version) : t("Livré avec le jeu")));
        else {
            lines.push(h("span", { class: "dim small" }, `${named(r.by)} · ${when(r.created_at)}`));
            lines.push(h("span", { class: "dim small" }, scaleOf(r) > 1 ? t("×{0} de l'original", scaleOf(r)) : t("Taille de l'original (×1)")));
            if (r.stored_status === "published" && r.published_at) lines.push(h("span", { class: "dim small" }, t("Publiée le {0} par {1}", when(r.published_at), named(r.published_by))));
            else if (r.stored_status === "retired" && r.decided_at) lines.push(h("span", { class: "dim small" }, t("Retirée le {0} par {1}", when(r.decided_at), named(r.decided_by))));
            else if (r.stored_status === "rejected" && r.decided_at) lines.push(h("span", { class: "dim small" }, t("Refusée le {0} par {1}", when(r.decided_at), named(r.decided_by))));
            if (r.trials.length) lines.push(h("span", { class: "dim small" }, t("Essayée par : {0}", r.trials.map((x) => (x.mine ? t("moi") : named(x.player))).join(", "))));
        }
        const open = h(
            "button",
            {
                type: "button",
                class: "history-open",
                "data-k": "h-" + key,
                "aria-pressed": F.after === key ? "true" : "false",
                onclick: () => {
                    choose(key);
                    renderCompare();
                    renderChecks();
                    renderDecision();
                    renderHistory();
                    refocus(F.historyBox, "h-" + key);
                },
            },
            lines,
        );
        const src = srcOf(r, true);
        const download = src
            ? h("a", { class: "button small ghost", href: src, download: "", "aria-label": t("Télécharger : {0}", labelOf(r)) }, t("Télécharger"))
            : null;
        return h("li", { class: "history-item" + (F.after === key ? " selected" : "") }, open, download);
    });
    fill(
        F.historyBox,
        h("h2", { id: "history-title" }, t("Historique")),
        h("p", { class: "dim small" }, t("Choisis une version pour la comparer et décider ; republier une révision retirée la rétablit.")),
        h("ol", { class: "history" }, items),
    );
}

