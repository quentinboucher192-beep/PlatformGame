// Site de gestion of COSMIC PLATFORMER (docs/online/SITE.md): the login with the link made in the game, the
// header (environment, account, language, Déconnexion), the sections (Assets, Journal, État du serveur, since
// 2.150 Clés API et outil, since 2.165 Événements, then Éditeur) by the address's hash (#/assets, #/journal, #/status, #/keys, #/events).

import { ApiError, api, errorText, writing } from "./api.js";
import { h, fill } from "./dom.js";
import { initI18n, switchLanguage, t, translatePage, language, N_ } from "./i18n.js";
import { renderAssets } from "./assets.js";
import { atelierOpen } from "./atelier.js";
import { bulkBusy } from "./bulk.js";
import { editorBusy, renderEditor } from "./editor.js";
import { renderEvents } from "./events.js";
import { renderConfig } from "./config.js";
import { renderJournal } from "./journal.js";
import { renderKeys } from "./keys.js";
import { renderStatus } from "./status.js";

const main = document.getElementById("main");
const SECTIONS = { assets: renderAssets, journal: renderJournal, status: renderStatus, keys: renderKeys, events: renderEvents, editor: renderEditor, config: renderConfig };
const ENVIRONMENTS = { production: N_("Production"), staging: N_("Préproduction"), development: N_("Développement") };
let me = null;
let current = null;

/** The page when there is no session: how to get one (and what went wrong, if anything). */
function showLogin(problem) {
    me = null;
    document.getElementById("nav").hidden = true;
    document.getElementById("account").hidden = true;
    document.getElementById("logout").hidden = true;
    document.getElementById("env").hidden = true;
    fill(
        main,
        h(
            "section",
            { class: "login card" },
            h("h1", {}, t("Connexion au site de gestion")),
            problem ? h("p", { class: "error", role: "alert" }, problem) : null,
            h("p", {}, h("a", { href: "./" }, t("Connectez-vous sur le site avec un compte administrateur")), " ", t("puis revenez ici par « Administration »."),),
            h("p", { class: "dim" }, t("Ou ouvrez le jeu : ADMINISTRATION › Assets › Ouvrir le site de gestion (un lien personnel, valable 5 minutes et une seule fois).")),
        ),
    );
    main.focus();
}

/** Called by a section when the server says the session is gone. */
export function sessionLost(e) {
    showLogin(errorText(e));
}

function header() {
    const env = document.getElementById("env");
    const name = me.environment in ENVIRONMENTS ? t(ENVIRONMENTS[me.environment]) : me.environment;
    env.textContent = name;
    env.className = "pill env env-" + (me.environment in ENVIRONMENTS ? me.environment : "other");
    env.hidden = false;
    const account = document.getElementById("account");
    fill(account, h("span", { class: "account-name", translate: "no" }, me.player.username), h("span", { class: "dim" }, "· " + t("Admin")));
    account.hidden = false;
    document.getElementById("logout").hidden = false;
    document.getElementById("nav").hidden = false;
}

function sectionOf(hash) {
    const m = /^#\/(assets|journal|status|keys|events|editor|config)(?:\?|$)/.exec(hash);
    return m ? m[1] : "assets";
}

async function route() {
    if (!me) return;
    const section = sectionOf(location.hash);
    for (const a of document.querySelectorAll("#nav a")) {
        if (a.dataset.section === section) a.setAttribute("aria-current", "page");
        else a.removeAttribute("aria-current");
    }
    // The same section with another state (a folder, an asset) is the section's own business.
    if (current === section && section === "assets") return;
    current = section;
    try {
        await SECTIONS[section](main, { me, sessionLost });
    } catch (e) {
        if (e instanceof ApiError && e.sessionLost) sessionLost(e);
        else fill(main, h("p", { class: "error", role: "alert" }, errorText(e)));
    }
}

async function logout() {
    try {
        await api("POST", "/logout");
    } catch {
        // The cookie is cleared by the answer; if the server cannot be reached, the session ends in 8 hours.
    }
    current = null;
    showLogin(t("Déconnecté."));
}

async function start() {
    await initI18n();
    translatePage();
    document.title = t("COSMIC PLATFORMER · Gestion");
    const langButton = document.getElementById("lang");
    langButton.textContent = language() === "fr" ? "EN" : "FR";
    langButton.lang = language() === "fr" ? "en" : "fr";
    langButton.setAttribute("aria-label", language() === "fr" ? "English" : "Français");
    langButton.addEventListener("click", switchLanguage);
    document.getElementById("logout").addEventListener("click", logout);

    // The link of the game: #login=<token>, removed from the address at once (never in the history).
    const m = /^#login=([A-Za-z0-9_-]{20,100})$/.exec(location.hash);
    try {
        if (m) {
            history.replaceState(null, "", location.pathname + location.search + "#/assets");
            fill(main, h("p", { class: "dim" }, t("Connexion…")));
            me = await api("POST", "/session", { token: m[1] });
        } else {
            try {
                me = await api("GET", "/me");
            } catch (e) {
                // 2.180, one site: without the administration's session, the site's own login opens it (an
                // administrator's account only; any other gets the login screen).
                if (!(e instanceof ApiError && e.sessionLost)) throw e;
                me = await api("POST", "/session/web", {});
            }
        }
    } catch (e) {
        showLogin(m || !(e instanceof ApiError && e.sessionLost) ? errorText(e) : null);
        return;
    }
    header();
    window.addEventListener("hashchange", route);
    await route();
}

// ------------------------------------------------------------------ a new version of the site
// Each deploy writes its version into index.html and version.json (scripts/site-i18n.mjs): an open page sees a new one
// by itself and reloads as soon as nothing would be lost, so nobody needs Ctrl+F5; until then a banner says so.
const VERSION = document.querySelector('meta[name="site-version"]')?.content ?? "dev";
const VERSION_POLL_MS = 60_000;
const IDLE_MS = 20_000; // not under the hands of someone using the page
let lastUse = Date.now();
let updateBar = null;

/** Nothing would be lost: no drawing, import or sending going on, no key shown once, no question, nothing typed. */
function canReload() {
    if (!document.hidden && Date.now() - lastUse < IDLE_MS) return false;
    if (atelierOpen() || bulkBusy() || editorBusy() || writing() || document.querySelector("dialog[open], .key-value")) return false;
    for (const el of document.querySelectorAll("textarea, input")) {
        if (el.type === "file" ? el.files?.length : el.tagName === "TEXTAREA" ? el.value.trim() : el.type === "text" && !el.readOnly && el.value !== el.defaultValue) return false;
    }
    return true;
}

async function checkVersion() {
    if (VERSION === "dev") return; // server/site/ served as it is (tests): no version
    try {
        const res = await fetch("version.json", { cache: "no-cache" });
        if (!res.ok || (await res.json()).version === VERSION) return;
    } catch {
        return; // The next check tries again.
    }
    if (canReload()) location.reload();
    else if (!updateBar) {
        updateBar = h(
            "section",
            { class: "card warn-card update-bar", role: "status" },
            h("p", {}, t("Le site a été mis à jour : la page se rechargera d'elle-même dès que rien de ce qui est en cours ne risque d'être perdu.")),
            h("button", { type: "button", class: "button primary", onclick: () => location.reload() }, t("Recharger maintenant")),
        );
        document.querySelector(".layout").before(updateBar);
    }
}

for (const ev of ["pointerdown", "keydown", "wheel"]) window.addEventListener(ev, () => (lastUse = Date.now()), { passive: true, capture: true });
document.addEventListener("visibilitychange", checkVersion);
setInterval(checkVersion, VERSION_POLL_MS);

start();
