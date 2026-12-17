// The Worker's API for the site (/api/v1/site/…): the session cookie goes by itself (HttpOnly, same origin);
// every request that changes something carries X-Cosmic-Site: 1 (and the browser's Origin), which the server
// requires. Errors come back as ApiError with the server's code.

import { t } from "./i18n.js";

const BASE = "/api/v1/site";

export class ApiError extends Error {
    constructor(status, code, message, details) {
        super(message || code);
        this.status = status;
        this.code = code;
        this.details = details;
    }
    /** The session is gone (no cookie, expired, or the account no longer an administrator). */
    get sessionLost() {
        return this.status === 401 || (this.status === 404 && this.code === "NOT_FOUND");
    }
}

let writes = 0;
/** A change on its way to the server: app.js does not reload the page then (a new version of the site). */
export const writing = () => writes > 0;
async function counted(url, init) {
    if (init.method === "GET") return fetch(url, init);
    writes++;
    try {
        return await fetch(url, init);
    } finally {
        writes--;
    }
}

/** Calls `method path` (relative to /api/v1/site) with an optional JSON body; the envelope's data. */
export async function api(method, path, body) {
    const headers = { accept: "application/json" };
    if (method !== "GET") headers["x-cosmic-site"] = "1";
    if (body !== undefined) headers["content-type"] = "application/json";
    let res;
    try {
        res = await counted(BASE + path, {
            method,
            headers,
            body: body === undefined ? undefined : JSON.stringify(body),
            credentials: "same-origin",
            cache: "no-cache",
        });
    } catch {
        throw new ApiError(0, "NETWORK", "");
    }
    let data = null;
    try {
        data = await res.json();
    } catch {
        // Not JSON: said by the code below.
    }
    if (!res.ok || !data || data.ok !== true) {
        const err = data && data.error ? data.error : {};
        throw new ApiError(res.status, err.code || `HTTP_${res.status}`, err.message || "", err.details);
    }
    return data.data;
}

/**
 * 2.149: sends a PNG to replace the texture `path` (POST /assets/upload, the file as the body). The server answers
 * {revision, checks}; a file refused comes back as ApiError ASSET_CHECKS_FAILED with details.checks.
 */
export function uploadPng(path, file) {
    return sendPng(`${BASE}/assets/upload?path=${encodeURIComponent(path)}`, file);
}

/**
 * 2.150: sends a screenshot for a comment (POST /assets/comment-images, the PNG as the body): {image: {id, …}}; a
 * file refused comes back as ApiError COMMENT_IMAGE_REFUSED with details.checks.
 */
export function uploadCommentImage(file) {
    return sendPng(`${BASE}/assets/comment-images`, file);
}

/** A file downloaded through fetch (its errors said by ApiError), then saved under `name` by the browser. */
export async function download(url, name) {
    let res;
    try {
        res = await fetch(url, { credentials: "same-origin", cache: "no-cache" });
    } catch {
        throw new ApiError(0, "NETWORK", "");
    }
    if (!res.ok) {
        let err = {};
        try {
            err = (await res.json()).error ?? {};
        } catch {
            // Not JSON: said by the code below.
        }
        throw new ApiError(res.status, err.code || `HTTP_${res.status}`, err.message || "", err.details);
    }
    const blob = await res.blob();
    const href = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = href;
    a.download = name;
    document.body.append(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(href), 60000);
}

async function sendPng(url, file) {
    let res;
    try {
        res = await counted(url, {
            method: "POST",
            headers: { accept: "application/json", "content-type": "image/png", "x-cosmic-site": "1" },
            body: file,
            credentials: "same-origin",
            cache: "no-cache",
        });
    } catch {
        throw new ApiError(0, "NETWORK", "");
    }
    let data = null;
    try {
        data = await res.json();
    } catch {
        // Not JSON: said below.
    }
    if (!res.ok || !data || data.ok !== true) {
        const err = data && data.error ? data.error : {};
        throw new ApiError(res.status, err.code || `HTTP_${res.status}`, err.message || "", err.details);
    }
    return data.data;
}

const q = encodeURIComponent;
export const fileUrl = (path, download = false) => `${BASE}/assets/file?path=${q(path)}${download ? "&download=1" : ""}`;
/** The PNG of a revision (its hash in the address: the browser may keep it). */
export const revisionFileUrl = (id, sha, download = false) => `${BASE}/assets/revision/file?id=${q(id)}&v=${q(sha ?? "")}${download ? "&download=1" : ""}`;
export const thumbUrl = (path, packSha) => `${BASE}/assets/thumb?path=${q(path)}&v=${q(packSha)}`;
export const zipUrl = (folder) => `${BASE}/assets/zip?folder=${q(folder)}`;
/** 2.150: the sheet (.zip) of a texture for an image AI (2.151: at ×2 or ×4); a screenshot of a comment; the tool. */
export const templateUrl = (path, scale = 1) => `${BASE}/assets/template?path=${q(path)}${scale === 2 || scale === 4 ? `&scale=${scale}` : ""}`;
export const commentImageUrl = (id) => `${BASE}/assets/comment-images/file?id=${q(id)}`;
export const toolUrl = () => `${BASE}/tools/cosmic-assets.exe`;

/** What to tell of an error, in the language in use. */
export function errorText(e) {
    if (!(e instanceof ApiError)) return t("Erreur inattendue du site.");
    switch (e.code) {
        case "NETWORK":
            return t("Serveur injoignable : rien n'a pu être lu.");
        case "LINK_INVALID":
            return t("Ce lien de connexion n'est pas valable.");
        case "LINK_USED":
            return t("Ce lien de connexion a déjà servi.");
        case "LINK_EXPIRED":
            return t("Ce lien de connexion a expiré (il ne vaut que 5 minutes).");
        case "SITE_SESSION_REQUIRED":
        case "SITE_SESSION_EXPIRED":
        case "NOT_FOUND":
            return t("Session terminée : ouvre un nouveau lien depuis le jeu.");
        case "CSRF_REJECTED":
            return t("Requête refusée : elle ne vient pas du site de gestion.");
        case "RATE_LIMITED":
            return t("Trop de requêtes : réessaie dans un instant.");
        case "ASSET_PACK_UNAVAILABLE":
            return t("Le paquet d'assets ne peut pas être lu pour l'instant.");
        case "NO_ASSET_PACK":
            return t("Aucun paquet d'assets n'est encore publié.");
        case "ASSET_NOT_FOUND":
            return t("Cet asset n'est plus dans le paquet d'assets actuel.");
        case "FAVORITES_FULL":
            return t("Déjà {0} favoris : retires-en avant d'en ajouter.", e.details?.max ?? 1000);
        case "SERVICE_UNAVAILABLE":
            return t("Service temporairement indisponible.");
        case "ASSET_CHECKS_FAILED":
            return t("Fichier refusé par les vérifications du serveur : rien n'a été enregistré.");
        case "UNSUPPORTED_MEDIA_TYPE":
            return t("Le fichier doit être une image PNG.");
        case "REVISION_NOT_FOUND":
            return t("Cette révision n'existe plus.");
        case "REVISION_LIVE":
            return t("Cette révision est déjà en ligne pour tous les joueurs.");
        case "REVISION_REJECTED":
            return t("Une révision refusée n'est jamais servie au jeu.");
        case "REVISION_NOT_PENDING":
            return t("Seule une proposition en attente peut être refusée.");
        case "REVISION_CHANGED":
            return t("Cette révision vient de changer : la fiche est rechargée.");
        case "NO_TRIAL":
            return t("Tu n'essaies pas cette révision.");
        case "ALREADY_ORIGINAL":
            return t("Cet asset montre déjà l'original dans tous les jeux.");
        case "ORIGINAL_CHANGED":
            return t("L'original a changé dans le paquet actuel (nouvelle version du jeu) : importe une nouvelle version faite sur l'original actuel.");
        case "ASSET_NOT_IN_PACK":
            return t("Cet asset n'est plus dans le paquet d'assets actuel.");
        case "ASSET_LOCKED":
            return t("Fichier verrouillé : le jeu s'en sert comme donnée (simulation, replays ou table), il ne peut pas être remplacé.");
        case "ASSET_NOT_IMAGE":
            return t("Seules les images PNG peuvent être remplacées.");
        case "OVERRIDE_UNAVAILABLE":
            return t("Ce fichier est introuvable sur le serveur.");
        case "API_KEYS_FULL":
            return t("Déjà {0} clés actives : révoques-en une avant d'en créer une autre.", e.details?.max ?? 20);
        case "API_KEY_RIGHT_NOT_ALLOWED":
            return t("Ton rôle d'administrateur ne permet pas ce droit : une clé ne fait jamais plus que son rôle.");
        case "API_KEY_NOT_FOUND":
            return t("Clé introuvable (déjà révoquée ?).");
        case "VALIDATION_ERROR":
            return t("Valeurs refusées par le serveur : vérifie le formulaire.");
        // 2.165 « Événements » (liveEvents.ts).
        case "EVENT_NOT_FOUND":
            return t("Cet événement n'existe plus.");
        case "EVENT_ENDED":
            return t("Cet événement est terminé : il ne se modifie plus.");
        case "EVENT_START_LOCKED":
            return t("Cet événement a déjà commencé : son début ne change plus.");
        case "EVENT_NOT_ACTIVE":
            return t("Seul un événement en cours peut être arrêté (un événement à venir se supprime).");
        case "EVENT_STARTED":
            return t("Cet événement a déjà commencé : il ne se supprime plus, il s'arrête.");
        case "EVENT_ALREADY_OVER":
            return t("La fin est déjà passée.");
        case "EVENT_ENDS_BEFORE_START":
            return t("La fin doit venir après le début.");
        case "EVENT_TOO_LONG":
            return t("Un événement dure {0} jours au plus.", e.details?.max_days ?? 31);
        case "EVENT_CHANGED":
            return t("Cet événement vient de changer : recharge la page.");
        case "EVENT_PLANET_UNKNOWN":
            return t("Une éclipse se fait sur une planète de la campagne.");
        case "EVENT_REWARD_REQUIRED":
            return t("Une comète rare offre un cosmétique : choisis-le.");
        case "EVENT_BOSS_NOT_IN_LEVEL":
            return t("Ce boss n'est pas combattu dans ce niveau de la campagne.");
        case "COMMENT_NOT_FOUND":
            return t("L'avis auquel tu réponds n'existe plus.");
        case "COMMENT_REPLY_DEPTH":
            return t("On répond à un avis, pas à une réponse : réponds à l'avis d'origine.");
        case "COMMENT_IMAGE_UNKNOWN":
            return t("Une capture n'est plus disponible : renvoie-la.");
        case "COMMENT_IMAGE_REFUSED":
            return t("Capture refusée : il faut une image PNG de 2 Mo et 3840 × 2160 pixels au plus.");
        case "PAYLOAD_TOO_LARGE":
            return t("Fichier trop lourd.");
        case "ASSET_TOO_LARGE":
            return t("Cette image est trop grande pour une fiche.");
        case "TOOL_NOT_PUBLISHED":
            return e.details?.version
                ? t("cosmic-assets.exe n'est pas encore en ligne pour la version {0} : il arrive avec la publication de cette version.", e.details.version)
                : t("Aucune version du jeu n'est encore publiée : cosmic-assets.exe arrive avec la première.");
        default:
            return t("Refusé par le serveur ({0}).", e.code);
    }
}
