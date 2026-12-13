// The sheet of a texture, 2.150 (docs/online/SITE.md « Avis » and « Pour une IA d'images »):
//  - « Avis »: what the administrators (or one of their API keys, shown « Automatique » with the key's name) think
//    of the asset or of one of its revisions, newest first, with up to 4 screenshots each (thumbnails, enlarged on
//    click) and one level of replies; a comment never publishes nor refuses anything;
//  - « Pour une IA d'images »: the sheet (.zip) to give an image AI with a prompt (GET /assets/template); 2.151: at
//    ×1, ×2 or ×4 of the original (the sizes the server accepts for the file), for a high-resolution texture.
// Everything comes from the server; the text of a comment is shown as text, never as HTML.

import { ApiError, api, commentImageUrl, download, errorText, templateUrl, uploadCommentImage } from "./api.js";
import { fill, h } from "./dom.js";
import { num, t, when } from "./i18n.js";

const MAX_IMAGES = 4;
const MAX_IMAGE_BYTES = 2 * 1024 * 1024;

/** The state kept while the sheet of a path is open (its draft survives a redraw of the sheet). */
let A = null;

function state(path) {
    if (A?.path !== path) {
        for (const s of A?.shots ?? []) URL.revokeObjectURL(s.preview);
        A = { path, draft: "", revision: "", shots: [], data: null, replyTo: null, replyDraft: "", busy: false, aiScale: 1 };
    }
    return A;
}

/** Forgets the drafts and the screenshots' previews (the sheet closes). */
export function closeAvis() {
    for (const s of A?.shots ?? []) URL.revokeObjectURL(s.preview);
    A = null;
}

const named = (p) => (p?.username ? p.username : t("un compte supprimé"));

function say(el, text, bad = false) {
    el.textContent = text;
    el.classList.toggle("error", bad);
    el.classList.toggle("ok", !bad && !!text);
}

/** A screenshot enlarged: a modal dialog (Échap or « Fermer » closes it). */
function enlarge(image, label) {
    const close = h("button", { type: "button", class: "button ghost" }, t("Fermer"));
    const dialog = h(
        "dialog",
        { class: "confirm card shot-dialog", "aria-label": label },
        h("div", { class: "shot-large checker" }, h("img", { src: commentImageUrl(image.id), alt: label, width: image.width, height: image.height })),
        h("p", { class: "dim small" }, `${image.width} × ${image.height} px`),
        h("div", { class: "actions" }, close),
    );
    close.addEventListener("click", () => dialog.close());
    dialog.addEventListener("close", () => dialog.remove());
    document.body.append(dialog);
    dialog.showModal();
    close.focus();
}

function shots(images, author) {
    if (!images.length) return null;
    return h(
        "ul",
        { class: "avis-shots" },
        images.map((img, i) => {
            const label = t("Capture {0} de {1}", i + 1, author);
            return h(
                "li",
                {},
                h(
                    "button",
                    { type: "button", class: "shot checker", "aria-label": t("Agrandir : {0}", label), onclick: () => enlarge(img, label) },
                    h("img", { src: commentImageUrl(img.id), alt: "", loading: "lazy", width: img.width, height: img.height }),
                ),
            );
        }),
    );
}

// ------------------------------------------------------------------ « Avis »

/**
 * The comments of `ctx.path` in `box`. ctx: {path, revisions (the sheet's history), revisionLabel(r), select(key) —
 * shows a revision as « après » —, failed(e)}.
 */
export async function renderAvis(box, ctx) {
    const s = state(ctx.path);
    s.box = box;
    s.ctx = ctx;
    if (!s.data) {
        fill(box, h("h2", { id: "avis-title" }, t("Avis ({0})", "…")), h("p", { class: "dim" }, t("Chargement…")));
        try {
            s.data = await api("GET", "/assets/comments?path=" + encodeURIComponent(ctx.path));
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.failed(e);
            if (A !== s) return;
            fill(box, h("h2", { id: "avis-title" }, t("Avis ({0})", "…")), h("p", { class: "error", role: "alert" }, errorText(e)));
            return;
        }
        if (A !== s) return;
    }
    draw();
}

async function reloadAvis() {
    const s = A;
    s.data = await api("GET", "/assets/comments?path=" + encodeURIComponent(s.path));
    if (A === s) draw();
}

function draw() {
    const s = A;
    const d = s.data;
    const items = d.comments.map((c) => commentItem(c, true));
    fill(
        s.box,
        h("h2", { id: "avis-title" }, t("Avis ({0})", d.total)),
        form(),
        items.length ? h("ol", { class: "avis-list" }, items) : h("p", { class: "dim" }, t("Aucun avis pour l'instant.")),
        d.total > d.comments.length ? h("p", { class: "dim small" }, t("Les {0} avis les plus récents sont affichés.", d.comments.length)) : null,
    );
}

function aboutButton(c) {
    if (!c.revision) return null;
    const r = A.ctx.revisions.find((x) => x.id === c.revision.id);
    const label = t("Révision {0}", c.revision.revision);
    if (!r) return h("span", { class: "dim" }, label);
    return h("button", { type: "button", class: "linkish", title: t("Voir cette révision dans la comparaison"), onclick: () => A.ctx.select(String(r.id)) }, label);
}

function commentItem(c, top) {
    const author = named(c.author);
    const head = [h("strong", { translate: "no" }, author)];
    if (c.automatic) {
        head.push(" ", h("span", { class: "badge state-trial" }, t("Automatique")));
        head.push(" ", h("span", { class: "dim small", translate: "no" }, t("via la clé « {0} »", c.key?.name ?? "")));
    }
    head.push(h("span", { class: "dim small" }, " · " + when(c.created_at)));
    const about = aboutButton(c);
    if (about) head.push(h("span", { class: "dim small" }, " · " + t("sur") + " "), about);
    const replies = top && c.replies?.length ? h("ol", { class: "avis-replies" }, c.replies.map((r) => commentItem(r, false))) : null;
    let reply = null;
    if (top) {
        if (A.replyTo === c.id) reply = replyForm(c);
        else
            reply = h(
                "button",
                {
                    type: "button",
                    class: "button small ghost",
                    "data-reply": String(c.id),
                    onclick: () => {
                        A.replyTo = c.id;
                        A.replyDraft = "";
                        draw();
                        document.getElementById("reply-" + c.id)?.focus();
                    },
                },
                t("Répondre"),
            );
    }
    return h(
        "li",
        { class: "avis" + (c.automatic ? " automatic" : "") },
        h("p", { class: "avis-head" }, head),
        h("p", { class: "avis-text" }, c.text),
        shots(c.images ?? [], author),
        c.automatic ? h("p", { class: "dim small" }, t("Un avis ne publie ni ne refuse rien.")) : null,
        replies,
        reply,
    );
}

function replyForm(c) {
    const id = "reply-" + c.id;
    const area = h("textarea", { id, rows: "3", maxlength: String(A.data.max_text ?? 4000) });
    area.value = A.replyDraft;
    area.addEventListener("input", () => (A.replyDraft = area.value));
    const status = h("p", { class: "status-line", role: "status" });
    const send = h("button", { type: "submit", class: "button primary small" }, t("Répondre"));
    const cancel = h(
        "button",
        {
            type: "button",
            class: "button ghost small",
            onclick: () => {
                A.replyTo = null;
                draw();
                A.box.querySelector(`[data-reply="${c.id}"]`)?.focus();
            },
        },
        t("Annuler"),
    );
    const f = h(
        "form",
        { class: "avis-reply", novalidate: true },
        h("label", { for: id, class: "small" }, t("Ta réponse à {0}", named(c.author))),
        area,
        h("div", { class: "actions" }, send, cancel),
        status,
    );
    f.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        const text = area.value.trim();
        if (!text) {
            say(status, t("Écris ta réponse."), true);
            area.focus();
            return;
        }
        send.disabled = true;
        say(status, t("Envoi…"));
        try {
            await api("POST", "/assets/comments", { path: A.path, text, parent: c.id });
            A.replyTo = null;
            A.replyDraft = "";
            await reloadAvis();
            A?.box.querySelector(`[data-reply="${c.id}"]`)?.focus();
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return A.ctx.failed(e);
            send.disabled = false;
            say(status, errorText(e), true);
        }
    });
    return f;
}

function form() {
    const s = A;
    const area = h("textarea", { id: "avis-text", rows: "4", maxlength: String(s.data.max_text ?? 4000) });
    area.value = s.draft;
    area.addEventListener("input", () => (s.draft = area.value));
    const options = [h("option", { value: "" }, t("L'asset en général"))];
    for (const r of [...s.ctx.revisions].reverse()) if (r.id !== null) options.push(h("option", { value: String(r.id), selected: String(r.id) === s.revision }, s.ctx.revisionLabel(r)));
    const about = h("select", { id: "avis-revision" }, options);
    about.addEventListener("change", () => (s.revision = about.value));
    const status = h("p", { class: "status-line", role: "status" });
    const input = h("input", { type: "file", accept: "image/png,.png", multiple: true, class: "sr-only", id: "avis-files", tabindex: "-1" });
    s.attach = h("button", { type: "button", class: "button small", onclick: () => input.click() }, t("Joindre des captures (PNG)…"));
    input.addEventListener("change", () => {
        const files = [...(input.files ?? [])];
        input.value = "";
        addShots(files, status);
    });
    s.shotsBox = h("div", { class: "shots-box" });
    drawShots();
    const send = h("button", { type: "submit", class: "button primary", disabled: s.busy }, t("Envoyer l'avis"));
    const f = h(
        "form",
        { class: "avis-form", novalidate: true },
        h("label", { for: "avis-text" }, t("Ton avis")),
        area,
        h("div", { class: "pick" }, h("label", { for: "avis-revision" }, t("À propos de")), about),
        s.shotsBox,
        h("div", { class: "actions" }, s.attach, input, send),
        h("p", { class: "dim small" }, t("{0} captures au plus : PNG de 2 Mo et 3840 × 2160 pixels au plus. Un avis ne publie ni ne refuse rien.", MAX_IMAGES)),
        status,
    );
    f.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        const text = area.value.trim();
        if (!text) {
            say(status, t("Écris ton avis."), true);
            area.focus();
            return;
        }
        if (s.shots.some((x) => !x.id)) {
            say(status, s.shots.some((x) => x.error) ? t("Retire les captures refusées avant d'envoyer.") : t("Attends la fin de l'envoi des captures."), true);
            return;
        }
        s.busy = true;
        send.disabled = true;
        say(status, t("Envoi…"));
        try {
            const body = { path: s.path, text };
            if (s.revision) body.revision_id = Number(s.revision);
            if (s.shots.length) body.images = s.shots.map((x) => x.id);
            await api("POST", "/assets/comments", body);
            for (const x of s.shots) URL.revokeObjectURL(x.preview);
            Object.assign(s, { draft: "", shots: [], busy: false });
            await reloadAvis();
            const done = A?.box.querySelector(".avis-form .status-line");
            if (done) say(done, t("Avis envoyé."));
        } catch (e) {
            s.busy = false;
            if (e instanceof ApiError && e.sessionLost) return s.ctx.failed(e);
            send.disabled = false;
            say(status, errorText(e), true);
            // A screenshot gone (kept too long before sending): they are sent again, then the comment can go.
            if (e instanceof ApiError && e.code === "COMMENT_IMAGE_UNKNOWN") {
                for (const x of s.shots) Object.assign(x, { id: null, error: null });
                drawShots();
                uploadShots(s, [...s.shots]);
            }
        }
    });
    return f;
}

/** The screenshots chosen for the comment being written (redrawn alone: the text being typed keeps its focus). */
function drawShots() {
    const s = A;
    s.attach.disabled = s.shots.length >= MAX_IMAGES;
    if (!s.shots.length) return fill(s.shotsBox);
    fill(
        s.shotsBox,
        h(
            "ul",
            { class: "avis-shots pending" },
            s.shots.map((shot, i) =>
                h(
                    "li",
                    {},
                    h("span", { class: "shot checker" }, h("img", { src: shot.preview, alt: t("Capture {0}", i + 1) })),
                    h("span", { class: "dim small shot-state" + (shot.error ? " error" : "") }, shot.error ?? (shot.id ? t("Vérifiée") : t("Envoi…"))),
                    h(
                        "button",
                        {
                            type: "button",
                            class: "button small ghost",
                            "aria-label": t("Retirer la capture {0}", i + 1),
                            onclick: () => {
                                URL.revokeObjectURL(shot.preview);
                                s.shots = s.shots.filter((x) => x !== shot);
                                drawShots();
                                (s.shotsBox.querySelector("button") ?? s.attach).focus();
                            },
                        },
                        t("Retirer"),
                    ),
                ),
            ),
        ),
    );
}

/** Each file chosen: shown at once, sent to the server, which checks it and answers its id. */
async function addShots(files, status) {
    const s = A;
    const room = MAX_IMAGES - s.shots.length;
    if (files.length > room) say(status, t("{0} captures au plus par avis.", MAX_IMAGES), true);
    const added = files.slice(0, Math.max(0, room)).map((file) => ({ file, preview: URL.createObjectURL(file), id: null, error: null }));
    s.shots.push(...added);
    drawShots();
    await uploadShots(s, added);
}

async function uploadShots(s, list) {
    for (const shot of list) {
        if (shot.file.size > MAX_IMAGE_BYTES) shot.error = t("Capture trop lourde : plus de 2 Mo.");
        else
            try {
                shot.id = (await uploadCommentImage(shot.file)).image.id;
            } catch (e) {
                if (e instanceof ApiError && e.sessionLost) return s.ctx.failed(e);
                shot.error = errorText(e);
            }
        if (A !== s || !s.shotsBox.isConnected) return;
        drawShots();
    }
}

// ------------------------------------------------------------------ « Pour une IA d'images »

/**
 * The card of the sheet for an image AI, in `box`: what it holds (the grid of the animation named like the image,
 * else the first one, as the server draws it) and its download. ctx: {path, asset (of the manifest), anims (the
 * manifest's animations of this sheet), locked, failed(e)}.
 */
export function renderAiCard(box, ctx) {
    const st = state(ctx.path);
    const stem = (p) => p.slice(p.lastIndexOf("/") + 1).replace(/\.[^.]*$/, "").toLowerCase();
    const anims = [...ctx.anims].sort((a, b) => (a.path < b.path ? -1 : a.path > b.path ? 1 : 0));
    const main = anims.find((a) => stem(a.path) === stem(ctx.path)) ?? anims[0];
    const clips = anims.filter((a) => main && a.width === main.width && a.height === main.height).reduce((n, a) => n + (a.clips?.length ?? 0), 0);
    // 2.151: the sizes the server accepts for this file (none for a locked one: its sheet exists at ×1 only).
    const sizes = (Array.isArray(ctx.accepted) ? ctx.accepted : []).filter((x) => [1, 2, 4].includes(x.scale) && x.width > 0 && x.height > 0);
    if (!sizes.some((x) => x.scale === st.aiScale)) st.aiScale = 1;
    const k = st.aiScale;
    const what =
        main && main.width > 0 && main.height > 0
            ? clips === 1
                ? t("Le gabarit PNG (grille de {0} × {1}, point d'ancrage, ligne du sol), les couleurs de l'original et la liste de l'animation, à joindre à ton prompt.", main.width * k, main.height * k)
                : t("Le gabarit PNG (grille de {0} × {1}, point d'ancrage, ligne du sol), les couleurs de l'original et la liste des {2} animations, à joindre à ton prompt.", main.width * k, main.height * k, clips)
            : t("Le gabarit PNG (le contour de l'image), les couleurs de l'original et les règles à suivre, à joindre à ton prompt.");
    const status = h("p", { class: "status-line", role: "status" });
    const button = h("button", { type: "button", class: "button" }, t("Télécharger la fiche (.zip)"));
    button.addEventListener("click", async () => {
        button.disabled = true;
        say(status, t("Préparation de la fiche…"));
        try {
            await download(templateUrl(ctx.path, k), stem(ctx.path) + (k > 1 ? `-fiche-x${k}.zip` : "-fiche.zip"));
            say(status, t("Fiche téléchargée : fiche.md (et fiche.en.md) explique tout, avec un prompt prêt à coller."));
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.failed(e);
            say(status, errorText(e), true);
        } finally {
            button.disabled = false;
        }
    });
    let choice = null;
    if (sizes.length > 1) {
        const chips = sizes.map((x) =>
            h(
                "button",
                {
                    type: "button",
                    class: "chip small",
                    "aria-pressed": x.scale === k ? "true" : "false",
                    "data-scale": String(x.scale),
                    onclick: () => {
                        st.aiScale = x.scale;
                        renderAiCard(box, ctx);
                        box.querySelector(`[data-scale="${x.scale}"]`)?.focus();
                    },
                },
                `×${x.scale} · ${num(x.width)} × ${num(x.height)}`,
            ),
        );
        choice = [
            h("p", { class: "dim small", id: "ai-size-label" }, t("Taille de la fiche (les pixels de gabarit.png et de original.png) :")),
            h("div", { class: "chips", role: "group", "aria-labelledby": "ai-size-label" }, chips),
            k > 1 ? h("p", { class: "dim small" }, t("×{0} : la même grille à l'échelle, pour une image plus détaillée ; le jeu la dessine à la taille de l'original.", k)) : null,
        ];
    }
    fill(
        box,
        h("h2", { id: "ai-title" }, t("Pour une IA d'images")),
        h("p", {}, what),
        choice,
        ctx.locked ? h("p", { class: "warn small" }, t("Fichier verrouillé : la fiche sert de référence, le fichier ne peut pas être remplacé.")) : null,
        h("div", { class: "actions" }, button),
        status,
    );
}
