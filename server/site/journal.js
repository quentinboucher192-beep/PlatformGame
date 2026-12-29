// Journal: the administration's own actions (GET /site/journal, the same entries as ADMINISTRATION › Journal),
// newest first, filtered by kind, 50 per page. Kept 6 months, without IP address or e-mail.

import { ApiError, api, errorText } from "./api.js";
import { fill, h } from "./dom.js";
import { N_, t, tn, when } from "./i18n.js";

const PAGE = 50;

/** The filters (the server's kinds), in the order of the game's chips. */
const KINDS = [
    ["all", N_("Toutes les actions")],
    ["role", N_("Rôles")],
    ["challenge", N_("Défis")],
    ["campaign", N_("Campagne")],
    ["creation", N_("Créations")],
    ["enemy", N_("Ennemis")],
    ["account", N_("Comptes")],
    ["clan", N_("Clans")],
    ["coop", N_("Coop")],
    ["raid", N_("Raids")],
    ["gift", N_("Cadeaux")],
    ["tas", N_("TAS")],
    ["moderation", N_("Modération")],
    ["backup", N_("Sauvegardes")],
    ["site", N_("Site de gestion")],
    ["asset", N_("Textures")],
    ["key", N_("Clés API")],
    ["event", N_("Événements")],
    ["refused", N_("Refus")],
];

/** Each action: its chip, and what the administrator did ({0}: the account it concerns, when there is one). */
const ACTIONS = {
    admin_role_granted: [N_("Rôle"), N_("a donné le rôle admin à {0}")],
    admin_role_revoked: [N_("Rôle"), N_("a retiré le rôle admin à {0}")],
    admin_challenge_set: [N_("Défi"), N_("a choisi un défi du calendrier")],
    admin_challenge_reset: [N_("Défi"), N_("a remis un défi au tirage")],
    admin_challenge_rewards: [N_("Défi"), N_("a fixé les récompenses d'un défi")],
    admin_title_created: [N_("Défi"), N_("a créé un titre")],
    admin_refused: [N_("Refus"), N_("action refusée par le serveur")],
    backup_refused: [N_("Refus"), N_("action sur les sauvegardes refusée")],
    admin_campaign_published: [N_("Campagne"), N_("a publié une révision d'un niveau de la campagne")],
    admin_campaign_reverted: [N_("Campagne"), N_("a remis en ligne une révision d'un niveau de la campagne")],
    admin_campaign_medals: [N_("Campagne"), N_("a changé les temps des médailles d'un niveau de la campagne")],
    admin_campaign_unlocks: [N_("Campagne"), N_("a changé les reliques qui débloquent la campagne (Config)")],
    admin_outremonde_prices: [N_("Campagne"), N_("a changé les prix des boutiques de l'Outremonde (Config)")],
    admin_outremonde_forces: [N_("Campagne"), N_("a changé la force des créatures de l'Outremonde selon la distance (Config)")],
    admin_outremonde_formes: [N_("Campagne"), N_("a changé les réglages des formes de Nova dans l'Outremonde (Config)")],
    admin_outremonde_creatures: [N_("Campagne"), N_("a changé une créature de l'Outremonde selon la distance : PV, coups ou attaques (Config)")],
    admin_outremonde_comment: [N_("Campagne"), N_("a commenté une salle de l'Outremonde depuis le jeu (mode admin)")],
    admin_creation_created: [N_("Création"), N_("a créé une création")],
    admin_creation_updated: [N_("Création"), N_("a modifié une création")],
    admin_creation_archived: [N_("Création"), N_("a archivé une création")],
    admin_creation_restored: [N_("Création"), N_("a restauré une création")],
    admin_creation_image: [N_("Création"), N_("a envoyé l'image d'une création")],
    admin_enemy_published: [N_("Ennemi"), N_("a publié une révision d'une entité")],
    admin_enemy_created: [N_("Ennemi"), N_("a créé une entité en ligne")],
    admin_enemy_deleted: [N_("Ennemi"), N_("a supprimé une entité")],
    admin_device_unbound: [N_("Compte"), N_("a délié {0} de son ordinateur")],
    admin_device_bound: [N_("Compte"), N_("a lié {0} à un nouvel ordinateur")],
    admin_account_migrated: [N_("Compte"), N_("a migré les données d'un compte")],
    account_migrated: [N_("Compte"), N_("a récupéré les données d'un compte avec un code de migration")],
    admin_player_levels_viewed: [N_("Compte"), N_("a consulté les derniers niveaux joués de {0}")],
    admin_replay_viewed: [N_("Compte"), N_("a regardé un replay de {0}")],
    admin_profile_viewed: [N_("Compte"), N_("a consulté le profil de {0}")],
    admin_clan_renamed: [N_("Clan"), N_("a renommé un clan")],
    admin_clan_dissolved: [N_("Clan"), N_("a dissous un clan")],
    admin_raid_created: [N_("Raid"), N_("a créé le brouillon d'un événement mondial")],
    admin_raid_updated: [N_("Raid"), N_("a modifié un événement mondial")],
    admin_raid_published: [N_("Raid"), N_("a publié un événement mondial")],
    admin_raid_cancelled: [N_("Raid"), N_("a annulé un événement mondial")],
    admin_raid_deleted: [N_("Raid"), N_("a supprimé un événement mondial")],
    admin_raid_suspended: [N_("Raid"), N_("a suspendu un événement mondial")],
    admin_raid_resumed: [N_("Raid"), N_("a repris un événement mondial")],
    admin_raid_map_validated: [N_("Raid"), N_("a vérifié la carte d'un événement mondial")],
    admin_raid_catchup: [N_("Raid"), N_("a ouvert une session de rattrapage")],
    admin_raid_review_hidden: [N_("Raid"), N_("a masqué le commentaire d'un joueur sur un événement mondial")],
    admin_raid_review_restored: [N_("Raid"), N_("a rétabli le commentaire d'un joueur sur un événement mondial")],
    admin_gift_sent: [N_("Cadeau"), N_("a envoyé des cadeaux")],
    admin_gift_cancelled: [N_("Cadeau"), N_("a retiré les cadeaux non ouverts d'un envoi")],
    admin_tas_published: [N_("TAS"), N_("a publié une course de la machine")],
    admin_coop_level_changed: [N_("Coop"), N_("a changé le niveau du salon de {0}")],
    admin_comment_restored: [N_("Modération"), N_("a rétabli un commentaire signalé")],
    admin_comment_removed: [N_("Modération"), N_("a supprimé un commentaire signalé")],
    admin_record_verified: [N_("Modération"), N_("a validé un record")],
    admin_record_rejected: [N_("Modération"), N_("a rejeté un record")],
    backup_created: [N_("Sauvegarde"), N_("a fait une sauvegarde")],
    backup_failed: [N_("Sauvegarde"), N_("sauvegarde échouée")],
    backup_downloaded: [N_("Sauvegarde"), N_("a téléchargé une sauvegarde")],
    backup_import_created: [N_("Sauvegarde"), N_("a commencé l'envoi d'une sauvegarde à importer")],
    backup_import_checked: [N_("Sauvegarde"), N_("a vérifié une sauvegarde à importer")],
    backup_import_started: [N_("Sauvegarde"), N_("a lancé l'import d'une sauvegarde")],
    backup_import_finished: [N_("Sauvegarde"), N_("import d'une sauvegarde terminé")],
    backup_import_failed: [N_("Sauvegarde"), N_("import d'une sauvegarde échoué")],
    backup_import_abandoned: [N_("Sauvegarde"), N_("a abandonné l'import d'une sauvegarde")],
    admin_site_link: [N_("Site"), N_("a demandé un lien de connexion au site de gestion")],
    site_login: [N_("Site"), N_("Connexion au site de gestion")],
    admin_asset_uploaded: [N_("Texture"), N_("a importé une nouvelle version d'une texture")],
    admin_asset_trial: [N_("Texture"), N_("essaie une révision d'une texture dans son jeu")],
    admin_asset_trial_ended: [N_("Texture"), N_("a arrêté l'essai d'une texture dans son jeu")],
    admin_asset_published: [N_("Texture"), N_("a publié une révision d'une texture pour tous les joueurs")],
    admin_asset_rejected: [N_("Texture"), N_("a refusé une révision d'une texture")],
    admin_asset_restored: [N_("Texture"), N_("a remis l'original d'une texture")],
    admin_asset_commented: [N_("Texture"), N_("a donné un avis sur une texture")],
    admin_key_created: [N_("Clé API"), N_("a créé une clé API")],
    admin_key_revoked: [N_("Clé API"), N_("a révoqué une clé API")],
    admin_key_refused: [N_("Clé API"), N_("utilisation d'une clé API refusée")],
    admin_event_created: [N_("Événement"), N_("a programmé un événement")],
    admin_event_updated: [N_("Événement"), N_("a modifié un événement")],
    admin_event_stopped: [N_("Événement"), N_("a arrêté un événement avant sa fin")],
    admin_event_deleted: [N_("Événement"), N_("a supprimé un événement à venir")],
};

/** Why a key was refused (apiKeys.ts RefusalReason). */
const KEY_REFUSALS = {
    right: N_("droit « {0} » absent de la clé"),
    expired: N_("clé expirée"),
    revoked: N_("clé révoquée"),
    role: N_("le compte n'est plus administrateur"),
};
const RIGHT_NAMES = { read: N_("Lire"), comment: N_("Commenter"), propose: N_("Proposer"), publish: N_("Publier") };

/** The key an entry is about or came through: its name and its last 4 characters, never the key. */
function keyText(k) {
    return `« ${k.name} » (cpk_••••${k.last4 ?? "????"})`;
}

/** The name the entry is about (a level, an entity, a creation, a clan, an event, a title…), shown as written. */
function subjectOf(e) {
    // 2.150: a comment under a texture (its path and an excerpt), a key (created, revoked, refused).
    if (e.asset_comment && e.asset?.path)
        return [e.asset.path, e.asset.revision > 0 ? t("révision {0}", e.asset.revision) : null, `« ${e.asset_comment.excerpt} »`].filter(Boolean).join(" · ");
    if (e.key && e.action.startsWith("admin_key_")) return [keyText(e.key), e.key.rights?.length ? e.key.rights.map((r) => t(RIGHT_NAMES[r] ?? r)).join(" · ") : null].filter(Boolean).join(" · ");
    const c = e.campaign;
    if (c) return [tn(c.level_name ?? c.level_id), c.version ? t("révision {0}", c.version) : null].filter(Boolean).join(" · ");
    if (e.enemy) return [tn(e.enemy.enemy_name ?? e.enemy.enemy_id), e.enemy.revision ? t("révision {0}", e.enemy.revision) : null].filter(Boolean).join(" · ");
    // 2.151: a revision at ×2 or ×4 of the original says so.
    if (e.asset?.path)
        return [e.asset.path, e.asset.revision > 0 ? t("révision {0}", e.asset.revision) : t("original"), e.asset.scale === 2 || e.asset.scale === 4 ? t("×{0} de l'original", e.asset.scale) : null]
            .filter(Boolean)
            .join(" · ");
    if (e.creation?.name) return e.creation.name;
    if (e.live_event) return e.live_event.title ?? "";
    if (e.clan) return e.clan.tag ? `[${e.clan.tag}] ${e.clan.name ?? ""}`.trim() : (e.clan.name ?? "");
    if (e.raid) return tn(e.raid.name ?? "");
    if (e.title?.text) return e.title.text;
    if (e.moderation?.record) return tn(e.moderation.record.level_name ?? e.moderation.record.level_id ?? "");
    if (e.moderation?.comment) return e.moderation.comment.excerpt ?? "";
    if (e.challenge?.level && typeof e.challenge.level === "object") return tn(e.challenge.level.title ?? e.challenge.level.name ?? "");
    if (e.migration) return [e.migration.from?.username, e.migration.to?.username].filter(Boolean).join(" → ");
    if (e.level_title) return tn(e.level_title);
    return e.backup_id ?? e.import_id ?? "";
}

function rowOf(e) {
    const known = ACTIONS[e.action];
    const target = e.target?.username ?? e.target?.id ?? "";
    const text = known ? t(known[1], target) : e.action;
    const subject = subjectOf(e);
    const actor = e.actor ? (e.actor.username ?? t("compte supprimé")) : t("Système");
    const extra = [];
    if (e.action === "admin_key_refused" && KEY_REFUSALS[e.reason]) extra.push(t(KEY_REFUSALS[e.reason], t(RIGHT_NAMES[e.key?.right] ?? e.key?.right ?? "")));
    else if (e.reason) extra.push(t("motif : {0}", e.reason));
    // An action made through an API key (a script, the tool, a scheduled task): which key.
    if (e.key && !e.action.startsWith("admin_key_")) extra.push(t("via la clé {0}", keyText(e.key)));
    if (e.count > 1) extra.push(t("{0} fois", e.count));
    return h(
        "tr",
        {},
        h("td", { class: "when" }, when(e.at)),
        h("td", { class: "who", translate: "no" }, actor),
        h(
            "td",
            { class: "what" },
            h("span", { class: "pill kind" }, known ? t(known[0]) : t("Autre")),
            " ",
            text,
            subject ? h("span", { class: "subject", translate: "no" }, " · " + subject) : null,
            extra.length ? h("span", { class: "dim" }, " · " + extra.join(" · ")) : null,
        ),
    );
}

export async function renderJournal(main, ctx) {
    let kind = "all";
    let offset = 0;
    const select = h(
        "select",
        { id: "journal-kind" },
        KINDS.map(([k, label]) => h("option", { value: k }, t(label))),
    );
    const body = h("div", { class: "journal-body" });
    const pager = h("div", { class: "pager" });
    const status = h("p", { class: "status-line dim", role: "status" });
    fill(
        main,
        h(
            "section",
            { class: "journal" },
            h("h1", {}, t("Journal")),
            h("p", { class: "dim" }, t("Gardé 6 mois · ni adresse IP ni e-mail")),
            h("div", { class: "toolbar" }, h("label", { for: "journal-kind" }, t("Type d'action")), select),
            status,
            body,
            pager,
        ),
    );
    const load = async () => {
        status.textContent = t("Chargement…");
        const data = await api("GET", `/journal?kind=${encodeURIComponent(kind)}&limit=${PAGE}&offset=${offset}`);
        status.textContent = "";
        if (!data.entries.length) fill(body, h("p", { class: "dim empty" }, t("Rien d'inscrit pour ces filtres.")));
        else
            fill(
                body,
                h(
                    "div",
                    { class: "table-wrap" },
                    h(
                        "table",
                        { class: "log" },
                        h("thead", {}, h("tr", {}, h("th", { scope: "col" }, t("Quand")), h("th", { scope: "col" }, t("Admin")), h("th", { scope: "col" }, t("Action")))),
                        h("tbody", {}, data.entries.map(rowOf)),
                    ),
                ),
            );
        const page = Math.floor(offset / PAGE) + 1;
        fill(
            pager,
            h("button", { type: "button", class: "button", disabled: offset === 0, onclick: () => go(Math.max(0, offset - PAGE)) }, t("Précédent")),
            h("span", { class: "dim" }, t("Page {0}", page)),
            h("button", { type: "button", class: "button", disabled: !data.has_more, onclick: () => go(offset + PAGE) }, t("Suivant")),
        );
    };
    const guarded = async (fn) => {
        try {
            status.classList.remove("error");
            await fn();
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) ctx.sessionLost(e);
            else {
                status.textContent = errorText(e);
                status.classList.add("error");
            }
        }
    };
    const go = (o) =>
        guarded(async () => {
            offset = o;
            await load();
            main.scrollIntoView({ block: "start" });
        });
    select.addEventListener("change", () =>
        guarded(async () => {
            kind = select.value;
            offset = 0;
            await load();
        }),
    );
    await load();
}
