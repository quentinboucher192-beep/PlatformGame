#pragma once

// The texts of cosmic-assets (2.151): each one in French, then its English. The English of each French text is
// also in data/i18n/en.json (the game's dictionary, CLAUDE.md « Tout nouveau texte passe par la traduction »):
// tests/test_cosmic_assets.cpp checks that the two agree. The tool prints the English when the system's language
// is not French (or with --lang en).

namespace cosmic::assets_tool {

struct Text {
    const char* fr;
    const char* en;
};

// X(name, French, English)
#define COSMIC_ASSETS_TEXTS(X)                                                                                                   \
    /* --help */                                                                                                                 \
    X(kHelpTitle, "cosmic-assets {0} : l'outil en ligne de commande des assets de COSMIC PLATFORMER (site de gestion).",          \
      "cosmic-assets {0}: the command-line tool for the assets of COSMIC PLATFORMER (management site).")                         \
    X(kHelpUsage, "Utilisation : cosmic-assets <commande> [options]", "Usage: cosmic-assets <command> [options]")                \
    X(kHelpCommands, "Commandes :", "Commands:")                                                                                 \
    X(kHelpLogin, "Demande la clé API (sans l'afficher), la vérifie auprès du serveur et la garde sur cet ordinateur.",          \
      "Asks for the API key (without showing it), checks it with the server and keeps it on this computer.")                    \
    X(kHelpLogout, "Oublie la clé gardée sur cet ordinateur (pour qu'elle ne serve plus nulle part, révoque-la sur le site).",   \
      "Forgets the key kept on this computer (to stop it working anywhere, revoke it on the site).")                             \
    X(kHelpStatus, "Ce que permet la clé : son nom, ses droits, son expiration, son compte.",                                     \
      "What the key allows: its name, its rights, its expiry, its account.")                                                     \
    X(kHelpListSyntax, "list [\"<dossier>\"]", "list [\"<folder>\"]")                                                            \
    X(kHelpList, "Les sous-dossiers et les assets d'un dossier, nommé comme sur le site (« Personnages/Nova ») ou par son "       \
                 "identifiant ; sans dossier : la racine.",                                                                      \
      "The sub-folders and assets of a folder, named as on the site (\"Characters/Nova\") or by its id; without a folder: the "  \
      "root.")                                                                                                                   \
    X(kHelpGetSyntax, "get <chemin> [--out <fichier>] [--revision <n>] [--original] [--force]",                                  \
      "get <path> [--out <file>] [--revision <n>] [--original] [--force]")                                                       \
    X(kHelpGet, "Télécharge un asset : la révision publiée s'il y en a une, sinon l'original du paquet ; --original : "          \
                "l'original ; --revision <n> : la révision n. --force remplace un fichier existant.",                            \
      "Downloads an asset: the published revision when there is one, else the pack's original; --original: the original; "     \
      "--revision <n>: revision n. --force replaces an existing file.")                                                          \
    X(kHelpTemplateSyntax, "template <chemin> [--out <fichier.zip>] [--force]", "template <path> [--out <file.zip>] [--force]")  \
    X(kHelpTemplate, "Télécharge la fiche pour une IA d'images (.zip) : original.png, gabarit.png, la palette, fiche.md et "      \
                     "fiche.en.md.",                                                                                             \
      "Downloads the sheet for an image AI (.zip): original.png, gabarit.png (the template), the palette, fiche.md and "         \
      "fiche.en.md.")                                                                                                            \
    X(kHelpProposeSyntax, "propose <chemin> --file <png>", "propose <path> --file <png>")                                        \
    X(kHelpPropose, "Propose une nouvelle révision de la texture : le serveur la vérifie, puis elle reste « en attente » "      \
                    "jusqu'à ce qu'un administrateur la publie.",                                                                \
      "Proposes a new revision of the texture: the server checks it, then it stays \"pending\" until an administrator "         \
      "publishes it.")                                                                                                           \
    X(kHelpCommentSyntax, "comment <chemin> --text \"<texte>\" [--image <png>]… [--revision <n>] [--reply <n° d'avis>]",         \
      "comment <path> --text \"<text>\" [--image <png>]… [--revision <n>] [--reply <comment no.>]")                             \
    X(kHelpComment, "Donne un avis sous l'asset : {0} caractères et {1} captures PNG au plus ; --text - lit le texte sur "        \
                    "l'entrée standard. Un avis ne publie ni ne refuse rien.",                                                   \
      "Posts a comment under the asset: at most {0} characters and {1} PNG screenshots; --text - reads the text from "          \
      "standard input. A comment neither publishes nor rejects anything.")                                                       \
    X(kHelpCommentsSyntax, "comments <chemin>", "comments <path>")                                                               \
    X(kHelpComments, "Les avis d'un asset, les plus récents d'abord, avec leur numéro (pour --reply).",                          \
      "The comments on an asset, newest first, with their number (for --reply).")                                               \
    X(kHelpOptions, "Options :", "Options:")                                                                                     \
    X(kHelpServer, "--server <adresse>   Le serveur (par défaut : celui de la clé gardée, sinon {0}).",                          \
      "--server <address>   The server (default: the kept key's, else {0}).")                                                    \
    X(kHelpLang, "--lang fr|en         La langue des messages (par défaut : celle du système).",                                 \
      "--lang fr|en         The language of the messages (default: the system's).")                                              \
    X(kHelpHelp, "--help, --version    Cette aide ; la version de l'outil.", "--help, --version    This help; the tool's version.")    \
    X(kHelpKeyWindows, "La clé : chiffrée pour ton compte Windows (DPAPI) dans %APPDATA%\\CosmicPlatformer\\cosmic-assets.key.", \
      "The key: encrypted for your Windows account (DPAPI) in %APPDATA%\\CosmicPlatformer\\cosmic-assets.key.")                  \
    X(kHelpKeyPosix, "La clé : dans ~/.config/cosmic-platformer/cosmic-assets.key, protégée seulement par les droits du fichier " \
                     "(lisible par ton seul compte, 0600) : elle n'y est pas chiffrée.",                                         \
      "The key: in ~/.config/cosmic-platformer/cosmic-assets.key, protected only by the file's permissions (readable by your "  \
      "account only, 0600): it is not encrypted there.")                                                                         \
    X(kHelpKeyEnv, "La variable d'environnement COSMIC_ASSETS_KEY, si elle est définie, passe avant la clé gardée. La clé n'est " \
                   "jamais affichée ni envoyée à un autre serveur que le sien.",                                                 \
      "The COSMIC_ASSETS_KEY environment variable, when set, comes before the kept key. The key is never shown nor sent to "     \
      "a server other than its own.")                                                                                            \
    X(kHelpExit, "Codes de sortie : 0 réussi · 1 refusé par le serveur · 2 ligne de commande incorrecte · 3 clé absente ou "      \
                 "refusée · 4 serveur injoignable · 5 fichier local illisible ou impossible à écrire.",                          \
      "Exit codes: 0 success · 1 refused by the server · 2 wrong command line · 3 no key, or key refused · 4 server "           \
      "unreachable · 5 local file unreadable or unwritable.")                                                                    \
    X(kHelpMore, "Les clés se créent sur le site de gestion, page « Clés API et outil ». Plus de détails : "                      \
                 "docs/online/API_KEYS.md.",                                                                                     \
      "Keys are created on the management site, page \"API keys and tool\". More details: docs/online/API_KEYS.md.")            \
    /* command line */                                                                                                           \
    X(kErrNoCommand, "Aucune commande.", "No command.")                                                                          \
    X(kErrUnknownCommand, "Commande inconnue : {0}.", "Unknown command: {0}.")                                                   \
    X(kErrUnknownOption, "Option inconnue : {0}.", "Unknown option: {0}.")                                                      \
    X(kErrMissingValue, "L'option {0} attend une valeur.", "Option {0} expects a value.")                                        \
    X(kErrBadNumber, "L'option {0} attend un nombre entier positif.", "Option {0} expects a positive whole number.")             \
    X(kErrBadLang, "--lang attend fr ou en.", "--lang expects fr or en.")                                                        \
    X(kErrNeedPath, "La commande {0} attend le chemin de l'asset (ex. sprites/player/nova.png).",                                \
      "The {0} command expects the asset's path (e.g. sprites/player/nova.png).")                                                \
    X(kErrTooManyArgs, "Trop d'arguments pour la commande {0} : {1}.", "Too many arguments for the {0} command: {1}.")           \
    X(kErrNeedFile, "La commande propose attend --file <png>.", "The propose command expects --file <png>.")                     \
    X(kErrNeedText, "La commande comment attend --text \"<texte>\".", "The comment command expects --text \"<text>\".")          \
    X(kErrTooManyImages, "{0} captures au plus par avis.", "At most {0} screenshots per comment.")                               \
    X(kErrOptionNotFor, "L'option {0} ne s'applique pas à la commande {1}.", "Option {0} does not apply to the {1} command.")     \
    X(kErrConflict, "Les options {0} et {1} ne vont pas ensemble.", "Options {0} and {1} cannot be used together.")              \
    X(kSeeHelp, "cosmic-assets --help pour l'aide.", "cosmic-assets --help for help.")                                           \
    X(kErrBadServer, "Adresse de serveur refusée : {0} (https://…, ou http:// vers cet ordinateur seulement, sans chemin).",      \
      "Server address refused: {0} (https://…, or http:// to this computer only, without a path).")                             \
    X(kErrNoServer, "Aucun serveur n'est configuré : indique-le avec --server <adresse>.",                                       \
      "No server is configured: give it with --server <address>.")                                                               \
    /* the key */                                                                                                                \
    X(kLoginWhere, "Crée une clé sur le site de gestion, page « Clés API et outil », puis colle-la ici.",                        \
      "Create a key on the management site, page \"API keys and tool\", then paste it here.")                                   \
    X(kLoginPrompt, "Clé API (elle ne s'affiche pas) : ", "API key (it is not shown): ")                                         \
    X(kLoginEmpty, "Aucune clé saisie.", "No key entered.")                                                                      \
    X(kLoginNotKey, "Ce n'est pas une clé API : une clé commence par cpk_.", "This is not an API key: a key starts with cpk_.")  \
    X(kLoginChecking, "Vérification auprès de {0}…", "Checking with {0}…")                                                       \
    X(kLoginSaved, "Clé gardée sur cet ordinateur : {0}", "Key kept on this computer: {0}")                                      \
    X(kLoginSavedWindows, "Elle y est chiffrée pour ton compte Windows.", "It is encrypted there for your Windows account.")     \
    X(kLoginSavedPosix, "Elle y est protégée par les droits du fichier (lisible par ton seul compte) : elle n'est pas chiffrée.", \
      "It is protected there by the file's permissions (readable by your account only): it is not encrypted.")                  \
    X(kLoginSaveFailed, "La clé est valable, mais elle n'a pas pu être gardée : {0}", "The key is valid, but it could not be kept: {0}") \
    X(kLogoutDone, "Clé oubliée sur cet ordinateur. Pour qu'elle ne serve plus nulle part, révoque-la sur le site de gestion.",   \
      "Key forgotten on this computer. To stop it working anywhere, revoke it on the management site.")                          \
    X(kLogoutNone, "Aucune clé n'était gardée sur cet ordinateur.", "No key was kept on this computer.")                         \
    X(kLogoutFailed, "Le fichier de la clé n'a pas pu être supprimé : {0}", "The key file could not be deleted: {0}")            \
    X(kNoKey, "Aucune clé pour {0} : cosmic-assets login (ou la variable COSMIC_ASSETS_KEY).",                                    \
      "No key for {0}: cosmic-assets login (or the COSMIC_ASSETS_KEY variable).")                                                \
    X(kKeyOtherServer, "La clé gardée est celle de {0} : elle n'est jamais envoyée à un autre serveur.",                         \
      "The kept key belongs to {0}: it is never sent to another server.")                                                        \
    X(kKeyUnreadable, "Le fichier de la clé est illisible ({0}) : cosmic-assets login pour la saisir à nouveau.",                \
      "The key file is unreadable ({0}): cosmic-assets login to enter it again.")                                                \
    X(kEnvKeyBad, "La variable COSMIC_ASSETS_KEY ne contient pas une clé API (cpk_…).",                                          \
      "The COSMIC_ASSETS_KEY variable does not hold an API key (cpk_…).")                                                        \
    X(kKeyFromEnv, "Clé lue dans la variable COSMIC_ASSETS_KEY.", "Key read from the COSMIC_ASSETS_KEY variable.")               \
    X(kKeyFromFile, "Clé gardée dans {0}.", "Key kept in {0}.")                                                                  \
    X(kInfoKey, "Clé « {0} » ({1})", "Key \"{0}\" ({1})")                                                                        \
    X(kInfoRights, "Droits : {0}", "Rights: {0}")                                                                                \
    X(kInfoExpires, "Expire le {0}", "Expires on {0}")                                                                           \
    X(kInfoAccount, "Compte : {0}", "Account: {0}")                                                                              \
    X(kInfoServer, "Serveur : {0}", "Server: {0}")                                                                               \
    X(kRightRead, "Lire et télécharger les assets", "Read and download the assets")                                              \
    X(kRightComment, "Commenter (donner un avis)", "Comment (give feedback)")                                                    \
    X(kRightPropose, "Proposer une nouvelle version", "Propose a new version")                                                   \
    X(kRightPublish, "Publier pour tous les joueurs", "Publish for every player")                                                \
    X(kNoRight, "aucun", "none")                                                                                                 \
    /* the network and the server */                                                                                             \
    X(kNetUnreachable, "Le serveur {0} ne répond pas : {1}.", "The server {0} does not answer: {1}.")                            \
    X(kNetTimeout, "délai dépassé", "timed out")                                                                                 \
    X(kNetDns, "serveur introuvable (DNS)", "server not found (DNS)")                                                            \
    X(kNetConnect, "connexion impossible", "cannot connect")                                                                     \
    X(kNetTls, "connexion sécurisée refusée (TLS)", "secure connection refused (TLS)")                                           \
    X(kNetTooLarge, "réponse trop volumineuse", "response too large")                                                            \
    X(kNetUnsupported, "réseau absent de cette compilation de l'outil", "no network in this build of the tool")                  \
    X(kNetOther, "erreur réseau", "network error")                                                                               \
    X(kNetDisk, "écriture du fichier impossible", "cannot write the file")                                                       \
    X(kServerBadAnswer, "Réponse inattendue du serveur (HTTP {0}).", "Unexpected answer from the server (HTTP {0}).")            \
    X(kServerRefused, "Refusé par le serveur (HTTP {0}, {1}) : {2}", "Refused by the server (HTTP {0}, {1}): {2}")               \
    X(kServerField, "  · {0} : {1}", "  · {0}: {1}")                                                                             \
    X(kServerRequest, "Référence de la requête : {0}", "Request reference: {0}")                                                 \
    /* local files */                                                                                                            \
    X(kFileUnreadable, "Impossible de lire {0}.", "Cannot read {0}.")                                                            \
    X(kFileTooBig, "{0} pèse {1} : {2} au plus.", "{0} weighs {1}: {2} at most.")                                                \
    X(kFileNotPng, "{0} n'est pas une image PNG.", "{0} is not a PNG image.")                                                    \
    X(kFileExists, "{0} existe déjà : --force pour le remplacer, ou --out pour un autre nom.",                                   \
      "{0} already exists: --force to replace it, or --out for another name.")                                                   \
    X(kFileWriteFailed, "Impossible d'écrire {0} : {1}", "Cannot write {0}: {1}")                                                \
    X(kBytes, "{0} o", "{0} B")                                                                                                  \
    X(kKilobytes, "{0} Ko", "{0} KB")                                                                                            \
    X(kMegabytes, "{0} Mo", "{0} MB")                                                                                            \
    /* list */                                                                                                                   \
    X(kNoPack, "Aucun paquet d'assets n'est encore publié sur ce serveur.", "No asset pack is published on this server yet.")    \
    X(kListRoot, "Racine du paquet d'assets", "Root of the asset pack")                                                          \
    X(kListPack, "Paquet d'assets du jeu {0} : {1} assets.", "Asset pack of the game {0}: {1} assets.")                          \
    X(kListFolders, "Dossiers :", "Folders:")                                                                                    \
    X(kListAssets, "Assets :", "Assets:")                                                                                        \
    X(kListEmpty, "Ce dossier est vide.", "This folder is empty.")                                                               \
    X(kListAssetCount1, "1 asset", "1 asset")                                                                                    \
    X(kListAssetCountN, "{0} assets", "{0} assets")                                                                              \
    X(kListPublished, "révision {0} en ligne", "revision {0} live")                                                              \
    X(kListProposals1, "1 proposition en attente", "1 pending proposal")                                                         \
    X(kListProposalsN, "{0} propositions en attente", "{0} pending proposals")                                                   \
    X(kListLocked, "ne se remplace pas", "cannot be replaced")                                                                   \
    X(kFolderNotFound, "Aucun dossier « {0} » dans le paquet d'assets.", "No folder \"{0}\" in the asset pack.")                 \
    X(kFolderRoots, "Les dossiers de la racine : {0}", "The root's folders: {0}")                                                \
    X(kTypeImage, "Image", "Image")                                                                                              \
    X(kTypeAnimation, "Animation", "Animation")                                                                                  \
    X(kTypeSound, "Son", "Sound")                                                                                                \
    X(kTypeMusic, "Musique", "Music")                                                                                            \
    X(kTypeFont, "Police", "Font")                                                                                               \
    X(kTypeData, "Données", "Data")                                                                                              \
    X(kTypeText, "Texte", "Text")                                                                                                \
    X(kTypeOther, "Autre", "Other")                                                                                              \
    /* get, template */                                                                                                          \
    X(kStatusOriginal, "Original", "Original")                                                                                   \
    X(kStatusProposed, "En attente", "Pending")                                                                                  \
    X(kStatusTrial, "Essai en cours", "Trial in progress")                                                                       \
    X(kStatusPublished, "En ligne", "Online")                                                                                      \
    X(kStatusRetired, "Retirée", "Retired")                                                                                      \
    X(kStatusRejected, "Refusée", "Rejected")                                                                                    \
    X(kGetOriginal, "l'original du paquet", "the pack's original")                                                               \
    X(kGetRevision, "révision {0} : {1}", "revision {0}: {1}")                                                                   \
    X(kNoSuchRevision, "{0} n'a pas de révision {1}.", "{0} has no revision {1}.")                                               \
    X(kSaved, "{0} enregistré ({1}, {2}).", "{0} saved ({1}, {2}).")                                                             \
    X(kTemplateWhat, "fiche pour une IA d'images", "sheet for an image AI")                                                      \
    X(kTemplateNext, "Une fois l'image faite : cosmic-assets propose {0} --file <png>",                                          \
      "Once the image is made: cosmic-assets propose {0} --file <png>")                                                          \
    /* propose */                                                                                                                \
    X(kProposeSending, "Envoi de {0} ({1}) pour {2}…", "Sending {0} ({1}) for {2}…")                                             \
    X(kProposeChecks, "Vérifications du serveur :", "Server checks:")                                                            \
    X(kProposeDone, "Révision {0} de {1} proposée : elle reste « en attente » jusqu'à ce qu'un administrateur l'essaie et la "    \
                    "publie sur le site.",                                                                                       \
      "Revision {0} of {1} proposed: it stays \"pending\" until an administrator tries it and publishes it on the site.")        \
    X(kProposeRefused, "Rien n'a été enregistré.", "Nothing was saved.")                                                         \
    /* comment, comments */                                                                                                      \
    X(kTextEmpty, "Le texte de l'avis est vide.", "The comment's text is empty.")                                                \
    X(kTextTooLong, "Le texte de l'avis a {1} caractères : {0} au plus.", "The comment's text has {1} characters: {0} at most.") \
    X(kCommentUploading, "Envoi de la capture {0} ({1})…", "Sending screenshot {0} ({1})…")                                      \
    X(kCommentImageRefused, "Capture {0} refusée :", "Screenshot {0} refused:")                                                  \
    X(kCommentDone, "Avis n° {0} publié sous {1}.", "Comment no. {0} posted under {1}.")                                         \
    X(kCommentReplyDone, "Réponse n° {0} publiée sous l'avis n° {1} ({2}).", "Reply no. {0} posted under comment no. {1} ({2}).") \
    X(kCommentNote, "Un avis ne publie ni ne refuse rien.", "A comment neither publishes nor rejects anything.")                 \
    X(kCommentsNone, "Aucun avis sous {0}.", "No comment under {0}.")                                                            \
    X(kCommentsTitle, "Avis sous {0} : {1}", "Comments under {0}: {1}")                                                          \
    X(kCommentHead, "n° {0} · {1} · {2}", "no. {0} · {1} · {2}")                                                                 \
    X(kCommentAbout, "sur la révision {0}", "about revision {0}")                                                                \
    X(kCommentViaKey, "via la clé « {0} » (automatique)", "through the key \"{0}\" (automatic)")                                 \
    X(kCommentImages1, "1 capture", "1 screenshot")                                                                              \
    X(kCommentImagesN, "{0} captures", "{0} screenshots")                                                                        \
    X(kCommentReply, "réponse n° {0} · {1} · {2}", "reply no. {0} · {1} · {2}")

#define COSMIC_ASSETS_DECLARE_TEXT(name, fr, en) inline constexpr Text name{fr, en};
COSMIC_ASSETS_TEXTS(COSMIC_ASSETS_DECLARE_TEXT)
#undef COSMIC_ASSETS_DECLARE_TEXT

}  // namespace cosmic::assets_tool
