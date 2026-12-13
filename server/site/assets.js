// Assets: the game's asset pack as ADMINISTRATION › Assets shows it (the manifest's folders, in its order),
// « Favoris » first and « Tous les assets »; a search (name, path, folder, users) and filters by type; the
// thumbnails (loaded as they come into view) with a star each; the chosen asset's sheet: its preview on a
// checkerboard (an animation plays its clips), what is known of it, what uses it, its downloads. The folder
// and the asset chosen are kept in the address (#/assets?f=…&a=…) and in this browser.

import { ApiError, api, errorText, fileUrl, thumbUrl, zipUrl } from "./api.js";
import { fill, fold, h, load, save } from "./dom.js";
import { N_, bytes, num, t, tn, when } from "./i18n.js";

const KEY = "cosmic-site:assets";
const FAV = "@favoris";
const ALL = "@tous";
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
const GLYPH = { sound: "♪", music: "♫", font: "Aa", data: "{ }", text: "TXT", other: "•", image: "▦", animation: "▶" };

let S = null;
let ctx = null;
let listening = false;

function stateFromHash() {
    const q = location.hash.indexOf("?");
    const p = new URLSearchParams(q >= 0 ? location.hash.slice(q + 1) : "");
    return { folder: p.get("f"), asset: p.get("a") };
}

function remember() {
    const p = new URLSearchParams();
    p.set("f", S.folder);
    if (S.asset) p.set("a", S.asset);
    history.replaceState(null, "", "#/assets?" + p.toString());
    save(KEY, { folder: S.folder, asset: S.asset, type: S.type });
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

function visible() {
    let list = S.manifest.assets;
    if (S.folder === FAV) list = list.filter((a) => S.favs.has(a.path));
    else if (S.folder !== ALL) {
        const set = subtree(S.folder);
        list = list.filter((a) => set.has(a.folder));
    }
    if (S.type !== "all") list = list.filter((a) => a.type === S.type);
    const words = fold(S.query).split(/\s+/).filter(Boolean);
    if (words.length) list = list.filter((a) => words.every((w) => searchable(a).includes(w)));
    return list;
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

function thumbSource(a) {
    const sha = S.manifest.pack.sha256;
    if (a.thumb) return thumbUrl(a.path, sha);
    if (a.type === "image" && a.bytes <= RAW_THUMB_MAX) return fileUrl(a.path);
    if (a.type === "animation" && a.sheet) {
        const sheet = S.byPath.get(a.sheet);
        if (sheet?.thumb) return thumbUrl(sheet.path, sha);
        if (sheet && sheet.bytes <= RAW_THUMB_MAX) return fileUrl(sheet.path);
    }
    return null;
}

function thumbBox(a, cls) {
    const src = thumbSource(a);
    const img = src ? h("img", { src, alt: "", loading: "lazy", decoding: "async", class: "pixelated" }) : null;
    if (img) img.addEventListener("error", () => img.replaceWith(h("span", { class: "glyph", "aria-hidden": "true" }, GLYPH[a.type] ?? "•")));
    return h("span", { class: cls + " checker" }, img ?? h("span", { class: "glyph", "aria-hidden": "true" }, GLYPH[a.type] ?? "•"));
}

// ------------------------------------------------------------------ tree

function folderButton(key, label, count, depth) {
    const b = h(
        "button",
        { type: "button", class: "tree-folder", "aria-current": S.folder === key ? "true" : false, onclick: () => openFolder(key) },
        h("span", { class: "tree-label" }, label),
        h("span", { class: "count" }, num(count)),
    );
    b.style.setProperty("--depth", String(depth));
    return b;
}

function treeBranch(parent, depth) {
    const kids = S.children.get(parent) ?? [];
    if (!kids.length) return null;
    return h(
        "ul",
        { class: "tree-list" },
        kids.map((f) => {
            const sub = S.children.get(f.id)?.length > 0;
            const open = S.open.has(f.id);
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
                              if (S.open.has(f.id)) S.open.delete(f.id);
                              else S.open.add(f.id);
                              renderTree();
                          },
                      },
                      open ? "▾" : "▸",
                  )
                : h("span", { class: "tree-toggle-space", "aria-hidden": "true" });
            const row = h("div", { class: "tree-row" }, toggle, folderButton(f.id, name, S.count.get(f.id) ?? 0, depth));
            row.style.setProperty("--depth", String(depth));
            return h("li", {}, row, open ? treeBranch(f.id, depth + 1) : null);
        }),
    );
}

function renderTree() {
    const favCount = S.manifest.assets.filter((a) => S.favs.has(a.path)).length;
    fill(
        S.tree,
        h(
            "ul",
            { class: "tree-list tree-top" },
            h("li", {}, h("div", { class: "tree-row" }, h("span", { class: "tree-toggle-space star-mark", "aria-hidden": "true" }, "★"), folderButton(FAV, t("Favoris"), favCount, 0))),
            h("li", {}, h("div", { class: "tree-row" }, h("span", { class: "tree-toggle-space", "aria-hidden": "true" }), folderButton(ALL, t("Tous les assets"), S.manifest.assets.length, 0))),
        ),
        treeBranch("", 0),
    );
}

function openFolder(key) {
    S.folder = key;
    S.limit = PAGE;
    // Its parents open, to see where it is.
    let id = S.folderById.get(key)?.parent;
    while (id) {
        S.open.add(id);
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
    const list = visible();
    const shown = list.slice(0, S.limit);
    const title = S.folder === FAV ? t("Favoris") : S.folder === ALL ? t("Tous les assets") : trail(S.folder);
    const head = h(
        "div",
        { class: "grid-head" },
        h("h2", { class: "grid-title" }, title),
        h("span", { class: "dim" }, list.length > 1 ? t("{0} assets", list.length) : t("{0} asset", list.length)),
        S.folder !== FAV && S.folder !== ALL ? zipControl(S.folder, t("Télécharger le dossier (.zip)")) : null,
    );
    let body;
    if (!list.length) {
        const empty =
            S.folder === FAV && !S.query && S.type === "all"
                ? t("Aucun favori : l'étoile d'un asset l'ajoute ici.")
                : t("Aucun asset ne correspond.");
        body = h("p", { class: "dim empty" }, empty);
    } else {
        body = h(
            "ul",
            { class: "grid", "aria-label": t("Assets du dossier") },
            shown.map((a) => {
                const fav = S.favs.has(a.path);
                return h(
                    "li",
                    { class: "tile" + (S.asset === a.path ? " selected" : "") },
                    h(
                        "button",
                        { type: "button", class: "tile-open", "aria-pressed": S.asset === a.path ? "true" : "false", title: a.path, onclick: () => openAsset(a.path) },
                        thumbBox(a, "tile-thumb"),
                        h("span", { class: "tile-name", translate: "no" }, a.name),
                        h("span", { class: "tile-info" }, infoOf(a)),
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
    fill(S.grid, head, body, more, missing);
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

function openAsset(path) {
    S.asset = path;
    remember();
    for (const tile of S.grid.querySelectorAll(".tile")) {
        const b = tile.querySelector(".tile-open");
        const on = b?.getAttribute("title") === path;
        tile.classList.toggle("selected", on);
        b?.setAttribute("aria-pressed", on ? "true" : "false");
    }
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
    const uses = a.uses.length
        ? h(
              "ul",
              { class: "uses" },
              a.uses.map((u) => h("li", {}, h("span", { class: "pill" }, tn(u.kind)), " ", tn(u.name), u.count > 1 ? h("span", { class: "dim" }, ` ×${num(u.count)}`) : null)),
          )
        : h("p", { class: "dim" }, a.unused ? t("Inutilisé : rien dans le jeu ne le nomme.") : t("Aucun usage connu."));
    const fav = S.favs.has(a.path);
    fill(
        S.detail,
        h("div", { class: "detail-head" }, h("h2", { class: "detail-name", translate: "no" }, a.name), starButton(a, fav)),
        h("p", { class: "path", translate: "no" }, a.path),
        preview,
        h("dl", { class: "facts" }, facts),
        h("h3", {}, t("Utilisé par")),
        uses,
        h(
            "div",
            { class: "actions" },
            h("a", { class: "button primary", href: fileUrl(a.path, true), download: a.name }, t("Télécharger")),
            S.folderById.has(a.folder) ? zipControl(a.folder, t("Télécharger le dossier (.zip)")) : null,
        ),
    );
    fillPreview(preview, a);
}

/** An image at a whole scale that fits the box (pixels kept sharp). */
function sharpImage(src, w, h0, box) {
    const img = h("img", { src, alt: "", class: "pixelated", decoding: "async" });
    if (w > 0 && h0 > 0) {
        const room = Math.max(64, box.clientWidth - 24 || 320);
        const scale = w <= room ? Math.max(1, Math.min(8, Math.floor(room / w), Math.floor(320 / h0))) : room / w;
        img.style.width = `${Math.round(w * scale)}px`;
    }
    return img;
}

function fillPreview(box, a) {
    const note = (text) => box.append(h("p", { class: "preview-note dim" }, text));
    switch (a.type) {
        case "image":
            box.append(sharpImage(fileUrl(a.path), a.width, a.height, box));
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

function loadImage(src) {
    return new Promise((resolve, reject) => {
        const img = new Image();
        img.onload = () => resolve(img);
        img.onerror = () => reject(new Error("image"));
        img.src = src;
    });
}

const int = (v, d = 0) => (Number.isInteger(v) && v >= 0 ? v : d);

/** The animation's clips (its JSON: frameWidth/frameHeight, clips by row, start, count, fps or durations). */
function clipsOf(def, a) {
    const fw = int(def?.frameWidth, a.width) || a.width;
    const fh = int(def?.frameHeight, a.height) || a.height;
    const clips = [];
    if (def && typeof def.clips === "object" && def.clips && !Array.isArray(def.clips))
        for (const [name, c] of Object.entries(def.clips).slice(0, 200)) {
            if (!c || typeof c !== "object") continue;
            const count = Math.max(1, Math.min(1000, int(c.count, 1)));
            const fps = typeof c.fps === "number" && c.fps > 0.1 ? c.fps : 10;
            const durations = Array.from({ length: count }, (_v, i) =>
                Array.isArray(c.durations) && typeof c.durations[i] === "number" && c.durations[i] > 0.001 ? c.durations[i] : 1 / fps,
            );
            clips.push({ name, row: int(c.row), start: int(c.start), durations, loop: c.loop !== false });
        }
    return { fw, fh, clips };
}

async function animationPreview(box, a) {
    const sheet = a.sheet ? S.byPath.get(a.sheet) : null;
    let def = null;
    let img = null;
    try {
        if (!sheet) throw new Error("sheet");
        const [r, image] = await Promise.all([fetch(fileUrl(a.path), { credentials: "same-origin" }), loadImage(fileUrl(sheet.path))]);
        def = r.ok && a.bytes <= 1024 * 1024 ? await r.json() : null;
        img = image;
    } catch {
        // Below: the sheet alone, or nothing.
    }
    if (!box.isConnected) return;
    const { fw, fh, clips } = clipsOf(def, a);
    if (!img || !clips.length || fw <= 0 || fh <= 0) {
        if (sheet) box.append(sharpImage(fileUrl(sheet.path), sheet.width, sheet.height, box));
        box.append(h("p", { class: "preview-note dim" }, sheet ? t("Planche seule : les clips n'ont pas pu être lus.") : t("Planche introuvable dans le paquet.")));
        return;
    }
    const room = Math.max(64, box.clientWidth - 24 || 320);
    const scale = Math.max(1, Math.min(8, Math.floor(room / fw), Math.floor(280 / fh)));
    const canvas = h("canvas", { width: fw * scale, height: fh * scale, class: "anim", role: "img", "aria-label": t("Animation {0}", a.name) });
    const g = canvas.getContext("2d");
    let clip = clips[0];
    let frame = 0;
    let acc = 0;
    let last = 0;
    let playing = true;
    const draw = () => {
        g.clearRect(0, 0, canvas.width, canvas.height);
        g.imageSmoothingEnabled = false;
        g.drawImage(img, (clip.start + frame) * fw, clip.row * fh, fw, fh, 0, 0, fw * scale, fh * scale);
    };
    const tick = (now) => {
        if (!canvas.isConnected) return;
        if (playing) {
            acc += last ? (now - last) / 1000 : 0;
            while (acc >= clip.durations[frame]) {
                acc -= clip.durations[frame];
                if (frame + 1 < clip.durations.length) frame++;
                else if (clip.loop) frame = 0;
                else {
                    acc = 0;
                    break;
                }
            }
            draw();
        }
        last = now;
        requestAnimationFrame(tick);
    };
    const playButton = h("button", { type: "button", class: "ghost small", "aria-pressed": "true" }, t("Pause"));
    playButton.addEventListener("click", () => {
        playing = !playing;
        playButton.textContent = playing ? t("Pause") : t("Lecture");
        playButton.setAttribute("aria-pressed", playing ? "true" : "false");
    });
    const clipButtons = clips.map((c) => {
        const b = h("button", { type: "button", class: "chip small", "aria-pressed": c === clip ? "true" : "false", translate: "no" }, c.name);
        b.addEventListener("click", () => {
            clip = c;
            frame = 0;
            acc = 0;
            for (const x of clipButtons) x.setAttribute("aria-pressed", x === b ? "true" : "false");
            draw();
        });
        return b;
    });
    box.append(canvas);
    box.after(h("div", { class: "clip-bar" }, playButton, h("div", { class: "chips", role: "group", "aria-label": t("Clips") }, clipButtons)));
    draw();
    requestAnimationFrame(tick);
}

// ------------------------------------------------------------------ page

function typeChips() {
    const present = new Set(S.manifest.assets.map((a) => a.type));
    const chip = (value, label) =>
        h(
            "button",
            {
                type: "button",
                class: "chip",
                "aria-pressed": S.type === value ? "true" : "false",
                onclick: (ev) => {
                    S.type = value;
                    S.limit = PAGE;
                    for (const b of ev.currentTarget.parentElement.children) b.setAttribute("aria-pressed", b === ev.currentTarget ? "true" : "false");
                    remember();
                    renderGrid();
                },
            },
            label,
        );
    return h("div", { class: "chips", role: "group", "aria-label": t("Filtrer par type") }, chip("all", t("Tout")), Object.keys(TYPE_CHIP).filter((k) => present.has(k)).map((k) => chip(k, t(TYPE_CHIP[k]))));
}

export async function renderAssets(main, context) {
    ctx = context;
    fill(main, h("p", { class: "dim" }, t("Lecture du paquet d'assets…")));
    const [manifest, favorites] = await Promise.all([api("GET", "/assets/manifest"), api("GET", "/favorites")]);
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
        limit: PAGE,
        open: new Set(),
    };
    const want = fromHash.folder ?? kept.folder;
    if (want === FAV || want === ALL || S.folderById.has(want)) S.folder = want;
    const asset = fromHash.asset ?? (fromHash.folder ? null : kept.asset);
    if (asset && S.byPath.has(asset)) S.asset = asset;
    if (S.asset && S.folder === ALL && !fromHash.folder) S.folder = S.byPath.get(S.asset).folder || ALL;
    if (S.folder !== FAV && S.folder !== ALL && !S.folderById.has(S.folder)) S.folder = ALL;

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
    S.status = h("p", { class: "status-line dim", role: "status" });
    fill(
        main,
        h(
            "section",
            { class: "assets" },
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
                h("p", { class: "dim small" }, t("Lecture seule : rien n'est modifié ici.")),
            ),
            h(
                "div",
                { class: "assets-body" },
                h("details", { class: "tree-box card", open: true }, h("summary", {}, t("Dossiers")), S.tree),
                h(
                    "div",
                    { class: "browser" },
                    h("div", { class: "toolbar" }, h("label", { class: "sr-only", for: "asset-search" }, t("Rechercher")), search, typeChips()),
                    S.status,
                    S.grid,
                ),
                S.detail,
            ),
        ),
    );
    // A phone starts with the folders folded.
    if (window.matchMedia("(max-width: 760px)").matches) S.tree.parentElement.open = false;
    openFolder(S.folder);
    renderDetail();
    if (!listening) {
        listening = true;
        window.addEventListener("hashchange", () => {
            if (!S || !location.hash.startsWith("#/assets")) return;
            const st = stateFromHash();
            if (st.folder && st.folder !== S.folder && (st.folder === FAV || st.folder === ALL || S.folderById.has(st.folder))) openFolder(st.folder);
            if (st.asset !== S.asset && (!st.asset || S.byPath.has(st.asset))) {
                S.asset = st.asset;
                renderDetail();
            }
        });
    }
}
