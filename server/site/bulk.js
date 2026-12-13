// Several files or textures at once (2.151, docs/online/SITE.md « Plusieurs fichiers à la fois »):
// - an import: PNG files, a folder or a .zip dropped on a folder of Assets (or chosen with « Importer des PNG ou un
//   .zip… »). Each PNG goes to the asset of the same name in that folder (when two assets have that name, its path in
//   the .zip or the folder decides). The list is shown first; then each file is sent as a new revision of its asset
//   (a proposal, as from a sheet: nothing is published, the server makes all its checks);
// - a publication: the last proposal of each texture chosen in « Modifiés » (Ctrl+clic), or of all those of the view,
//   after a confirmation, one after the other (each decision goes to the Journal, as from a sheet).
// A box above the grid says what is going on and what became of each file or texture.

import { ApiError, api, errorText, uploadPng } from "./api.js";
import { fill, h } from "./dom.js";
import { checkText, confirmAction } from "./fiche.js";
import { bytes, t } from "./i18n.js";

/** server/src/pngCheck.ts PNG_MAX_BYTES: a heavier file is refused by the server, so it is not sent. */
const PNG_MAX = 16 * 1024 * 1024;
/** A .zip is read in memory: 1 GB at most. */
const ZIP_MAX = 1024 * 1024 * 1024;
/** The PNG files of one import. */
const FILES_MAX = 1000;
/** Files sent at the same time. */
const PARALLEL = 3;

let env = null;
let box = null;
/** The import or publication shown: {kind, phase, rows, …}; it goes on while another folder is shown. */
let job = null;

/** The box above the grid (the same element each time: the grid is drawn again around it). */
export function bulkInit(environment) {
    env = environment;
    box = h("section", { class: "bulk card", "aria-live": "polite", hidden: true });
    draw();
}

export function bulkBox() {
    return box;
}

/** An import or a publication is running: another one waits for its end. */
export function bulkBusy() {
    return !!job && (job.phase === "reading" || job.phase === "running");
}

// ------------------------------------------------------------------ reading what was dropped

const baseName = (name) => name.slice(name.lastIndexOf("/") + 1);
const junk = (name) => /(^|\/)__MACOSX\//.test(name) || baseName(name).startsWith("._") || /^(\.DS_Store|Thumbs\.db|desktop\.ini)$/i.test(baseName(name));

/**
 * A drop on the grid: its files and folders are taken now (the browser forgets them once the event is over), then
 * read (the PNGs of a .zip, those of a folder and of its sub-folders).
 */
export function importDrop(dt, scope, all) {
    const items = [...(dt.items ?? [])].filter((i) => i.kind === "file");
    const entries = items.map((i) => (typeof i.webkitGetAsEntry === "function" ? i.webkitGetAsEntry() : null));
    const files = [...(dt.files ?? [])];
    start(scope, all, async (out) => {
        if (entries.length && entries.every(Boolean)) for (const e of entries) await walk(e, out, 0);
        else for (const f of files) await addFile(f, f.name, out);
    });
}

/** Files chosen with « Importer des PNG ou un .zip… ». */
export function importFiles(fileList, scope, all) {
    const files = [...fileList];
    start(scope, all, async (out) => {
        for (const f of files) await addFile(f, f.name, out);
    });
}

function start(scope, all, read) {
    if (bulkBusy()) return env.say(t("Un import ou une publication est déjà en cours : attends sa fin."), true);
    const mine = (job = { kind: "import", phase: "reading", scope, rows: [], skipped: [] });
    draw();
    const out = { files: [], skipped: [], over: false };
    read(out)
        .catch(() => out.skipped.push({ name: "", why: t("lecture impossible") }))
        .then(() => {
            if (job !== mine) return;
            mine.rows = match(out.files, scope.assets, all);
            mine.skipped = out.skipped;
            mine.over = out.over;
            mine.phase = "review";
            draw();
            box.querySelector("button.primary:not(:disabled)")?.focus({ preventScroll: true });
        });
}

async function walk(entry, out, depth) {
    if (out.over) return;
    if (entry.isFile) {
        let file;
        try {
            file = await new Promise((resolve, reject) => entry.file(resolve, reject));
        } catch {
            return void out.skipped.push({ name: entry.fullPath, why: t("lecture impossible") });
        }
        await addFile(file, entry.fullPath.replace(/^\/+/, ""), out);
    } else if (entry.isDirectory && depth < 16) {
        const reader = entry.createReader();
        for (;;) {
            let batch;
            try {
                batch = await new Promise((resolve, reject) => reader.readEntries(resolve, reject));
            } catch {
                return void out.skipped.push({ name: entry.fullPath, why: t("lecture impossible") });
            }
            if (!batch.length) break;
            for (const e of batch) await walk(e, out, depth + 1);
        }
    }
}

async function addFile(file, name, out) {
    if (junk(name)) return;
    if (/\.zip$/i.test(name)) return unzip(file, name, out);
    if (!/\.png$/i.test(name)) return void out.skipped.push({ name, why: t("pas un PNG") });
    if (out.files.length >= FILES_MAX) return void (out.over = true);
    out.files.push({ name, shown: name, file });
}

/** The PNGs of a .zip (stored or deflated, as every zip tool writes them), read here: nothing is sent but them. */
async function unzip(file, name, out) {
    const skip = (entry, why) => out.skipped.push({ name: entry ? `${name} › ${entry}` : name, why });
    if (file.size > ZIP_MAX) return skip("", t("archive de plus de {0}", bytes(ZIP_MAX)));
    let buf;
    try {
        buf = new Uint8Array(await file.arrayBuffer());
    } catch {
        return skip("", t("lecture impossible"));
    }
    const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
    let end = -1;
    for (let i = buf.length - 22; i >= Math.max(0, buf.length - 22 - 65535); i--)
        if (dv.getUint32(i, true) === 0x06054b50) {
            end = i;
            break;
        }
    if (end < 0) return skip("", t("pas une archive .zip lisible"));
    const count = dv.getUint16(end + 10, true);
    let p = dv.getUint32(end + 16, true);
    if (count === 0xffff || p === 0xffffffff) return skip("", t("archive ZIP64 : non prise en charge, refais-la en .zip ordinaire"));
    const names = new TextDecoder("utf-8");
    for (let k = 0; k < count; k++) {
        if (p + 46 > buf.length || dv.getUint32(p, true) !== 0x02014b50) return skip("", t("archive abîmée"));
        const flags = dv.getUint16(p + 8, true);
        const method = dv.getUint16(p + 10, true);
        const csize = dv.getUint32(p + 20, true);
        const usize = dv.getUint32(p + 24, true);
        const nlen = dv.getUint16(p + 28, true);
        const local = dv.getUint32(p + 42, true);
        const entry = names.decode(buf.subarray(p + 46, p + 46 + nlen)).replace(/\\/g, "/");
        p += 46 + nlen + dv.getUint16(p + 30, true) + dv.getUint16(p + 32, true);
        if (entry.endsWith("/") || junk(entry)) continue;
        if (!/\.png$/i.test(entry)) {
            skip(entry, t("pas un PNG"));
            continue;
        }
        if (out.files.length >= FILES_MAX) return void (out.over = true);
        if (flags & 1) {
            skip(entry, t("chiffré par un mot de passe"));
            continue;
        }
        if (usize > PNG_MAX) {
            skip(entry, t("plus de 16 Mo"));
            continue;
        }
        if (method !== 0 && method !== 8) {
            skip(entry, t("compression non prise en charge"));
            continue;
        }
        if (method === 8 && typeof DecompressionStream === "undefined") {
            skip(entry, t("ce navigateur ne sait pas décompresser un .zip : dépose les PNG eux-mêmes"));
            continue;
        }
        if (local + 30 > buf.length || dv.getUint32(local, true) !== 0x04034b50) {
            skip(entry, t("archive abîmée"));
            continue;
        }
        const from = local + 30 + dv.getUint16(local + 26, true) + dv.getUint16(local + 28, true);
        const data = buf.subarray(from, Math.min(buf.length, from + csize));
        let png = null;
        try {
            png = method === 0 ? data.slice() : await inflate(data, PNG_MAX);
        } catch {
            skip(entry, t("illisible dans l'archive"));
            continue;
        }
        if (!png) {
            skip(entry, t("plus de 16 Mo"));
            continue;
        }
        out.files.push({ name: entry, shown: `${name} › ${entry}`, file: new Blob([png], { type: "image/png" }) });
    }
}

/** Deflated bytes, inflated up to `max` bytes (null beyond: a file that lies on its size is not read further). */
async function inflate(data, max) {
    const reader = new Blob([data]).stream().pipeThrough(new DecompressionStream("deflate-raw")).getReader();
    const parts = [];
    let n = 0;
    for (;;) {
        const { done, value } = await reader.read();
        if (done) break;
        n += value.length;
        if (n > max) {
            await reader.cancel();
            return null;
        }
        parts.push(value);
    }
    const out = new Uint8Array(n);
    let o = 0;
    for (const v of parts) out.set(v, o), (o += v.length);
    return out;
}

// ------------------------------------------------------------------ which asset each file replaces

/** « aurorax_x4.png », « aurorax@2x.png »: the name of the asset they were made for. */
const unscaled = (base) => base.replace(/(?:[_@-](?:x[124]|[124]x))(\.png)$/i, "$1");

function byName(list) {
    const m = new Map();
    for (const a of list) {
        if (a.type !== "image" || !/\.png$/i.test(a.path)) continue;
        const k = baseName(a.path).toLowerCase();
        if (!m.has(k)) m.set(k, []);
        m.get(k).push(a);
    }
    return m;
}

/** Two assets of that name: the one whose folders end like those of the file in the .zip or the folder dropped. */
function bySuffix(name, cands) {
    const dirs = name.toLowerCase().split("/").slice(0, -1).reverse();
    const score = (a) => {
        const parts = a.path.toLowerCase().split("/").slice(0, -1).reverse();
        let n = 0;
        while (n < dirs.length && n < parts.length && dirs[n] === parts[n]) n++;
        return n;
    };
    const best = Math.max(...cands.map(score));
    return best > 0 ? cands.filter((a) => score(a) === best) : cands;
}

function match(files, scope, all) {
    const here = byName(scope);
    const everywhere = byName(all);
    const find = (m, base) => m.get(base) ?? m.get(unscaled(base).toLowerCase()) ?? [];
    const taken = new Map();
    const rows = files.map((f) => {
        const row = { name: f.shown, file: f.file, size: f.file.size, path: null, state: "", note: "" };
        const base = baseName(f.name).toLowerCase();
        let cands = find(here, base);
        if (cands.length > 1) cands = bySuffix(f.name, cands);
        if (!cands.length) {
            const other = find(everywhere, base);
            row.state = other.length ? "elsewhere" : "unknown";
            row.note = other
                .slice(0, 3)
                .map((a) => a.path)
                .join(", ");
            return row;
        }
        if (cands.length > 1) {
            row.state = "ambiguous";
            row.note = cands.map((a) => a.path).join(", ");
            return row;
        }
        const a = cands[0];
        row.path = a.path;
        if (a.locked) row.state = "locked";
        else if (row.size > PNG_MAX) row.state = "big";
        else if (row.size === 0) row.state = "empty";
        else if (taken.has(a.path)) {
            row.state = "twice";
            row.note = taken.get(a.path).name;
        } else {
            row.state = "ready";
            taken.set(a.path, row);
        }
        return row;
    });
    const rank = (r) => (r.state === "ready" ? 0 : 1);
    return rows.sort((a, b) => rank(a) - rank(b) || (a.path ?? a.name).localeCompare(b.path ?? b.name));
}

// ------------------------------------------------------------------ sending

async function runImport() {
    const mine = job;
    mine.phase = "running";
    mine.stop = false;
    const queue = mine.rows.filter((r) => r.state === "ready");
    mine.total = queue.length;
    mine.sent = 0;
    draw();
    const worker = async () => {
        while (!mine.stop && queue.length) {
            const r = queue.shift();
            r.state = "sending";
            draw();
            try {
                const res = await uploadPng(r.path, r.file);
                r.state = "done";
                r.revision = res.revision.revision;
                r.scale = res.revision.scale;
            } catch (e) {
                if (e instanceof ApiError && e.sessionLost) {
                    mine.stop = true;
                    r.state = "notsent";
                    env.failed(e);
                } else if (e instanceof ApiError && Array.isArray(e.details?.checks)) {
                    r.state = "refused";
                    r.note = e.details.checks
                        .filter((c) => !c.ok)
                        .map(checkText)
                        .join(" · ");
                } else {
                    // A limit reached or the network gone: the files left are not sent.
                    if (e instanceof ApiError && (e.status === 429 || e.status === 0)) mine.stop = true;
                    r.state = "error";
                    r.note = errorText(e);
                }
            }
            r.file = null;
            mine.sent++;
            draw();
        }
    };
    await Promise.all(Array.from({ length: PARALLEL }, worker));
    for (const r of mine.rows) if (r.state === "ready") r.state = "notsent";
    mine.phase = "done";
    draw();
    if (mine.rows.some((r) => r.state === "done")) env.changed();
}

/**
 * Publishes the last proposal of each of `items` ({path, name, id, revision}) after a confirmation; `idle`: the
 * textures chosen that have no proposal waiting (they do not change).
 */
export async function publishMany(items, idle = 0) {
    if (bulkBusy()) return env.say(t("Un import ou une publication est déjà en cours : attends sa fin."), true);
    if (!items.length) return;
    const n = items.length;
    const names = items
        .slice(0, 8)
        .map((i) => t("{0} (révision {1})", i.name, i.revision))
        .join(", ");
    const list = h("p", { class: "small bulk-names", translate: "no" }, n > 8 ? `${names} ${t("et {0} autres", n - 8)}` : names);
    const notes = [
        t("Tous les joueurs verront la dernière proposition de chaque texture ; la révision en ligne aujourd'hui, s'il y en a une, est retirée et reste dans l'historique. Chaque publication va au Journal."),
    ];
    if (idle > 0)
        notes.push(
            idle > 1
                ? t("{0} assets choisis n'ont pas de proposition en attente : ils ne changent pas.", idle)
                : t("{0} asset choisi n'a pas de proposition en attente : il ne change pas.", idle),
        );
    const ok = await confirmAction(n > 1 ? t("Publier {0} textures ?", n) : t("Publier {0} texture ?", n), notes.join(" "), t("Publier pour tous les joueurs"), false, list);
    if (!ok || bulkBusy()) return;
    const mine = (job = { kind: "publish", phase: "running", rows: items.map((i) => ({ ...i, state: "waiting", note: "" })), sent: 0, total: n, stop: false });
    draw();
    for (const r of mine.rows) {
        if (mine.stop) break;
        r.state = "sending";
        draw();
        try {
            await api("POST", "/assets/revision/publish", { id: r.id });
            r.state = "live";
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) {
                mine.stop = true;
                r.state = "waiting";
                env.failed(e);
            } else {
                if (e instanceof ApiError && (e.status === 429 || e.status === 0)) mine.stop = true;
                r.state = "error";
                r.note = errorText(e);
            }
        }
        mine.sent++;
        draw();
    }
    for (const r of mine.rows) if (r.state === "waiting") r.state = "notsent";
    mine.phase = "done";
    draw();
    const live = mine.rows.filter((r) => r.state === "live").map((r) => r.path);
    env.unpick(live);
    if (live.length) env.changed();
}

// ------------------------------------------------------------------ the box

function close() {
    job = null;
    draw();
}

const STATE_CLASS = {
    ready: "ok",
    done: "ok",
    live: "ok",
    sending: "dim",
    waiting: "dim",
    notsent: "dim",
    refused: "bad",
    error: "bad",
};

function stateText(r) {
    switch (r.state) {
        case "ready":
            return t("Prêt");
        case "unknown":
            return t("Aucun asset de ce nom dans ce dossier.");
        case "elsewhere":
            return t("Pas dans ce dossier : {0}. Dépose-le dans son dossier ou dans « Tous les assets ».", r.note);
        case "ambiguous":
            return t("Plusieurs assets portent ce nom ({0}) : dépose-le depuis son dossier.", r.note);
        case "locked":
            return t("Fichier verrouillé : il ne peut pas être remplacé.");
        case "big":
            return t("Fichier trop lourd : plus de 16 Mo.");
        case "empty":
            return t("Fichier vide.");
        case "twice":
            return t("En double : {0} remplace déjà cet asset.", r.note);
        case "sending":
            return t("Envoi…");
        case "waiting":
            return t("En attente");
        case "done":
            return r.scale > 1 ? t("Révision {0} importée (×{1}) : elle attend une décision.", r.revision, r.scale) : t("Révision {0} importée : elle attend une décision.", r.revision);
        case "live":
            return t("Révision {0} en ligne pour tous les joueurs.", r.revision);
        case "refused":
            return t("Refusé par le serveur : {0}", r.note);
        case "error":
            return r.note;
        case "notsent":
            return t("Non envoyé.");
        default:
            return "";
    }
}

function rowItem(r, withPath) {
    return h(
        "li",
        { class: "bulk-row" },
        h("span", { class: "bulk-file", translate: "no" }, withPath && r.path ? [r.name, h("span", { class: "dim" }, " → "), h("code", {}, r.path)] : r.name),
        h("span", { class: "bulk-state " + (STATE_CLASS[r.state] ?? "bad") }, stateText(r)),
    );
}

function draw() {
    if (!box) return;
    if (!job) {
        box.hidden = true;
        fill(box);
        return;
    }
    box.hidden = false;
    fill(box, job.kind === "import" ? importView(job) : publishView(job));
}

function importView(j) {
    if (j.phase === "reading") return [h("h2", {}, t("Import : lecture des fichiers…")), h("p", { class: "dim small" }, t("Les .zip sont ouverts ici, dans ce navigateur."))];
    const ready = j.rows.filter((r) => r.path && r.state !== "locked" && r.state !== "big" && r.state !== "empty" && r.state !== "twice");
    const others = j.rows.filter((r) => !ready.includes(r));
    const count = j.rows.filter((r) => r.state === "ready").length;
    const title =
        j.phase === "review"
            ? j.rows.length > 1
                ? t("Importer {0} fichiers dans « {1} »", j.rows.length, j.scope.label)
                : t("Importer {0} fichier dans « {1} »", j.rows.length, j.scope.label)
            : t("Import dans « {0} »", j.scope.label);
    const done = j.rows.filter((r) => r.state === "done").length;
    const failed = j.rows.filter((r) => r.state === "refused" || r.state === "error").length;
    const summary =
        j.phase === "running"
            ? t("Envoi : {0} / {1}", j.sent, j.total)
            : j.phase === "done"
              ? [
                    done > 1 ? t("{0} révisions importées.", done) : t("{0} révision importée.", done),
                    failed ? " " + (failed > 1 ? t("{0} fichiers refusés.", failed) : t("{0} fichier refusé.", failed)) : "",
                    done ? " " + t("Elles attendent une décision : « Modifiés » les montre, avec « Publier la sélection » et « Tout publier ».") : "",
                ].join("")
              : j.rows.length
                ? t("Chaque PNG devient une nouvelle révision (une proposition) de l'asset du même nom : rien n'est publié. Le serveur vérifie chaque fichier à l'envoi.")
                : t("Aucun PNG dans ce qui a été déposé.");
    const actions =
        j.phase === "review"
            ? [
                  h("button", { type: "button", class: "button primary", disabled: !count, onclick: runImport }, count > 1 ? t("Importer {0} révisions", count) : t("Importer {0} révision", count)),
                  h("button", { type: "button", class: "button ghost", onclick: close }, t("Annuler")),
              ]
            : j.phase === "running"
              ? [
                    h(
                        "button",
                        {
                            type: "button",
                            class: "button",
                            disabled: j.stop,
                            onclick: () => {
                                j.stop = true;
                                draw();
                            },
                        },
                        t("Arrêter après les envois en cours"),
                    ),
                ]
              : [
                    done ? h("button", { type: "button", class: "button primary", onclick: () => env.openModified(j.scope.folder) }, t("Voir dans « Modifiés »")) : null,
                    h("button", { type: "button", class: "button ghost", onclick: close }, t("Fermer")),
                ];
    return [
        h("h2", {}, title),
        h("p", { class: j.phase === "done" && failed ? "warn small" : "dim small" }, summary),
        h("div", { class: "actions" }, actions),
        j.over ? h("p", { class: "warn small" }, t("Plus de {0} PNG : seuls les {0} premiers sont pris.", FILES_MAX)) : null,
        ready.length
            ? [h("h3", {}, ready.length > 1 ? t("{0} fichiers reconnus", ready.length) : t("{0} fichier reconnu", ready.length)), h("ul", { class: "bulk-list" }, ready.map((r) => rowItem(r, true)))]
            : null,
        others.length
            ? [h("h3", {}, others.length > 1 ? t("{0} fichiers non importés", others.length) : t("{0} fichier non importé", others.length)), h("ul", { class: "bulk-list" }, others.map((r) => rowItem(r, true)))]
            : null,
        j.skipped.length
            ? h(
                  "details",
                  { class: "bulk-skipped" },
                  h("summary", {}, j.skipped.length > 1 ? t("{0} fichiers ignorés (pas des PNG)", j.skipped.length) : t("{0} fichier ignoré (pas un PNG)", j.skipped.length)),
                  h(
                      "ul",
                      { class: "bulk-list" },
                      j.skipped.map((s) => h("li", { class: "bulk-row" }, h("span", { class: "bulk-file", translate: "no" }, s.name), h("span", { class: "bulk-state dim" }, s.why))),
                  ),
              )
            : null,
    ];
}

function publishView(j) {
    const live = j.rows.filter((r) => r.state === "live").length;
    const failed = j.rows.filter((r) => r.state === "error").length;
    const summary =
        j.phase === "running"
            ? t("Publication : {0} / {1}", j.sent, j.total)
            : [
                  live > 1 ? t("{0} textures publiées pour tous les joueurs.", live) : t("{0} texture publiée pour tous les joueurs.", live),
                  failed ? " " + (failed > 1 ? t("{0} refusées par le serveur.", failed) : t("{0} refusée par le serveur.", failed)) : "",
              ].join("");
    const actions =
        j.phase === "running"
            ? h(
                  "button",
                  {
                      type: "button",
                      class: "button",
                      disabled: j.stop,
                      onclick: () => {
                          j.stop = true;
                          draw();
                      },
                  },
                  t("Arrêter après la publication en cours"),
              )
            : h("button", { type: "button", class: "button ghost", onclick: close }, t("Fermer"));
    return [
        h("h2", {}, t("Publication de plusieurs textures")),
        h("p", { class: j.phase === "done" && failed ? "warn small" : "dim small" }, summary),
        h("div", { class: "actions" }, actions),
        h(
            "ul",
            { class: "bulk-list" },
            j.rows.map((r) => rowItem({ ...r, name: r.path }, false)),
        ),
    ];
}
