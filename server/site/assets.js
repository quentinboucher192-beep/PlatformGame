// Assets: the game's asset pack as ADMINISTRATION › Assets shows it (the manifest's folders, in its order),
// « Favoris » first, « Tous les assets » and « Modifiés » (2.149: the textures replaced online, tried or proposed;
// 2.151: every asset with two versions or more, in the same folders as the tree, a branch each); a search (name, path, folder, users) and filters by type; the thumbnails (loaded as they come into
// view) with a star each and the state of a replaced texture; the chosen asset's panel: its preview on a
// checkerboard (an animation plays its clips), what is known of it, what uses it, its downloads, and for an image
// its sheet (fiche.js: before / after, import, decisions, history). A replaced texture shows its published version
// in the thumbnails, the preview and the downloads (the ZIP too), and says so. The folder, the asset and the sheet
// are kept in the address (#/assets?f=…&a=…&v=fiche) and in this browser. 2.151 (bulk.js): PNGs, a folder or a .zip
// dropped on a folder become new revisions of the assets of the same name; in « Modifiés », Ctrl+clic chooses
// textures, and « Publier la sélection » / « Tout publier » publish their last proposal. 2.152 (atelier.js): Ctrl+clic
// in every folder, and « Redessiner avec Claude » opens the textures chosen in the Atelier Claude.

import { clipsOf, loadImage, playClips } from "./anim.js";
import { ApiError, api, errorText, fileUrl, revisionFileUrl, thumbUrl, zipUrl } from "./api.js";
import { addToAtelier, atelierOpen, atelierRunning, atelierState, autoResume, closeAtelier, forgetWork, pendingOf, renderAtelier, savedWork, setAutoResume } from "./atelier.js";
import { bulkBox, bulkInit, importDrop, importFiles, publishMany } from "./bulk.js";
import { fill, fold, h, load, save } from "./dom.js";
import { closeFiche, confirmAction, renderFiche } from "./fiche.js";
import { N_, bytes, num, t, tn, when } from "./i18n.js";

const KEY = "cosmic-site:assets";
const FAV = "@favoris";
const ALL = "@tous";
const MOD = "@modifies";
const SPECIAL = new Set([FAV, ALL, MOD]);
/** A folder of « Modifiés »: "@modifies:<folder id>", the assets of that folder (and below) with two versions or more. */
const MODP = MOD + ":";
const modFolderOf = (key) => (typeof key === "string" && key.startsWith(MODP) ? key.slice(MODP.length) : null);
/** A key of the tree that is not a folder of the manifest (no ZIP of its own). */
const isSpecial = (key) => SPECIAL.has(key) || modFolderOf(key) !== null;
/** A key that can be opened: a special entry, a folder of the manifest, or one of « Modifiés » that has assets. */
const knownKey = (key) => SPECIAL.has(key) || S.folderById.has(key) || (modFolderOf(key) !== null && (S.modCount.get(modFolderOf(key)) ?? 0) > 0);
const PAGE = 120;
/** Images without a thumbnail shown as they are up to this size in the grid. */
const RAW_THUMB_MAX = 512 * 1024;
const TEXT_PREVIEW_MAX = 200 * 1024;

const TYPE_LABEL = {
    image: N_("Image"),
    animation: N_("Animation"),
    sound: N_("Son"),
    music: N_("Musique"),
    font: N_("Police"),
    data: N_("Données"),
    text: N_("Texte"),
    other: N_("Autre"),
};
const TYPE_CHIP = {
    image: N_("Images"),
    animation: N_("Animations"),
    sound: N_("Sons"),
    music: N_("Musiques"),
    font: N_("Polices"),
    data: N_("Données"),
    text: N_("Textes"),
    other: N_("Autres"),
};
// 2.153: where a PNG texture stands (the « État » chips), with what each one means.
const STATE_CHIP = {
    todo: [N_("Non modifiés"), N_("Aucune révision : l'original reste à remplacer")],
    doing: [N_("En cours"), N_("En cours de dessin, ou une révision proposée ou en essai")],
    done: [N_("Modifiés"), N_("Une révision est en ligne")],
};
// 2.164: the resolution of a PNG texture online (the « Résolution » chips): its original, or a ×2 / ×4 revision published.
const SCALE_CHIP = {
    x1: [N_("×1"), N_("Pas de révision haute résolution en ligne : l'original ou une révision ×1")],
    x2: [N_("×2"), N_("Une révision ×2 est en ligne")],
    x4: [N_("×4"), N_("Une révision ×4 est en ligne")],
};
const GLYPH = { sound: "♪", music: "♫", font: "Aa", data: "{ }", text: "TXT", other: "•", image: "▦", animation: "▶" };

let S = null;
let ctx = null;
let listening = false;

function stateFromHash() {
    const q = location.hash.indexOf("?");
    const p = new URLSearchParams(q >= 0 ? location.hash.slice(q + 1) : "");
    return { folder: p.get("f"), asset: p.get("a"), fiche: p.get("v") === "fiche" };
}

function hashOf(fiche) {
    const p = new URLSearchParams();
    p.set("f", S.folder);
    if (S.asset) p.set("a", S.asset);
    if (fiche && S.asset) p.set("v", "fiche");
    return "#/assets?" + p.toString();
}

function remember() {
    history.replaceState(null, "", hashOf(S.fiche));
    save(KEY, { folder: S.folder, asset: S.asset, type: S.type, ext: S.ext, state: S.state, scale: S.scale });
}

function failed(e) {
    if (e instanceof ApiError && e.sessionLost) ctx.sessionLost(e);
    else say(errorText(e), true);
}

function say(text, bad = false) {
    if (!S?.status) return;
    S.status.textContent = text;
    S.status.classList.toggle("error", bad);
}

// ------------------------------------------------------------------ model

function index(manifest) {
    const byPath = new Map(manifest.assets.map((a) => [a.path, a]));
    const folderById = new Map(manifest.folders.map((f) => [f.id, f]));
    const children = new Map();
    manifest.folders.forEach((f, i) => {
        const list = children.get(f.parent) ?? [];
        list.push({ f, i });
        children.set(f.parent, list);
    });
    for (const list of children.values()) list.sort((a, b) => a.f.order - b.f.order || a.i - b.i);
    const count = new Map();
    const weight = new Map();
    for (const a of manifest.assets) {
        let id = a.folder;
        const seen = new Set();
        while (id && folderById.has(id) && !seen.has(id)) {
            seen.add(id);
            count.set(id, (count.get(id) ?? 0) + 1);
            weight.set(id, (weight.get(id) ?? 0) + a.bytes);
            id = folderById.get(id).parent;
        }
    }
    return { byPath, folderById, children: new Map([...children].map(([k, v]) => [k, v.map((x) => x.f)])), count, weight };
}

function trail(id) {
    const parts = [];
    const seen = new Set();
    while (id && S.folderById.has(id) && !seen.has(id)) {
        seen.add(id);
        const f = S.folderById.get(id);
        parts.unshift(tn(f.name));
        id = f.parent;
    }
    return parts.join(" › ");
}

function subtree(id) {
    const out = new Set([id]);
    const queue = [id];
    while (queue.length) for (const c of S.children.get(queue.shift()) ?? []) if (!out.has(c.id)) out.add(c.id), queue.push(c.id);
    return out;
}

function searchable(a) {
    if (!a._search) {
        const f = S.folderById.get(a.folder);
        const words = [a.name, a.path, a.folder, f ? f.name : "", trail(a.folder), t(TYPE_LABEL[a.type])];
        for (const u of a.uses) words.push(u.kind, tn(u.kind), u.name, tn(u.name));
        a._search = fold(words.join(" "));
    }
    return a._search;
}

/** The extension of a file of the pack, in small letters (« png », « json »…), "" without one. */
function extOf(a) {
    const m = /\.([^./]+)$/.exec(a.path);
    return m ? m[1].toLowerCase() : "";
}

/** Where a PNG texture stands (STATE_CHIP): « doing » (being drawn, or a revision proposed or tried), « done » (a
 *  revision online), « todo » (nothing yet); null for a file the site does not replace. */
function stateOf(a) {
    if (a.type !== "image" || !/\.png$/i.test(a.path) || a.locked) return null;
    const c = S.changes.get(a.path);
    if (S.aiLocks.has(a.path) || c?.proposals.length || c?.trials.length) return "doing";
    return c?.published ? "done" : "todo";
}

/** The scale online of a PNG texture (SCALE_CHIP): « x1 », « x2 », « x4 »; null for a file that is not one. */
function scaleOf(a) {
    if (a.type !== "image" || !/\.png$/i.test(a.path)) return null;
    return "x" + (S.changes.get(a.path)?.published?.scale ?? 1);
}

const CHIP_OF = { type: (a) => a.type, ext: extOf, state: stateOf, scale: scaleOf };
const CHIP_KEYS = ["type", "ext", "state", "scale"];
const chipsOn = () => CHIP_KEYS.some((k) => S[k] !== "all");

/** `list` through the chips (type, extension, state), but for the row `skip`: its own counts leave it aside. */
function chipFilter(list, skip = null) {
    for (const key of CHIP_KEYS) if (key !== skip && S[key] !== "all") list = list.filter((a) => CHIP_OF[key](a) === S[key]);
    return list;
}

/** The assets of the folder shown, through the search (the chips aside). */
function inView() {
    let list = S.manifest.assets;
    if (S.folder === FAV) list = list.filter((a) => S.favs.has(a.path));
    else if (S.folder === MOD) list = S.changeList.map((c) => S.byPath.get(c.path)).filter(Boolean);
    else if (modFolderOf(S.folder) !== null) {
        const set = subtree(modFolderOf(S.folder));
        list = S.changeList.map((c) => S.byPath.get(c.path)).filter((a) => a && set.has(a.folder));
    } else if (S.folder !== ALL) {
        const set = subtree(S.folder);
        list = list.filter((a) => set.has(a.folder));
    }
    const words = fold(S.query).split(/\s+/).filter(Boolean);
    if (words.length) list = list.filter((a) => words.every((w) => searchable(a).includes(w)));
    return list;
}

function visible() {
    return chipFilter(inView());
}

// ------------------------------------------------------------------ small texts

function duration(ms) {
    if (ms < 60000) return t("{0} s", num(ms / 1000, 1));
    const s = Math.round(ms / 1000);
    return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, "0")}`;
}

function infoOf(a) {
    if ((a.type === "image" || a.type === "animation") && a.width > 0) return `${num(a.width)} × ${num(a.height)}`;
    if ((a.type === "sound" || a.type === "music") && a.durationMs > 0) return duration(a.durationMs);
    return bytes(a.bytes);
}

/** The published revision of `path` (a texture replaced online), else null. */
function publishedOf(path) {
    return S.changes.get(path)?.published ?? null;
}

/** 2.151: the resolution of the published revision of `path` against the original's (1, 2 or 4). */
function liveScale(path) {
    const k = publishedOf(path)?.scale;
    return k === 2 || k === 4 ? k : 1;
}

/** The image the players see for `path`: its published revision, else the file of the pack. */
function liveImage(path, download = false) {
    const p = publishedOf(path);
    return p ? revisionFileUrl(p.id, p.sha256, download) : fileUrl(path, download);
}

function thumbSource(a) {
    const sha = S.manifest.pack.sha256;
    // A replaced texture: its published version (the pack's thumbnail is the original's).
    const published = publishedOf(a.type === "animation" ? a.sheet : a.path);
    if (published) return revisionFileUrl(published.id, published.sha256);
    if (a.thumb) return thumbUrl(a.path, sha);
    if (a.type === "image" && a.bytes <= RAW_THUMB_MAX) return fileUrl(a.path);
    if (a.type === "animation" && a.sheet) {
        const sheet = S.byPath.get(a.sheet);
        if (sheet?.thumb) return thumbUrl(sheet.path, sha);
        if (sheet && sheet.bytes <= RAW_THUMB_MAX) return fileUrl(sheet.path);
    }
    return null;
}

/** The state of a replaced texture, as small badges: published, proposals waiting, trials. */
function badgesOf(path) {
    const out = [];
    // A texture Claude draws in the atelier (GET /ai/locks): not to be drawn on two computers at once.
    const l = S.aiLocks.get(path);
    if (l) {
        // Who draws (this computer, the API key's name or the account) and how far, as said by the one drawing.
        const who = l.mine ? t("ce poste") : l.key ? l.key_name || t("{0} (clé API)", l.by || "?") : l.by || "?";
        const done = Number.isInteger(l.progress) ? t("{0} %", l.progress) : "";
        const title = l.mine ? t("En cours de dessin par Claude sur ce poste") : t("En cours de dessin par Claude sur un autre poste ({0})", who);
        out.push(["drawing", done ? `✎ ${done} · ${who}` : `✎ ${who}`, done ? `${title} · ${t("{0} % du dessin fait", l.progress)}` : title]);
    }
    const c = S.changes.get(path);
    if (!c) return out;
    if (c.published) out.push(["published", t("Modifié"), t("Révision {0} en ligne", c.published.revision)]);
    if (c.proposals.length) out.push(["proposed", t("Proposition"), c.proposals.length > 1 ? t("{0} propositions en attente", c.proposals.length) : t("{0} proposition en attente", c.proposals.length)]);
    if (c.trials.length) {
        const mine = c.trials.find((x) => x.mine);
        out.push(["trial", t("Essai"), mine ? t("Essai dans mon jeu : révision {0}", mine.revision) : t("Essai en cours")]);
    }
    // 2.151: a high-resolution version, published or proposed (one badge per scale: « ×2 », « ×4 »).
    for (const k of [2, 4]) {
        const what = [];
        if (c.published?.scale === k) what.push(t("révision {0} en ligne", c.published.revision));
        for (const p of c.proposals) if (p.scale === k) what.push(t("révision {0} proposée", p.revision));
        if (what.length) out.push(["hires", `×${k}`, t("×{0} de l'original : {1}", k, what.join(", "))]);
    }
    // 2.151: nothing online nor waiting, but other versions exist (refused or retired): « N versions ».
    if (out.every(([kind]) => kind === "drawing") && c.revisions > 0)
        out.push([
            "versions",
            t("{0} versions", c.revisions + 1),
            c.revisions > 1 ? t("L'original et {0} révisions refusées ou retirées", c.revisions) : t("L'original et 1 révision refusée ou retirée"),
        ]);
    return out;
}

function badgeRow(path) {
    const list = badgesOf(path);
    if (!list.length) return null;
    return h(
        "span",
        { class: "badges" },
        list.map(([kind, label, title]) => h("span", { class: "badge state-" + kind, title }, label, h("span", { class: "sr-only" }, " : " + title))),
    );
}

function thumbBox(a, cls) {
    const src = thumbSource(a);
    // A published ×2 or ×4 is made smaller in its thumbnail: smoothed, not pixelated.
    const sharp = liveScale(a.type === "animation" ? a.sheet : a.path) === 1;
    const img = src ? h("img", { src, alt: "", loading: "lazy", decoding: "async", class: sharp ? "pixelated" : "" }) : null;
    if (img) img.addEventListener("error", () => img.replaceWith(h("span", { class: "glyph", "aria-hidden": "true" }, GLYPH[a.type] ?? "•")));
    return h("span", { class: cls + " checker" }, img ?? h("span", { class: "glyph", "aria-hidden": "true" }, GLYPH[a.type] ?? "•"));
}

// ------------------------------------------------------------------ tree

function folderButton(key, label, count, depth) {
    // ✎: textures of this folder (or below) being drawn by Claude (the atelier, or a key).
    const drawing = key === ALL ? S.aiLocks.size : key === FAV || key === MOD ? 0 : (S.lockCount.get(key.startsWith(MODP) ? key.slice(MODP.length) : key) ?? 0);
    const what = drawing ? t("{0} {0|texture en cours|textures en cours} de dessin par Claude", drawing) : "";
    // The first entries (Favoris, Tous les assets, Modifiés) wrap rather than being cut.
    const b = h(
        "button",
        { type: "button", class: "tree-folder", title: drawing ? `${label} · ${what}` : label, "aria-current": S.folder === key ? "true" : false, onclick: () => openFolder(key) },
        h("span", { class: SPECIAL.has(key) ? "tree-label wrap" : "tree-label" }, label),
        drawing ? h("span", { class: "drawing-mark", "aria-hidden": "true" }, "✎") : null,
        drawing ? h("span", { class: "sr-only" }, what) : null,
        h("span", { class: "count" }, num(count)),
    );
    b.style.setProperty("--depth", String(depth));
    return b;
}

/** The folders under `parent`; `mod`: those of « Modifiés » (only the folders that hold a modified asset). */
function treeBranch(parent, depth, mod = false) {
    const kids = (S.children.get(parent) ?? []).filter((f) => !mod || (S.modCount.get(f.id) ?? 0) > 0);
    if (!kids.length) return null;
    return h(
        "ul",
        { class: "tree-list" },
        kids.map((f) => {
            const key = mod ? MODP + f.id : f.id;
            const sub = (S.children.get(f.id) ?? []).some((c) => !mod || (S.modCount.get(c.id) ?? 0) > 0);
            const open = S.open.has(key);
            const name = tn(f.name);
            const toggle = sub
                ? h(
                      "button",
                      {
                          type: "button",
                          class: "tree-toggle",
                          "aria-expanded": open ? "true" : "false",
                          "aria-label": open ? t("Replier {0}", name) : t("Déplier {0}", name),
                          onclick: () => {
                              if (S.open.has(key)) S.open.delete(key);
                              else S.open.add(key);
                              renderTree();
                          },
                      },
                      open ? "▾" : "▸",
                  )
                : h("span", { class: "tree-toggle-space", "aria-hidden": "true" });
            const row = h("div", { class: "tree-row" }, toggle, folderButton(key, name, (mod ? S.modCount : S.shownCount).get(f.id) ?? 0, depth));
            row.style.setProperty("--depth", String(depth));
            return h("li", {}, row, open ? treeBranch(f.id, depth + 1, mod) : null);
        }),
    );
}

/** The assets of each folder the chips let through, its sub-folders counted (as index() counts them all). */
function chipCounts() {
    const count = new Map();
    for (const a of chipFilter(S.manifest.assets)) {
        let id = a.folder;
        const seen = new Set();
        while (id && S.folderById.has(id) && !seen.has(id)) {
            seen.add(id);
            count.set(id, (count.get(id) ?? 0) + 1);
            id = S.folderById.get(id).parent;
        }
    }
    return count;
}

function renderTree() {
    // 2.153: the counts follow the chips (« .png » and « Non modifiés »: what is left to replace, folder by folder).
    S.shownCount = chipsOn() ? chipCounts() : S.count;
    const all = chipFilter(S.manifest.assets);
    const favCount = all.filter((a) => S.favs.has(a.path)).length;
    fill(
        S.tree,
        h(
            "ul",
            { class: "tree-list tree-top" },
            h("li", {}, h("div", { class: "tree-row" }, h("span", { class: "tree-toggle-space star-mark", "aria-hidden": "true" }, "★"), folderButton(FAV, t("Favoris"), favCount, 0))),
            h("li", {}, h("div", { class: "tree-row" }, h("span", { class: "tree-toggle-space", "aria-hidden": "true" }), folderButton(ALL, t("Tous les assets"), all.length, 0))),
            modEntry(),
        ),
        treeBranch("", 0),
    );
}

/** « Modifiés »: unfolded, the folders of the tree that hold an asset with two versions or more. */
function modEntry() {
    const label = t("Modifiés");
    const sub = (S.children.get("") ?? []).some((f) => (S.modCount.get(f.id) ?? 0) > 0);
    const open = S.open.has(MOD);
    const mark = sub
        ? h(
              "button",
              {
                  type: "button",
                  class: "tree-toggle mod-mark",
                  "aria-expanded": open ? "true" : "false",
                  "aria-label": open ? t("Replier {0}", label) : t("Déplier {0}", label),
                  onclick: () => {
                      if (S.open.has(MOD)) S.open.delete(MOD);
                      else S.open.add(MOD);
                      renderTree();
                  },
              },
              open ? "▾" : "▸",
          )
        : h("span", { class: "tree-toggle-space mod-mark", "aria-hidden": "true" }, "◆");
    return h("li", {}, h("div", { class: "tree-row" }, mark, folderButton(MOD, label, S.changeList.length, 0)), sub && open ? treeBranch("", 1, true) : null);
}

function openFolder(key) {
    S.folder = key;
    S.limit = PAGE;
    // Its parents open, to see where it is (in « Modifiés » too).
    const modId = modFolderOf(key);
    if (modId !== null) S.open.add(MOD);
    let id = S.folderById.get(modId ?? key)?.parent;
    while (id) {
        S.open.add(modId !== null ? MODP + id : id);
        id = S.folderById.get(id)?.parent;
    }
    remember();
    renderTree();
    renderGrid();
}

// ------------------------------------------------------------------ grid

function zipControl(folderId, label) {
    const files = S.count.get(folderId) ?? 0;
    const weight = S.weight.get(folderId) ?? 0;
    const max = S.manifest.zip?.max_bytes ?? 300 * 1024 * 1024;
    const maxFiles = S.manifest.zip?.max_files ?? 20000;
    if (files === 0) return null;
    if (weight > max || files > maxFiles)
        return h(
            "span",
            { class: "zip-off" },
            h("button", { type: "button", class: "button", disabled: true }, label),
            h("span", { class: "dim small" }, t("Trop lourd pour un ZIP : {0} (au plus {1}). Télécharge un sous-dossier.", bytes(weight), bytes(max))),
        );
    return h("a", { class: "button", href: zipUrl(folderId), download: "" }, label, h("span", { class: "dim small" }, " · " + bytes(weight)));
}

function renderGrid() {
    const base = inView();
    const list = chipFilter(base);
    renderChips(base);
    const shown = list.slice(0, S.limit);
    const modId = modFolderOf(S.folder);
    const title =
        S.folder === FAV
            ? t("Favoris")
            : S.folder === ALL
              ? t("Tous les assets")
              : S.folder === MOD
                ? t("Modifiés")
                : modId !== null
                  ? `${t("Modifiés")} › ${trail(modId)}`
                  : trail(S.folder);
    const inMod = S.folder === MOD || modId !== null;
    const replacedHere = !inMod && list.some((a) => publishedOf(a.path));
    const head = h(
        "div",
        { class: "grid-head" },
        h("h2", { class: "grid-title" }, title),
        h("span", { class: "dim" }, list.length > 1 ? t("{0} assets", list.length) : t("{0} asset", list.length)),
        !isSpecial(S.folder) ? zipControl(S.folder, t("Télécharger le dossier (.zip)")) : null,
        S.folder !== FAV ? importControl() : null,
    );
    const intro =
        inMod
            ? h(
                  "p",
                  { class: "dim small grid-note" },
                  t("Les assets qui ont au moins deux versions (l'original et une révision en ligne, proposée, essayée, refusée ou retirée), rangés dans leurs dossiers, les plus récents d'abord. Leur fiche montre l'avant / après et les décisions."),
              )
            : replacedHere
              ? h("p", { class: "dim small grid-note" }, t("Les textures marquées « Modifié » montrent leur version publiée, celle que voient les joueurs (le ZIP la contient aussi)."))
              : null;
    const picks = list.length || S.picked.size ? pickBar(list, inMod) : null;
    let body;
    if (!list.length) {
        const empty =
            S.folder === FAV && !S.query && !chipsOn()
                ? t("Aucun favori : l'étoile d'un asset l'ajoute ici.")
                : inMod && !S.query && !chipsOn()
                  ? t("Aucun asset n'a encore deux versions : la fiche d'une image permet d'en importer une nouvelle version.")
                  : t("Aucun asset ne correspond.");
        body = h("p", { class: "dim empty" }, empty);
    } else {
        body = h(
            "ul",
            { class: "grid", "aria-label": t("Assets du dossier") },
            shown.map((a) => {
                const fav = S.favs.has(a.path);
                const picked = S.picked.has(a.path);
                return h(
                    "li",
                    { class: "tile" + (S.asset === a.path ? " selected" : "") + (picked ? " picked" : "") },
                    h(
                        "button",
                        {
                            type: "button",
                            class: "tile-open",
                            "aria-pressed": S.asset === a.path ? "true" : "false",
                            title: a.path,
                            onclick: (ev) => {
                                if (ev.ctrlKey || ev.metaKey) {
                                    ev.preventDefault();
                                    togglePick(a.path);
                                } else openAsset(a.path);
                            },
                            onkeydown: (ev) => {
                                if (ev.key === "Enter" && (ev.ctrlKey || ev.metaKey)) {
                                    ev.preventDefault();
                                    togglePick(a.path);
                                }
                            },
                        },
                        h("span", { class: "pick-mark", "aria-hidden": "true" }, "✓"),
                        h("span", { class: "sr-only pick-said" }, picked ? t("Sélectionné :") : ""),
                        thumbBox(a, "tile-thumb"),
                        h("span", { class: "tile-name", translate: "no" }, a.name),
                        h("span", { class: "tile-info" }, infoOf(a)),
                        badgeRow(a.path),
                    ),
                    starButton(a, fav),
                );
            }),
        );
    }
    const more =
        list.length > shown.length
            ? h(
                  "button",
                  {
                      type: "button",
                      class: "button more",
                      onclick: () => {
                          S.limit += PAGE;
                          renderGrid();
                      },
                  },
                  t("Afficher plus ({0} de {1})", shown.length, list.length),
              )
            : null;
    const missing =
        S.folder === FAV && S.missing.length
            ? h(
                  "div",
                  { class: "missing card" },
                  h("p", {}, S.missing.length > 1 ? t("{0} favoris ne sont plus dans le paquet actuel :", S.missing.length) : t("{0} favori n'est plus dans le paquet actuel :", S.missing.length)),
                  h(
                      "ul",
                      {},
                      S.missing.map((m) =>
                          h(
                              "li",
                              {},
                              h("code", { translate: "no" }, m.path),
                              " ",
                              h("button", { type: "button", class: "ghost small", onclick: () => removeMissing(m.path) }, t("Retirer")),
                          ),
                      ),
                  ),
              )
            : null;
    const gone = S.folder === MOD ? S.changeList.filter((c) => !S.byPath.has(c.path)) : [];
    const outside = gone.length
        ? h(
              "div",
              { class: "missing card" },
              h("p", {}, gone.length > 1 ? t("{0} textures modifiées ne sont plus dans le paquet actuel (le jeu ne les applique pas) :", gone.length) : t("{0} texture modifiée n'est plus dans le paquet actuel (le jeu ne l'applique pas) :", gone.length)),
              h(
                  "ul",
                  {},
                  gone.map((c) =>
                      h(
                          "li",
                          {},
                          h("code", { translate: "no" }, c.path),
                          " ",
                          h("button", { type: "button", class: "ghost small", onclick: () => openFiche(c.path) }, t("Ouvrir la fiche")),
                      ),
                  ),
              ),
          )
        : null;
    fill(S.grid, bulkBox(), head, intro, picks, body, more, missing, outside);
}

// ------------------------------------------------------------------ several at once (bulk.js)

/** The proposal « Publier » would publish for `path`: its last one waiting (none for an asset out of the pack). */
function lastProposal(path) {
    const c = S.changes.get(path);
    if (!c || c.locked || !S.byPath.has(path) || !c.proposals?.length) return null;
    return c.proposals.reduce((best, p) => (!best || p.revision > best.revision ? p : best), null);
}

function toPublish(paths) {
    const items = [];
    let idle = 0;
    for (const path of paths) {
        const p = lastProposal(path);
        if (p) items.push({ path, name: S.byPath.get(path).name, id: p.id, revision: p.revision });
        else idle++;
    }
    return { items, idle };
}

/**
 * What is chosen (Ctrl+clic, kept from one folder to another): « Redessiner avec Claude » everywhere, and in
 * « Modifiés » the two ways of publishing.
 */
function pickBar(list, inMod) {
    const chosen = toPublish([...S.picked]);
    const all = toPublish(list.map((a) => a.path));
    const draw = drawable([...S.picked]);
    const n = S.picked.size;
    S.pickBar = h(
        "div",
        { class: "pick-bar" },
        h(
            "span",
            { class: "dim small pick-help" },
            n ? (n > 1 ? t("{0} sélectionnés", n) : t("{0} sélectionné", n)) : t("Ctrl+clic (ou Ctrl+Entrée) sur des vignettes pour les sélectionner."),
        ),
        n ? h("button", { type: "button", class: "button ghost small", onclick: clearPicks }, t("Vider la sélection")) : null,
        h(
            "button",
            {
                type: "button",
                class: "button" + (inMod ? "" : " primary"),
                disabled: !draw.length,
                title: n && draw.length < n ? t("Seules les images PNG non verrouillées peuvent être redessinées.") : null,
                onclick: () => (atelierOpen() ? addDrawings(draw) : openAtelier(draw)),
            },
            atelierOpen() ? t("Ajouter à l'atelier ({0})", draw.length) : t("Redessiner avec Claude ({0})", draw.length),
        ),
        inMod
            ? h(
                  "button",
                  { type: "button", class: "button primary", disabled: !chosen.items.length, onclick: () => publishMany(chosen.items, chosen.idle) },
                  t("Publier la sélection ({0})", chosen.items.length),
              )
            : null,
        inMod ? h("button", { type: "button", class: "button", disabled: !all.items.length, onclick: () => publishMany(all.items) }, t("Tout publier ({0})", all.items.length)) : null,
    );
    return S.pickBar;
}

/** The textures of `paths` that Claude may redraw: PNG images not locked (an animation: its sheet), once each. */
function drawable(paths) {
    const out = new Map();
    for (const path of paths) {
        let a = S.byPath.get(path);
        if (a?.type === "animation" && a.sheet) a = S.byPath.get(a.sheet);
        if (a && a.type === "image" && /\.png$/i.test(a.path) && !a.locked) out.set(a.path, a);
    }
    return [...out.values()];
}

// ------------------------------------------------------------------ Atelier Claude (atelier.js)

function openAtelier(assets, resume = null) {
    if (!assets.length) return;
    clearInterval(resumeTimer);
    S.explorer.hidden = true;
    S.atelierBox.hidden = false;
    window.scrollTo(0, 0);
    renderAtelier(S.atelierBox, assets, {
        failed,
        changed: refreshChanges,
        back: hideAtelier,
        openFiche: (path) => {
            hideAtelier();
            openFiche(path);
        },
    }, resume);
}

/** The textures chosen, added to the atelier open behind: drawn after the others; shown at once if it no longer draws. */
function addDrawings(assets) {
    addToAtelier(assets);
    clearPicks();
    if (atelierRunning()) renderResume();
    else showAtelier();
}

/** Back to the atelier drawing behind Assets (its band). */
function showAtelier() {
    clearInterval(resumeTimer);
    fill(S.resumeBar);
    S.explorer.hidden = true;
    S.atelierBox.hidden = false;
    window.scrollTo(0, 0);
}

// ------------------------------------------------------------------ a drawing of the atelier not finished: resume

let resumeTimer = 0;

/** The band at the top of Assets: the work of the atelier kept in this browser (a crash, a tab closed, a run left). */
function renderResume() {
    clearInterval(resumeTimer);
    if (!S?.resumeBar) return;
    if (atelierOpen() && S.atelierBox.hidden) return renderBehind();
    const w = savedWork();
    const pending = pendingOf(w);
    if (!w || (!w.running && !pending.length)) return fill(S.resumeBar);
    const paths = [...new Set([...w.queue.map((q) => q.path), ...pending.map((p) => p.path)])];
    const assets = drawable(paths);
    const auto = autoResume();
    const line = h("span", { class: "small", role: "status" });
    const resume = () => openAtelier(assets, { current: w.current });
    fill(
        S.resumeBar,
        h(
            "div",
            { class: "card warn-card resume-bar", role: "region", "aria-label": t("Atelier Claude") },
            h("p", {}, w.running ? t("Atelier Claude : le dessin a été interrompu avant la fin.") : t("Atelier Claude : des dessins gardés sur ce poste n'ont pas encore été proposés.")),
            pending.length ? h("p", { class: "dim small" }, pending.map((p) => t("{0} : {1} {1|case dessinée|cases dessinées}", p.name, p.drawn)).join(" · ")) : null,
            h(
                "div",
                { class: "resume-actions" },
                h("button", { type: "button", class: "button primary", disabled: !assets.length, onclick: resume }, t("Reprendre où ça en était")),
                h(
                    "button",
                    {
                        type: "button",
                        class: "button ghost",
                        onclick: async () => {
                            if (!(await confirmAction(t("Oublier ces dessins ?"), t("Les dessins gardés sur ce poste et pas encore proposés seront effacés."), t("Oublier"), true))) return;
                            forgetWork();
                            renderResume();
                        },
                    },
                    t("Oublier ces dessins"),
                ),
                h(
                    "label",
                    { class: "setting-check" },
                    h("input", {
                        type: "checkbox",
                        checked: auto,
                        onchange: (ev) => {
                            setAutoResume(ev.currentTarget.checked);
                            renderResume();
                        },
                    }),
                    " ",
                    t("Relancer automatiquement"),
                ),
                line,
            ),
        ),
    );
    // A run cut by a crash starts again by itself when chosen (20 s to change one's mind).
    if (!auto || !w.running || !assets.length) return;
    let left = 20;
    const tick = () => {
        if (!S?.resumeBar?.isConnected || S.explorer.hidden) return clearInterval(resumeTimer);
        if (left <= 0) {
            clearInterval(resumeTimer);
            resume();
            return;
        }
        line.textContent = t("Reprise automatique dans {0} s.", left--);
    };
    resumeTimer = setInterval(tick, 1000);
    tick();
}

const LOCK_POLL_MS = 10_000;
let lockTimer = 0;
const locksOf = (r) => new Map((r.locks ?? []).map((l) => [l.path, l]));

/** The holds, and how many of them each folder holds (its sub-folders counted, as the tree counts). */
function setLocks(map) {
    S.aiLocks = map;
    S.lockCount = new Map();
    for (const path of map.keys()) {
        let id = S.byPath.get(path)?.folder;
        while (id) {
            S.lockCount.set(id, (S.lockCount.get(id) ?? 0) + 1);
            id = S.folderById.get(id)?.parent;
        }
    }
}

/** The ✎ badges again, while the explorer is shown: another computer may have started or finished a texture. */
async function pollLocks() {
    if (!S?.grid?.isConnected || S.explorer.hidden || document.hidden) return;
    const s = S;
    try {
        const next = locksOf(await api("GET", "/ai/locks"));
        if (S !== s || JSON.stringify([...next]) === JSON.stringify([...S.aiLocks])) return;
        // A ✎ gone: that drawing has just been proposed (or given up), « Modifiés » is read again.
        const released = [...S.aiLocks.keys()].some((path) => !next.has(path));
        setLocks(next);
        if (released) return void (await refreshChanges());
        renderTree();
        renderGrid();
        renderDetail();
    } catch {
        // The next one tries again.
    }
}

// Back on the tab: the ✎ at once, not at the next tick.
document.addEventListener("visibilitychange", () => pollLocks());

function hideAtelier() {
    // Claude still drawing: the atelier goes on behind Assets, its band at the top brings it back.
    const behind = atelierRunning();
    if (!behind) closeAtelier()?.then(pollLocks);
    if (S && !S.atelierBox.hidden) {
        S.atelierBox.hidden = true;
        if (!behind) fill(S.atelierBox);
        S.explorer.hidden = !!S.fiche;
        if (!S.fiche) {
            renderTree();
            renderGrid();
            renderDetail();
        }
    }
    renderResume();
}

/** The band of an atelier drawing behind Assets: where each texture is (every 2 s), and the way back to it. */
function renderBehind() {
    const head = h("p", {});
    const line = h("p", { class: "dim small" });
    const update = () => {
        const st = atelierState();
        if (!st || !S?.resumeBar?.isConnected || !S.atelierBox.hidden) {
            clearInterval(resumeTimer);
            if (!st) renderResume();
            return;
        }
        head.textContent = st.running ? t("Atelier Claude : Claude dessine en arrière-plan.") : t("Atelier Claude : le dessin s'est arrêté ; reviens à l'atelier pour vérifier et proposer.");
        line.textContent = st.text;
    };
    fill(
        S.resumeBar,
        h(
            "div",
            { class: "card resume-bar", role: "region", "aria-label": t("Atelier Claude") },
            head,
            line,
            h("div", { class: "resume-actions" }, h("button", { type: "button", class: "button primary", onclick: showAtelier }, t("Revenir à l'atelier"))),
        ),
    );
    update();
    resumeTimer = setInterval(update, 2000);
}

function togglePick(path) {
    if (S.picked.has(path)) S.picked.delete(path);
    else S.picked.add(path);
    for (const tile of S.grid.querySelectorAll(".tile")) {
        const b = tile.querySelector(".tile-open");
        if (b?.getAttribute("title") !== path) continue;
        tile.classList.toggle("picked", S.picked.has(path));
        b.querySelector(".pick-said").textContent = S.picked.has(path) ? t("Sélectionné :") : "";
    }
    S.pickBar?.replaceWith(pickBar(visible(), S.folder === MOD || modFolderOf(S.folder) !== null));
}

function clearPicks() {
    S.picked.clear();
    renderGrid();
}

/** Where an import looks for the assets named like its files: the folder shown and its sub-folders. */
function importScope() {
    const modId = modFolderOf(S.folder);
    const id = modId ?? (isSpecial(S.folder) ? null : S.folder);
    if (id === null || !S.folderById.has(id)) return { assets: S.manifest.assets, label: t("Tous les assets"), folder: null };
    const set = subtree(id);
    return { assets: S.manifest.assets.filter((a) => set.has(a.folder)), label: trail(id), folder: id };
}

function importControl() {
    const input = h("input", { type: "file", multiple: true, accept: "image/png,.png,.zip,application/zip", class: "sr-only", tabindex: "-1", "aria-hidden": "true" });
    input.addEventListener("change", () => {
        const files = input.files ? [...input.files] : [];
        input.value = "";
        if (files.length) importFiles(files, importScope(), S.manifest.assets);
    });
    return [
        h(
            "button",
            { type: "button", class: "button", title: t("Ou glisse des PNG, un dossier ou un .zip sur la grille : chaque PNG remplace l'asset du même nom."), onclick: () => input.click() },
            t("Importer des PNG ou un .zip…"),
        ),
        input,
    ];
}

/** PNGs, a folder or a .zip dropped on the grid: an import into the folder shown. */
function dropToImport(zone) {
    const files = (ev) => !!ev.dataTransfer && [...ev.dataTransfer.types].includes("Files");
    zone.addEventListener("dragover", (ev) => {
        if (!files(ev) || S.folder === FAV) return;
        ev.preventDefault();
        ev.dataTransfer.dropEffect = "copy";
        zone.classList.add("over");
    });
    zone.addEventListener("dragleave", (ev) => {
        if (!zone.contains(ev.relatedTarget)) zone.classList.remove("over");
    });
    zone.addEventListener("drop", (ev) => {
        zone.classList.remove("over");
        if (!files(ev) || S.folder === FAV) return;
        ev.preventDefault();
        importDrop(ev.dataTransfer, importScope(), S.manifest.assets);
    });
}

function starButton(a, fav) {
    return h(
        "button",
        {
            type: "button",
            class: "star" + (fav ? " on" : ""),
            "aria-pressed": fav ? "true" : "false",
            "aria-label": fav ? t("Retirer des favoris : {0}", a.name) : t("Ajouter aux favoris : {0}", a.name),
            title: fav ? t("Retirer des favoris") : t("Ajouter aux favoris"),
            onclick: () => toggleFavorite(a.path),
        },
        fav ? "★" : "☆",
    );
}

async function toggleFavorite(path) {
    const on = S.favs.has(path);
    try {
        if (on) await api("DELETE", "/favorites?path=" + encodeURIComponent(path));
        else await api("PUT", "/favorites", { path });
        if (on) S.favs.delete(path);
        else S.favs.add(path);
        say(on ? t("Retiré des favoris.") : t("Ajouté aux favoris."));
        renderTree();
        renderGrid();
        if (S.asset === path) renderDetail();
        const a = S.byPath.get(path);
        if (S.fiche && S.fichePath === path && a) S.ficheBox.querySelector(".fiche-title .star")?.replaceWith(starButton(a, S.favs.has(path)));
    } catch (e) {
        failed(e);
    }
}

async function removeMissing(path) {
    try {
        await api("DELETE", "/favorites?path=" + encodeURIComponent(path));
        S.missing = S.missing.filter((m) => m.path !== path);
        renderGrid();
    } catch (e) {
        failed(e);
    }
}

// ------------------------------------------------------------------ detail

function markSelected() {
    for (const tile of S.grid.querySelectorAll(".tile")) {
        const b = tile.querySelector(".tile-open");
        const on = b?.getAttribute("title") === S.asset;
        tile.classList.toggle("selected", on);
        b?.setAttribute("aria-pressed", on ? "true" : "false");
    }
}

function openAsset(path) {
    S.asset = path;
    remember();
    markSelected();
    renderDetail();
    // On a narrow screen the sheet is under the grid: bring it into view.
    if (window.matchMedia("(max-width: 1100px)").matches) S.detail.scrollIntoView({ block: "start", behavior: "smooth" });
}

function fact(label, value, verbatim = false) {
    return [h("dt", {}, label), h("dd", verbatim ? { translate: "no" } : {}, value)];
}

function renderDetail() {
    const a = S.asset ? S.byPath.get(S.asset) : null;
    if (!a) {
        fill(S.detail, h("p", { class: "dim" }, t("Choisissez un asset : son aperçu, ce que l'on sait de lui et ce qui l'utilise apparaissent ici.")));
        return;
    }
    const preview = h("div", { class: "preview checker" });
    const published = a.type === "image" ? publishedOf(a.path) : null;
    const change = S.changes.get(a.path);
    const facts = [fact(t("Type"), t(TYPE_LABEL[a.type])), fact(t("Taille"), bytes(a.bytes))];
    if (a.type === "image" && a.width > 0) facts.push(fact(t("Dimensions"), `${num(a.width)} × ${num(a.height)} px`));
    if (a.type === "animation") {
        if (a.width > 0) facts.push(fact(t("Une image"), `${num(a.width)} × ${num(a.height)} px`));
        if (a.frames > 0) facts.push(fact(t("Images"), num(a.frames)));
        if (a.clips.length) facts.push(fact(t("Clips"), a.clips.map((c) => c.name).join(", "), true));
        if (a.sheet) facts.push(fact(t("Planche"), a.sheet, true));
    }
    if ((a.type === "sound" || a.type === "music") && a.durationMs > 0) facts.push(fact(t("Durée"), duration(a.durationMs)));
    facts.push(fact(t("Dossier"), trail(a.folder) || t("Tous les assets")));
    if (a.sha256) facts.push(fact(t("Empreinte SHA-256"), a.sha256.slice(0, 16) + "…", true));
    if (published) {
        const text = t("Révision {0}, publiée le {1} par {2}", published.revision, when(published.published_at), published.by?.username ?? t("un compte supprimé"));
        facts.push(fact(t("En ligne"), liveScale(a.path) > 1 ? `${text} · ${t("×{0} de l'original", liveScale(a.path))}` : text));
    }
    if (change?.proposals.length)
        facts.push(fact(t("Propositions"), change.proposals.map((p) => (p.scale === 2 || p.scale === 4 ? t("révision {0} (×{1})", p.revision, p.scale) : t("révision {0}", p.revision))).join(", ")));
    if (a.locked) facts.push(fact(t("Verrouillé"), t("le jeu s'en sert comme donnée (simulation, replays ou table) : il ne peut pas être remplacé.")));
    const uses = a.uses.length
        ? h(
              "ul",
              { class: "uses" },
              a.uses.map((u) => h("li", {}, h("span", { class: "pill" }, tn(u.kind)), " ", tn(u.name), u.count > 1 ? h("span", { class: "dim" }, ` ×${num(u.count)}`) : null)),
          )
        : h("p", { class: "dim" }, a.unused ? t("Inutilisé : rien dans le jeu ne le nomme.") : t("Aucun usage connu."));
    const fav = S.favs.has(a.path);
    const sheet = a.type === "animation" && a.sheet ? S.byPath.get(a.sheet) : null;
    const actions = [];
    const replaceable = a.type === "image" && /\.png$/i.test(a.path) && !a.locked;
    if (a.type === "image") actions.push(h("button", { type: "button", class: "button primary", onclick: () => openFiche(a.path) }, t("Ouvrir la fiche")));
    if (replaceable) actions.push(...replaceControls(a.path));
    if (sheet?.type === "image") actions.push(h("button", { type: "button", class: "button", onclick: () => openFiche(sheet.path) }, t("Fiche de la planche")));
    if (published) {
        actions.push(h("a", { class: "button", href: liveImage(a.path, true), download: "" }, t("Télécharger la version publiée")));
        actions.push(h("a", { class: "button ghost", href: fileUrl(a.path, true), download: a.name }, t("Télécharger l'original")));
    } else actions.push(h("a", { class: a.type === "image" ? "button" : "button primary", href: fileUrl(a.path, true), download: a.name }, t("Télécharger")));
    if (S.folderById.has(a.folder)) actions.push(zipControl(a.folder, t("Télécharger le dossier (.zip)")));
    fill(
        S.detail,
        h("div", { class: "detail-head" }, h("h2", { class: "detail-name", translate: "no" }, a.name), starButton(a, fav)),
        h("p", { class: "path", translate: "no" }, a.path),
        badgeRow(a.path),
        preview,
        published ? h("p", { class: "dim small" }, t("Aperçu : la révision {0} publiée, celle que voient les joueurs (la fiche montre l'original à côté).", published.revision)) : null,
        h("dl", { class: "facts" }, facts),
        h("h3", {}, t("Utilisé par")),
        uses,
        h("div", { class: "actions" }, actions),
        replaceable ? h("p", { class: "dim small" }, t("Ou glisse un PNG sur l'aperçu pour le remplacer.")) : null,
        published ? h("p", { class: "dim small" }, t("Le ZIP du dossier contient la version publiée.")) : null,
    );
    if (replaceable) dropToReplace(preview, a.path);
    fillPreview(preview, a);
}

/**
 * An image at a whole scale that fits the box (pixels kept sharp). `w` × `h0` is the original's size; `k` (2.151) the
 * image's resolution against it: a ×2 or ×4 is drawn at the original's size too, smoothed when made smaller.
 */
function sharpImage(src, w, h0, box, k = 1) {
    const img = h("img", { src, alt: "", class: "pixelated", decoding: "async" });
    if (w > 0 && h0 > 0) {
        const room = Math.max(64, box.clientWidth - 24 || 320);
        const scale = w <= room ? Math.max(1, Math.min(8, Math.floor(room / w), Math.floor(320 / h0))) : room / w;
        img.style.width = `${Math.round(w * scale)}px`;
        if (k > 1 && scale < k) img.classList.remove("pixelated");
    }
    return img;
}

function fillPreview(box, a) {
    const note = (text) => box.append(h("p", { class: "preview-note dim" }, text));
    switch (a.type) {
        case "image":
            box.append(sharpImage(liveImage(a.path), a.width, a.height, box, liveScale(a.path)));
            return;
        case "animation":
            animationPreview(box, a);
            return;
        case "sound":
        case "music":
            box.classList.remove("checker");
            box.append(h("audio", { controls: true, preload: "metadata", src: fileUrl(a.path) }, t("Ce navigateur ne lit pas ce son.")));
            return;
        case "font":
            fontPreview(box, a);
            return;
        case "data":
        case "text":
            box.classList.remove("checker");
            if (a.bytes > TEXT_PREVIEW_MAX) note(t("Fichier trop long pour un aperçu : télécharge-le."));
            else textPreview(box, a);
            return;
        default:
            box.classList.remove("checker");
            note(t("Pas d'aperçu pour ce type de fichier."));
    }
}

async function textPreview(box, a) {
    try {
        const r = await fetch(fileUrl(a.path), { credentials: "same-origin" });
        if (!r.ok) throw new Error(String(r.status));
        const text = await r.text();
        const lines = text.split("\n");
        box.append(h("pre", { class: "text-preview", translate: "no" }, lines.slice(0, 400).join("\n")));
        if (lines.length > 400) box.append(h("p", { class: "preview-note dim" }, t("Les 400 premières lignes sur {0}.", lines.length)));
    } catch {
        box.append(h("p", { class: "preview-note error" }, t("L'aperçu n'a pas pu être lu.")));
    }
}

async function fontPreview(box, a) {
    box.classList.remove("checker");
    const family = "cosmic-preview-" + (a.sha256 || a.path).replace(/[^A-Za-z0-9]/g, "").slice(0, 16);
    const sample = h("p", { class: "font-sample", translate: "no" }, "Aa Bb Cc 0123 — COSMIC PLATFORMER");
    box.append(sample);
    try {
        const face = new FontFace(family, `url("${fileUrl(a.path)}")`);
        await face.load();
        document.fonts.add(face);
        sample.style.fontFamily = `"${family}", monospace`;
    } catch {
        sample.replaceWith(h("p", { class: "preview-note error" }, t("Cette police n'a pas pu être chargée.")));
    }
}

async function animationPreview(box, a) {
    const sheet = a.sheet ? S.byPath.get(a.sheet) : null;
    // A replaced sheet: its published version, the one the players see.
    const sheetSrc = sheet ? liveImage(sheet.path) : null;
    const replaced = sheet ? publishedOf(sheet.path) : null;
    let def = null;
    let img = null;
    try {
        if (!sheet) throw new Error("sheet");
        const [r, image] = await Promise.all([fetch(fileUrl(a.path), { credentials: "same-origin" }), loadImage(sheetSrc)]);
        def = r.ok && a.bytes <= 1024 * 1024 ? await r.json() : null;
        img = image;
    } catch {
        // Below: the sheet alone, or nothing.
    }
    if (!box.isConnected) return;
    const { fw, fh, clips } = clipsOf(def, a);
    if (!img || !clips.length || fw <= 0 || fh <= 0) {
        if (sheet) box.append(sharpImage(sheetSrc, sheet.width, sheet.height, box, liveScale(sheet.path)));
        box.append(h("p", { class: "preview-note dim" }, sheet ? t("Planche seule : les clips n'ont pas pu être lus.") : t("Planche introuvable dans le paquet.")));
        return;
    }
    const room = Math.max(64, box.clientWidth - 24 || 320);
    const scale = Math.max(1, Math.min(8, Math.floor(room / fw), Math.floor(280 / fh)));
    const canvas = h("canvas", { width: fw * scale, height: fh * scale, class: "anim", role: "img", "aria-label": t("Animation {0}", a.name) });
    const player = playClips([{ canvas, image: img, k: liveScale(sheet.path) }], fw, fh, scale, clips[0]);
    let playing = true;
    const playButton = h("button", { type: "button", class: "ghost small", "aria-pressed": "false" }, t("Pause"));
    playButton.addEventListener("click", () => {
        playing = !playing;
        player.setPlaying(playing);
        playButton.textContent = playing ? t("Pause") : t("Lecture");
        playButton.setAttribute("aria-pressed", playing ? "false" : "true");
    });
    const clipButtons = clips.map((c, i) => {
        const b = h("button", { type: "button", class: "chip small", "aria-pressed": i === 0 ? "true" : "false", translate: "no" }, c.name);
        b.addEventListener("click", () => {
            player.setClip(c);
            for (const x of clipButtons) x.setAttribute("aria-pressed", x === b ? "true" : "false");
        });
        return b;
    });
    box.append(canvas);
    box.after(
        h("div", { class: "clip-bar" }, playButton, h("div", { class: "chips", role: "group", "aria-label": t("Clips") }, clipButtons)),
        replaced ? h("p", { class: "dim small" }, t("Planche : la révision {0} publiée, celle que voient les joueurs.", replaced.revision)) : "",
    );
}

// ------------------------------------------------------------------ replace from the side panel

/**
 * « Remplacer par un PNG… » next to « Ouvrir la fiche »: the file chosen (or dropped on the preview) is imported on
 * the texture's sheet (fiche.js), the same import as there, where its checks, the before / after and the decisions
 * are shown. Nothing is published: an import is a proposal.
 */
function replaceControls(path) {
    const input = h("input", { type: "file", accept: "image/png,.png", class: "sr-only", tabindex: "-1", "aria-hidden": "true" });
    input.addEventListener("change", () => {
        const file = input.files?.[0];
        input.value = "";
        if (file) replaceWith(path, file);
    });
    return [h("button", { type: "button", class: "button", onclick: () => input.click() }, t("Remplacer par un PNG…")), input];
}

function dropToReplace(zone, path) {
    zone.addEventListener("dragover", (ev) => {
        ev.preventDefault();
        if (ev.dataTransfer) ev.dataTransfer.dropEffect = "copy";
        zone.classList.add("over");
    });
    zone.addEventListener("dragleave", () => zone.classList.remove("over"));
    zone.addEventListener("drop", (ev) => {
        ev.preventDefault();
        zone.classList.remove("over");
        const file = ev.dataTransfer?.files?.[0];
        if (file) replaceWith(path, file);
    });
}

function replaceWith(path, file) {
    S.importFile = { path, file };
    openFiche(path);
}

// ------------------------------------------------------------------ sheet of a texture (fiche.js)

/** Opens the sheet of `path` (a new entry of the browser's history: « Précédent » comes back here). */
function openFiche(path) {
    S.asset = path;
    S.pushed = true;
    location.hash = hashOf(true);
}

function showFiche(path) {
    S.fiche = true;
    S.fichePath = path;
    S.explorer.hidden = true;
    S.ficheBox.hidden = false;
    window.scrollTo(0, 0);
    const importFile = S.importFile?.path === path ? S.importFile.file : null;
    S.importFile = null;
    renderFiche(S.ficheBox, path, {
        importFile,
        manifest: S.manifest,
        byPath: S.byPath,
        trail,
        starButton: (a) => starButton(a, S.favs.has(a.path)),
        failed,
        changed: refreshChanges,
        back: () => {
            if (S.pushed) history.back();
            else location.hash = hashOf(false);
        },
    });
}

function hideFiche() {
    closeFiche();
    S.fiche = false;
    S.fichePath = null;
    S.pushed = false;
    S.ficheBox.hidden = true;
    fill(S.ficheBox);
    S.explorer.hidden = false;
    renderTree();
    renderGrid();
    renderDetail();
}

function setChanges(data) {
    S.changeList = data.changes;
    S.changes = new Map(data.changes.map((c) => [c.path, c]));
    // « Modifiés »: the number of its assets in each folder, its sub-folders counted (as the tree counts them).
    S.modCount = new Map();
    for (const c of data.changes) {
        let id = S.byPath.get(c.path)?.folder;
        while (id) {
            S.modCount.set(id, (S.modCount.get(id) ?? 0) + 1);
            id = S.folderById.get(id)?.parent;
        }
    }
}

/** « Modifiés » read again (after an import or a decision on a sheet). */
async function refreshChanges() {
    try {
        setChanges(await api("GET", "/assets/changes"));
        if (!S.fiche) {
            renderTree();
            renderGrid();
            renderDetail();
        }
    } catch (e) {
        failed(e);
    }
}

/** The address changed (a link, « Précédent », « Suivant »): the folder, the asset and the view it names. */
function applyHash(st) {
    // The atelier does not change the address: a new one (« Précédent », a link) leaves it.
    if (!S.atelierBox.hidden) hideAtelier();
    const known = (p) => !!p && (S.byPath.has(p) || S.changes.has(p));
    const fiche = st.fiche && known(st.asset);
    // The view first: what remember() writes depends on it.
    S.fiche = fiche;
    if (st.folder && st.folder !== S.folder && knownKey(st.folder)) openFolder(st.folder);
    if (st.asset !== S.asset && (!st.asset || known(st.asset))) {
        S.asset = st.asset;
        markSelected();
        if (!fiche) renderDetail();
    }
    if (fiche && (!S.ficheBox || S.ficheBox.hidden || S.fichePath !== st.asset)) showFiche(st.asset);
    else if (!fiche && S.ficheBox && !S.ficheBox.hidden) hideFiche();
}

// ------------------------------------------------------------------ page

/** One row of chips (`key`: type, ext, state, scale) over `base`, the assets of the view: each chip with the number of those
 *  the other rows let through that it would show. */
function chipRow(key, label, entries, base) {
    const pool = chipFilter(base, key);
    const n = new Map();
    for (const a of pool) n.set(CHIP_OF[key](a), (n.get(CHIP_OF[key](a)) ?? 0) + 1);
    const chip = (value, text, title, count) =>
        h(
            "button",
            {
                type: "button",
                class: "chip",
                title: title || null,
                "aria-pressed": S[key] === value ? "true" : "false",
                onclick: () => {
                    S[key] = value;
                    S.limit = PAGE;
                    remember();
                    renderTree();
                    renderGrid();
                },
            },
            text,
            h("span", { class: "chip-count" }, num(count)),
        );
    return h(
        "div",
        { class: "chip-row" },
        h("span", { class: "chip-label dim small", "aria-hidden": "true" }, label),
        h(
            "div",
            { class: "chips", role: "group", "aria-label": label },
            chip("all", t("Tout"), "", pool.length),
            entries.map(([value, text, title]) => chip(value, text, title, n.get(value) ?? 0)),
        ),
    );
}

/** The chip rows, their counts following the folder, the search and the other rows. */
function renderChips(base) {
    const present = new Set(S.manifest.assets.map((a) => a.type));
    fill(
        S.chips,
        chipRow("type", t("Type"), Object.keys(TYPE_CHIP).filter((k) => present.has(k)).map((k) => [k, t(TYPE_CHIP[k])]), base),
        chipRow("ext", t("Extension"), S.exts.map((e) => [e, e ? "." + e : t("sans extension")]), base),
        chipRow("state", t("État des PNG"), Object.entries(STATE_CHIP).map(([k, [text, title]]) => [k, t(text), t(title)]), base),
        chipRow("scale", t("Résolution"), Object.entries(SCALE_CHIP).map(([k, [text, title]]) => [k, t(text), t(title)]), base),
    );
}

export async function renderAssets(main, context) {
    ctx = context;
    closeFiche();
    closeAtelier();
    fill(main, h("p", { class: "dim" }, t("Lecture du paquet d'assets…")));
    const [manifest, favorites, changes, locks] = await Promise.all([
        api("GET", "/assets/manifest"),
        api("GET", "/favorites"),
        api("GET", "/assets/changes"),
        api("GET", "/ai/locks").catch(() => ({ locks: [] })), // Only the ✎ badges are missing without it.
    ]);
    if (!manifest.pack) {
        fill(
            main,
            h(
                "section",
                { class: "card" },
                h("h1", {}, t("Assets")),
                h("p", {}, t("Aucun paquet d'assets n'est encore publié.")),
                h("p", { class: "dim" }, t("Le paquet est publié avec chaque version du jeu ; il apparaîtra ici après la prochaine publication.")),
            ),
        );
        S = null;
        return;
    }
    const kept = load(KEY) ?? {};
    const fromHash = stateFromHash();
    S = {
        manifest,
        ...index(manifest),
        favs: new Set(favorites.favorites.map((f) => f.path)),
        missing: favorites.missing,
        folder: ALL,
        asset: null,
        query: "",
        type: typeof kept.type === "string" && (kept.type === "all" || kept.type in TYPE_CHIP) ? kept.type : "all",
        ext: "all",
        state: typeof kept.state === "string" && kept.state in STATE_CHIP ? kept.state : "all",
        scale: typeof kept.scale === "string" && kept.scale in SCALE_CHIP ? kept.scale : "all",
        limit: PAGE,
        open: new Set(),
        changes: new Map(),
        changeList: [],
        modCount: new Map(),
        picked: new Set(),
        pickBar: null,
        fiche: false,
        fichePath: null,
        pushed: false,
    };
    // 2.153: the extensions of the pack, the most frequent first (its « Extension » chips).
    const extCount = new Map();
    for (const a of manifest.assets) extCount.set(extOf(a), (extCount.get(extOf(a)) ?? 0) + 1);
    S.exts = [...extCount].sort((a, b) => b[1] - a[1] || a[0].localeCompare(b[0])).map(([e]) => e);
    if (typeof kept.ext === "string" && extCount.has(kept.ext)) S.ext = kept.ext;
    setLocks(locksOf(locks));
    setChanges(changes);
    clearInterval(lockTimer);
    lockTimer = setInterval(pollLocks, LOCK_POLL_MS);
    const want = fromHash.folder ?? kept.folder;
    if (knownKey(want)) S.folder = want;
    const asset = fromHash.asset ?? (fromHash.folder ? null : kept.asset);
    const ficheAsset = fromHash.fiche && asset && (S.byPath.has(asset) || S.changes.has(asset)) ? asset : null;
    if (asset && S.byPath.has(asset)) S.asset = asset;
    if (ficheAsset) S.asset = ficheAsset;
    if (S.asset && S.byPath.has(S.asset) && S.folder === ALL && !fromHash.folder) S.folder = S.byPath.get(S.asset).folder || ALL;
    if (!knownKey(S.folder)) S.folder = ALL;
    S.fiche = !!ficheAsset;

    const pack = manifest.pack;
    const search = h("input", {
        type: "search",
        class: "search",
        id: "asset-search",
        placeholder: t("Rechercher : nom, chemin, dossier, utilisé par…"),
        autocomplete: "off",
        spellcheck: "false",
    });
    search.addEventListener("input", () => {
        S.query = search.value;
        S.limit = PAGE;
        renderGrid();
    });
    S.tree = h("nav", { class: "tree", "aria-label": t("Dossiers") });
    S.grid = h("div", { class: "browser-grid" });
    S.detail = h("aside", { class: "detail card", "aria-label": t("Fiche de l'asset") });
    let browser = null;
    S.status = h("p", { class: "status-line dim", role: "status" });
    S.chips = h("div", { class: "chip-rows" });
    bulkInit({
        say,
        failed,
        changed: refreshChanges,
        unpick: (paths) => {
            for (const p of paths) S?.picked.delete(p);
        },
        openModified: (folder) => openFolder(folder && (S.modCount.get(folder) ?? 0) > 0 ? MODP + folder : MOD),
    });
    S.ficheBox = h("section", { class: "fiche", hidden: true, "aria-label": t("Fiche de la texture") });
    S.atelierBox = h("section", { class: "atelier", hidden: true, "aria-label": t("Atelier Claude") });
    S.resumeBar = h("div", {});
    S.explorer = h(
        "section",
        { class: "assets" },
        S.resumeBar,
        h(
            "div",
            { class: "assets-head" },
            h("h1", {}, t("Assets")),
            h(
                "p",
                { class: "dim" },
                t("Paquet de la version {0} · publié le {1} · {2} assets · {3}", pack.game_version, when(pack.published_at), pack.asset_count, bytes(pack.bytes)),
            ),
            pack.dropped > 0 ? h("p", { class: "warn" }, t("{0} entrées du manifeste ont été écartées (chemin, taille ou position invalides).", pack.dropped)) : null,
            h(
                "p",
                { class: "dim small" },
                t("Les textures (images PNG) se remplacent depuis leur fiche, ou plusieurs à la fois : glisse des PNG, un dossier ou un .zip sur un dossier. Les autres fichiers sont en lecture seule."),
            ),
        ),
        h(
            "div",
            { class: "assets-body" },
            h("details", { class: "tree-box card", open: true }, h("summary", {}, t("Dossiers")), S.tree),
            (browser = h(
                "div",
                { class: "browser" },
                h("div", { class: "toolbar" }, h("label", { class: "sr-only", for: "asset-search" }, t("Rechercher")), search, S.chips),
                S.status,
                S.grid,
            )),
            S.detail,
        ),
    );
    fill(main, S.explorer, S.ficheBox, S.atelierBox);
    renderResume();
    dropToImport(browser);
    // A phone starts with the folders folded.
    if (window.matchMedia("(max-width: 760px)").matches) S.tree.parentElement.open = false;
    openFolder(S.folder);
    renderDetail();
    if (S.fiche) showFiche(S.asset);
    if (!listening) {
        listening = true;
        window.addEventListener("hashchange", () => {
            if (!S || !location.hash.startsWith("#/assets")) return;
            applyHash(stateFromHash());
        });
    }
}
