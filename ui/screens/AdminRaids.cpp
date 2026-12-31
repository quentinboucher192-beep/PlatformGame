#include "ui/widgets/CosmicFrame.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "ui/screens/AdminRaids.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidCatalog.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidSimulation.h"
#include "game/raid/RaidTestRelay.h"
#include "game/online/Clans.h"
#include "game/online/Raids.h"
#include "ui/online/RaidTestGuests.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

using namespace raidui;

namespace {

const int kLocks[] = {10, 15, 30, 45, 60};
// 2.69: the late arrivals (minutes after the start a newcomer may still enter play; -1: until the end).
const int kLate[] = {-1, 0, 15, 30, 60};
// 2.69: the length of a catch-up session (days).
const int kCatchupDays[] = {1, 3, 7, 14, 30};

/// The first problem of a map's check (raidWorld.ts checkMap).
std::string firstProblem(const Json& map) {
    const Json p = map.is_object() ? map.value("problems", Json::array()) : Json::array();
    return p.is_array() && !p.empty() && p[0].is_string() ? p[0].get<std::string>() : std::string("problème inconnu");
}

std::string lateLabel(int minutes) {
    if (minutes < 0) return "jusqu'à la fin";
    if (minutes == 0) return "non (dès le début seulement)";
    return "jusqu'à " + std::to_string(minutes) + " min après le début";
}

const Json& at(const Json& j, const char* key) {
    static const Json null;
    if (!j.is_object()) return null;
    auto it = j.find(key);
    return it == j.end() ? null : *it;
}

std::string plural(int n, const std::string& one, const std::string& many) { return std::to_string(n) + " " + (n > 1 ? many : one); }

/// The events of GET /admin/raids, and the one of `id` among them (invalid when the list no longer has it).
std::vector<raids::Event> parsedEvents(const Json& events) {
    std::vector<raids::Event> out;
    for (const Json& e : events) out.push_back(raids::parseEvent(e));
    return out;
}
raids::Event eventOf(const Json& events, const std::string& id) {
    for (const Json& e : events)
        if (!id.empty() && jstr(e, "id") == id) return raids::parseEvent(e);
    return {};
}

// « Tester le raid » (both menus): what a cycle and a toggle draw, measured as UIContext draws them — a cycle's caption left of
// its arrows (fitted down to 55 % of its size), its value between them (down to half of it); a toggle's caption left of its
// switch (down to 60 %).
constexpr float kCaptionMin = 22.0f * 0.55f, kValueMin = 22.0f * 0.5f, kToggleMin = 22.0f * 0.6f;
float cycleCaptionRoom(UIContext& ui, float w) { return w * 0.45f - ui.s(28); }
float cycleValueRoom(UIContext& ui, float w) { return w * 0.55f - ui.s(88); }
float toggleCaptionRoom(UIContext& ui, float w) { return w - ui.s(116); }

/// A cycle `w` wide shows its caption and every value whole.
bool cycleFits(UIContext& ui, float w, const std::string& caption, const std::vector<std::string>& values) {
    if (ui.text().measure(caption, FontFace::Body, ui.s(kCaptionMin)).x > cycleCaptionRoom(ui, w)) return false;
    for (const std::string& v : values)
        if (ui.text().measure(v, FontFace::Bold, ui.s(kValueMin)).x > cycleValueRoom(ui, w)) return false;
    return true;
}

bool toggleFits(UIContext& ui, float w, const std::string& caption) {
    return ui.text().measure(caption, FontFace::Body, ui.s(kToggleMin)).x <= toggleCaptionRoom(ui, w);
}

}  // namespace

void AdminRaids::noteTest(const Rect& rc, const std::string& label, int kind, std::vector<std::string> values) {
    testLayout_.controls.push_back(rc);
    testLayout_.labels.push_back(label);
    testLayout_.kinds.push_back(kind);
    testLayout_.values.push_back(std::move(values));
}

bool AdminRaids::testCycle(const std::string& id, const Rect& rc, const std::string& caption, int& index, const std::vector<std::string>& values) {
    UIContext& ui = g_.ui;
    const std::string shown = ui.elide(caption, FontFace::Body, kCaptionMin, cycleCaptionRoom(ui, rc.w));
    std::vector<std::string> v;
    v.reserve(values.size());
    for (const std::string& t : values) v.push_back(ui.elide(t, FontFace::Bold, kValueMin, cycleValueRoom(ui, rc.w)));
    const bool changed = ui.cycle(id, rc, shown, index, v);
    noteTest(rc, shown, AdminTestLayout::kCycle, std::move(v));
    return changed;
}

bool AdminRaids::testToggle(const std::string& id, const Rect& rc, const std::string& caption, bool& value) {
    UIContext& ui = g_.ui;
    const std::string shown = ui.elide(caption, FontFace::Body, kToggleMin, toggleCaptionRoom(ui, rc.w));
    const bool changed = ui.toggle(id, rc, shown, value);
    noteTest(rc, shown, AdminTestLayout::kToggle);
    return changed;
}

AdminRaids::AdminRaids(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole)
    : g_(g), say_(std::move(say)), lostRole_(std::move(lostRole)), reviews_(g, RaidReviewsPanel::Mode::Admin), guests_(std::make_unique<RaidTestGuests>(g)) {
    clearForm();
    reviews_.say = [this](const std::string& m, bool error) { say_(m, error); };
}

AdminRaids::~AdminRaids() {
    if (guests_) guests_->endLobby();  // 2.144: the settings closed without « Lancer »: the test's lobby ends
}

std::vector<std::string> raidPosterChips(const raid::CatalogEntry& e) {
    std::vector<std::string> out;
    if (e.parts > 0) out.push_back(std::to_string(e.parts) + (e.parts > 1 ? " parties" : " partie"));
    if (e.gigaboss > 0) {
        if (!e.heartLabel.empty()) out.push_back(std::to_string(e.gigaboss) + " Gigaboss + " + e.heartLabel);
        else out.push_back(std::to_string(e.gigaboss) + " Gigaboss");
    }
    std::string formats;
    for (const raid::CatalogFormat& f : e.formats) formats += (formats.empty() ? "" : " · ") + f.name;
    if (!formats.empty()) out.push_back(formats);
    out.push_back("Difficulté " + std::to_string(e.difficultyMin) + " à " + std::to_string(e.difficultyMax));
    return out;
}

RaidPosterLayout layoutRaidPoster(UIContext& ui, const Rect& r, const raid::CatalogEntry& e) {
    RaidPosterLayout L;
    const float pad = ui.s(12), gap = ui.s(14);
    L.accent = {r.x, r.y, r.w, ui.s(4)};
    const float top = r.y + ui.s(4) + pad, inner = std::max(0.0f, r.w - 2.0f * pad);
    // The art keeps its crop's proportions; beside the texts, or above them when the card is narrow.
    const Rect crop = e.poster.crop;
    const float ratio = crop.w > 0.0f && crop.h > 0.0f ? crop.h / crop.w : 0.72f;
    float tx = 0.0f, tw = 0.0f, ty = 0.0f;
    if (inner >= ui.s(400)) {
        const float artW = std::clamp(inner * 0.42f, ui.s(120), ui.s(300));
        L.art = {r.x + pad, top, artW, artW * ratio};
        tx = L.art.right() + gap;
        tw = r.right() - pad - tx;
        ty = top;
    } else {
        L.art = {r.x + pad, top, inner, std::min(inner * ratio, ui.s(200))};
        tx = r.x + pad;
        tw = inner;
        ty = L.art.bottom() + ui.s(10);
    }
    // « RAID MONDIAL » on the art (the screen schedules world events), when it has room there.
    {
        const std::string t = "RAID MONDIAL";
        const float w = textW(ui, t, 11, FontFace::Bold) + ui.s(14);
        if (w <= L.art.w - ui.s(12)) L.tag = {{L.art.x + ui.s(6), L.art.y + ui.s(6), w, ui.s(20)}, t, 11, FontFace::Bold, false};
    }
    auto lines = [&](std::vector<RaidPosterText>& out, const std::string& t, float size, FontFace face, float lineH, int maxLines) {
        for (const std::string& l : wrap(ui, t, face, size, tw, maxLines)) {
            out.push_back({{tx, ty, tw, lineH}, l, size, face, true});
            ty += lineH;
        }
    };
    lines(L.name, e.name, 22, FontFace::Bold, ui.s(28), 2);
    lines(L.subtitle, e.subtitle, 17, FontFace::Bold, ui.s(23), 2);
    ty += ui.s(6);
    lines(L.pitch, e.pitch, 13, FontFace::Body, ui.s(18), 5);
    ty += ui.s(8);
    // The chips, each measured to its text, wrapped in the column.
    const float ch = ui.s(26), cg = ui.s(6), cpad = ui.s(8);
    float cx = tx;
    const std::vector<std::string> chipTexts = raidPosterChips(e);
    for (const std::string& c : chipTexts) {
        const float room = std::max(0.0f, tw - 2.0f * cpad);
        const float f = ui.fitFont(c, FontFace::Bold, 12, room, 0.75f);
        const std::string shown = ui.elide(c, FontFace::Bold, f, room);
        const float w = std::min(textW(ui, shown, f, FontFace::Bold) + 2.0f * cpad, tw);
        if (cx > tx && cx + w > tx + tw + 0.5f) {
            cx = tx;
            ty += ch + cg;
        }
        L.chipBoxes.push_back({cx, ty, w, ch});
        L.chips.push_back({{cx + cpad, ty, w - 2.0f * cpad, ch}, shown, f, FontFace::Bold, false});
        cx += w + cg;
    }
    if (!chipTexts.empty()) ty += ch;
    // « Fiche du raid › »: the raid's sheet (CLANS › RAIDS › Fiches).
    if (!e.sheet.empty()) {
        ty += ui.s(10);
        const std::string t = "Fiche du raid ›";
        const float f = ui.fitFont(t, FontFace::Bold, 14, tw, 0.75f);
        const std::string shown = ui.elide(t, FontFace::Bold, f, tw);
        L.link = {{tx, ty, std::min(textW(ui, shown, f, FontFace::Bold), tw), ui.s(24)}, shown, f, FontFace::Bold, false};
        ty += ui.s(24);
    }
    L.height = std::max(L.art.bottom(), ty) + pad - r.y;
    L.card = {r.x, r.y, r.w, L.height};
    return L;
}

const raid::CatalogEntry* AdminRaids::formRaid() const {
    const auto& cat = raid::catalog();
    if (cat.empty()) return nullptr;
    return &cat[static_cast<size_t>(std::clamp(raidIdx_, 0, static_cast<int>(cat.size()) - 1))];
}

void AdminRaids::setRaid(int index) {
    // Another raid: the same format when it has one of that id (else its default), the difficulty in its range.
    const raid::CatalogEntry* before = formRaid();
    const std::string format = before && formatIdx_ >= 0 && formatIdx_ < static_cast<int>(before->formats.size())
                                   ? before->formats[static_cast<size_t>(formatIdx_)].id
                                   : std::string();
    const int difficulty = before ? before->difficultyMin + difficultyIdx_ : 0;
    raidIdx_ = index;
    const raid::CatalogEntry* e = formRaid();
    if (!e) return;
    const int fi = e->formatIndex(format);
    formatIdx_ = fi >= 0 ? fi : e->defaultFormat;
    difficultyIdx_ = std::clamp(difficulty, e->difficultyMin, e->difficultyMax) - e->difficultyMin;
}

bool AdminRaids::drawArt(const std::string& image, const Rect& crop, const Rect& dst) {
    if (image.empty() || dst.w < 1.0f || dst.h < 1.0f) return false;
    ResourceManager& res = g_.app.resources();
    if (!res.exists(image)) return false;
    TexturePtr tex = res.texture(image, true);
    if (!tex || tex->width() <= 0 || tex->height() <= 0) return false;
    const float tw = static_cast<float>(tex->width()), th = static_cast<float>(tex->height());
    Rect src = crop.w > 0.0f && crop.h > 0.0f ? crop : Rect{0.0f, 0.0f, tw, th};
    src.w = std::min(src.w, tw - std::min(src.x, tw));
    src.h = std::min(src.h, th - std::min(src.y, th));
    if (src.w <= 0.0f || src.h <= 0.0f) return false;
    // Covering its frame: the crop's middle, at the frame's proportions.
    const float want = dst.w / dst.h;
    if (src.w / src.h > want) {
        const float nw = src.h * want;
        src.x += (src.w - nw) * 0.5f;
        src.w = nw;
    } else {
        const float nh = src.w / want;
        src.y += (src.h - nh) * 0.5f;
        src.h = nh;
    }
    g_.ui.r().drawTexture(*tex, &src, dst, Color::white());
    return true;
}

void AdminRaids::drawIcon(const raid::CatalogEntry* e, const Rect& dst) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    if (dst.w < 2.0f || dst.h < 2.0f) return;
    art.panel(dst, ui.s(4), Color{10, 12, 30, 255});
    if (e) drawArt(e->icon.image, e->icon.crop, {dst.x + ui.s(1.5f), dst.y + ui.s(1.5f), dst.w - ui.s(3), dst.h - ui.s(3)});
    art.rim(dst, ui.s(4), kSky, ui.s(1));
}

void AdminRaids::drawPoster(const RaidPosterLayout& L, const raid::CatalogEntry& e) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.panel(L.card, ui.s(10), Color{14, 18, 42, 250});
    art.rim(L.card, ui.s(10), kBorder, ui.s(1));
    art.panel(L.accent, ui.s(2), kOrange);
    art.panel(L.art, ui.s(6), Color{6, 8, 18, 255});
    drawArt(e.poster.image, e.poster.crop, L.art);
    art.rim(L.art, ui.s(6), kBorder, ui.s(1));
    auto draw = [&](const RaidPosterText& t, Color c, Align a = Align::Left) {
        if (t.text.empty() || t.r.w <= 0.0f) return;
        i18n::Verbatim v(t.verbatim);
        ui.label(t.text, {a == Align::Center ? t.r.center().x : t.r.x, t.r.center().y}, t.size, c, a, t.face, VAlign::Middle);
    };
    if (L.tag.r.w > 0.0f) {
        art.panel(L.tag.r, ui.s(4), Color{58, 16, 26, 235});
        art.rim(L.tag.r, ui.s(4), kOrange, ui.s(1));
        draw(L.tag, kPeach, Align::Center);
    }
    for (const RaidPosterText& t : L.name) draw(t, kText);
    for (const RaidPosterText& t : L.subtitle) draw(t, kOrange);
    for (const RaidPosterText& t : L.pitch) draw(t, kDim);
    for (size_t i = 0; i < L.chips.size() && i < L.chipBoxes.size(); ++i) {
        art.panel(L.chipBoxes[i], ui.s(8), Color{30, 40, 84, 255});
        art.rim(L.chipBoxes[i], ui.s(8), kBorder, ui.s(1));
        draw(L.chips[i], kText);
    }
    if (L.link.r.w > 0.0f) {
        // A focus stop like a button (keyboard, gamepad, mouse): the raid's sheet over this screen.
        bool hover = false;
        if (ui.hotspot("sheet", L.link.r, &hover) && !e.sheet.empty()) g_.app.pushScene(makeRaidSheets(g_, e.sheet, 0, true));  // the administrators: every raid's
        const bool lit = hover || ui.focused("sheet");
        draw(L.link, lit ? kGold : kSky);
        art.flat({L.link.r.x, L.link.r.bottom() - ui.s(3), L.link.r.w, ui.s(lit ? 2.0f : 1.0f)}, 0.0f, lit ? kGold : kSky);
    }
}

bool AdminRaids::modal() const { return confirm_ || guests_->isOpen(); }

std::string AdminRaids::guestsRow(const Rect& r, bool fullRaid, bool enabled) {
    // 2.80: who is invited to the next test (chosen now, invited at the launch), and the window that chooses them.
    UIContext& ui = g_.ui;
    std::vector<std::string> groups;
    int seats = testPlayers_ + 1;
    if (fullRaid) {
        // §41: the raid's groups (seven, one per part; raid 2: one per 8 players), the places of the smallest one.
        const raid::CatalogEntry* tested = testedRaid();
        const std::vector<int> sizes = raid::simRaidOf(tested ? tested->id : std::string()).groups(simPlayers_);
        for (size_t k = 0; k < sizes.size(); ++k) groups.push_back("Groupe " + std::to_string(k + 1));
        seats = sizes.empty() ? 1 : *std::min_element(sizes.begin(), sizes.end());
    }
    guests_->setShape(groups, seats);
    guests_->setDefaultGroup(0);
    if (!enabled) {
        guests_->endLobby();  // 2.144: nobody invited to what cannot take them
        guests_->setChosen({});
    }
    if (!guests_->isOpen()) guests_->update(g_.app.frameTime() / 1000.0f);  // 2.144: the lobby's states and settings (else drawModal)
    const std::string n = guests_->summary();
    const std::string label = !enabled  ? std::string("Inviter des joueurs : choisissez d'abord une partie dans « Branche »")
                              : n.empty() ? std::string("Inviter des joueurs connectés… (l'invitation part tout de suite)")
                                          : "Joueurs invités · " + n;
    UIContext::ButtonStyle bs;
    bs.enabled = enabled;
    bs.selected = !n.empty();
    bs.fontSize = ui.fitFont(label, FontFace::Bold, 18, r.w - ui.s(24));
    if (cframe::button(ui, "guests", r, label, bs)) guests_->open();
    return label;
}

void AdminRaids::enter(bool force) {
    if (!loaded_ || force) load();
}

void AdminRaids::load() {
    const int gen = ++gen_;
    g_.online.get("/api/v1/admin/raids", OnlineService::guard(life_, [this, gen](const ApiResult& r) {
                      if (gen != gen_) return;
                      if (lostRole_(r)) return;
                      if (!r.ok) return say_(r.message, true);
                      events_ = jfield(r.data, "events", Json::array());
                      if (!r.fromCache) skew_ = skewOf(r.data);
                      loaded_ = true;
                      // §52: an event deleted since (by another administrator) leaves the form.
                      if (!selected_.empty() && !eventOf(events_, selected_).valid) clearForm();
                      if (!selected_.empty()) loadDetail();
                  }),
                  false);
}

void AdminRaids::loadDetail() {
    if (selected_.empty()) {
        detail_ = Json();
        return;
    }
    const int gen = ++detailGen_;
    g_.online.get("/api/v1/admin/raids/" + selected_, OnlineService::guard(life_, [this, gen](const ApiResult& r) {
                      if (gen != detailGen_) return;
                      if (lostRole_(r)) return;
                      if (r.ok) detail_ = r.data;
                  }),
                  false);
}

void AdminRaids::clearForm() {
    selected_.clear();
    detail_ = Json();
    // 2.83: the raid stays the one chosen; its default format and difficulty (the raid catalogue).
    const raid::CatalogEntry* e = formRaid();
    formatIdx_ = e ? e->defaultFormat : 0;
    difficultyIdx_ = e ? e->difficultyDefault - e->difficultyMin : 0;
    lockIdx_ = 2;
    open_ = true;
    capacity_ = 0.0f;
    clanCapacity_ = 50.0f;
    lateIdx_ = 0;
    rewards_.clear();
    // A week from now at 21:00 of this computer.
    const raids::Civil d = raids::toSystemLocal(nowUtc(skew_) + 7 * 86400);
    date_ = raids::dateField(d);
    clock_ = "21:00";
    saved_ = Json();
}

void AdminRaids::select(const Json& j, bool fetch) {
    const raids::Event e = raids::parseEvent(j);
    if (!e.valid) return;
    selected_ = e.id;
    // 2.83: its raid in the catalogue (kept when the game does not know it), its format among the raid's.
    const auto& cat = raid::catalog();
    for (size_t i = 0; i < cat.size(); ++i)
        if (cat[i].id == e.raid) raidIdx_ = static_cast<int>(i);
    const raid::CatalogEntry* re = formRaid();
    const int fi = re ? re->formatIndex(e.format) : -1;
    formatIdx_ = fi >= 0 ? fi : re ? re->defaultFormat : 0;
    lockIdx_ = 2;
    for (int i = 0; i < 5; ++i)
        if (kLocks[i] == e.lockMinutes) lockIdx_ = i;
    difficultyIdx_ = re ? std::clamp(e.difficulty - re->difficultyMin, 0, re->difficultyMax - re->difficultyMin) : 0;
    open_ = e.registrationOpen;
    capacity_ = static_cast<float>(e.capacity);
    clanCapacity_ = static_cast<float>(e.clanCapacity);
    lateIdx_ = 0;
    for (int i = 0; i < 5; ++i)
        if (kLate[i] == e.lateMinutes) lateIdx_ = i;
    rewards_ = jstr(j, "rewards_text");
    const raids::Civil loc = raids::toSystemLocal(e.startsAt);
    date_ = raids::dateField(loc);
    clock_ = raids::hhmm(loc);
    saved_ = formJson(e.startsAt);
    // The stored lock time when the list does not offer it: kept as it is.
    if (kLocks[lockIdx_] != e.lockMinutes) saved_["lock_minutes"] = kLocks[lockIdx_];
    if (kLate[lateIdx_] != e.lateMinutes) saved_["late_minutes"] = kLate[lateIdx_] < 0 ? Json() : Json(kLate[lateIdx_]);
    if (fetch) loadDetail();
    live_ = Json();
    liveAt_ = -1000.0f;
}

void AdminRaids::showEvents(const Json& events, const std::string& id, int64_t skew, bool ask) {
    ++gen_;  // a reading under way is outdated
    events_ = events.is_array() ? events : Json::array();
    loaded_ = true;
    skew_ = skew;
    confirm_ = false;
    clearForm();
    for (const Json& e : events_)
        if (jstr(e, "id") == id) select(e, false);
    if (ask && !selected_.empty()) askDelete();
}

void AdminRaids::askDelete() {
    reason_.clear();
    confirmError_.clear();
    confirmKind_ = Confirm::Delete;
    confirm_ = true;
}

void AdminRaids::deleteSelected(const Json& body) {
    // §52 (docs/RAIDS.md): the server checks the role and the event's state again, deletes it with everything that depends
    // on it in one go, tells the registered players and clans' chiefs when it had not started, and writes the Journal.
    busy_ = true;
    g_.online.send("DELETE", "/api/v1/admin/raids/" + selected_, body, OnlineService::guard(life_, [this](const ApiResult& r) {
                       busy_ = false;
                       if (lostRole_(r)) return;
                       if (!r.ok) {
                           if (r.code == "RAID_NOT_FOUND") {  // deleted meanwhile: the list read again clears the form
                               confirm_ = false;
                               say_(r.message, true);
                           } else confirmError_ = r.message;
                           load();  // its state as the server has it now (the button and this window follow it)
                           return;
                       }
                       confirm_ = false;
                       const std::string state = jstr(r.data, "state");
                       const int n = jget<int>(r.data, "notified", 0);
                       if (state == "brouillon") say_("Brouillon supprimé (inscrit au Journal).", false);
                       else if (state == "a_venir")
                           say_("Événement supprimé : " + plural(n, "joueur prévenu", "joueurs prévenus") + " (inscrit au Journal).", false);
                       else say_("Événement supprimé : les récompenses déjà accordées restent (inscrit au Journal).", false);
                       clearForm();
                       live_ = Json();
                       load();
                   }));
}

Json AdminRaids::formJson(int64_t utc) const {
    Json b = {{"lock_minutes", kLocks[lockIdx_]},
              {"registration_open", open_},
              {"capacity", static_cast<int>(std::lround(capacity_))},
              {"clan_capacity", static_cast<int>(std::lround(clanCapacity_))},
              {"rewards_text", clans::cleanName(rewards_)}};
    // 2.83: the raid, its format and difficulty as the raid catalogue has them.
    if (const raid::CatalogEntry* e = formRaid()) {
        b["raid"] = e->id;
        if (formatIdx_ >= 0 && formatIdx_ < static_cast<int>(e->formats.size())) b["format"] = e->formats[static_cast<size_t>(formatIdx_)].id;
        b["difficulty"] = e->difficultyMin + difficultyIdx_;
    }
    b["late_minutes"] = kLate[lateIdx_] < 0 ? Json() : Json(kLate[lateIdx_]);  // 2.69: null: until the end
    if (utc > 0) b["starts_at"] = raids::isoUtc(utc);
    return b;
}

void AdminRaids::save(const Json& body) {
    busy_ = true;
    const bool creating = selected_.empty();
    const std::string path = creating ? "/api/v1/admin/raids" : "/api/v1/admin/raids/" + selected_;
    g_.online.send(creating ? "POST" : "PATCH", path, body, OnlineService::guard(life_, [this, creating](const ApiResult& r) {
                       busy_ = false;
                       if (lostRole_(r)) return;
                       if (!r.ok) return say_(r.message, true);
                       say_(creating ? "Brouillon créé : publiez-le pour prévenir tous les clans (inscrit au Journal)." : "Événement enregistré (inscrit au Journal).",
                            false);
                       select(at(r.data, "event"));
                       load();
                   }));
}

void AdminRaids::draw(const Rect& in) {
    UIContext& ui = g_.ui;
    ui.pushId("raids");
    const float formW = std::min(ui.s(600), in.w * 0.44f);
    drawForm({in.x, in.y, formW, in.h});
    Rect right{in.x + formW + ui.s(18), in.y, in.w - formW - ui.s(18), in.h};
    // 2.69: three tabs in the right column: the events, the live panel, « Tester le raid » (2.68; 2.83: with the
    // icon of the raid it tests, from the raid catalogue).
    std::vector<std::string> tabs = {"Événements", "En direct"};
    const auto& cat = raid::catalog();
    const int testTab = g_.online.isAdmin() && !raid::Branch::all().empty() && !cat.empty() ? static_cast<int>(tabs.size()) : -1;
    if (testTab >= 0) tabs.push_back("Tester le raid");
    const int reviewsTab = static_cast<int>(tabs.size());  // 2.77.4: the players' reviews
    tabs.push_back("Avis");
    sideTab_ = std::clamp(sideTab_, 0, static_cast<int>(tabs.size()) - 1);
    std::vector<bool> on(tabs.size(), false);
    on[static_cast<size_t>(sideTab_)] = true;
    float bottom = right.y;
    testRaid_ = cat.empty() ? 0 : std::clamp(testRaid_, 0, static_cast<int>(cat.size()) - 1);
    const raid::CatalogEntry* tested = cat.empty() ? nullptr : &cat[static_cast<size_t>(testRaid_)];
    const int t = chips(ui, "side", right.x, right.y, right.right(), tabs, on, bottom, true, testTab, [&](const Rect& ir) { drawIcon(tested, ir); });
    layout_.right = right;
    layout_.sideTabsBottom = bottom;
    if (t >= 0) {
        sideTab_ = t;
        if (t == 1) liveAt_ = -1000.0f;  // read now
    }
    right.h -= bottom + ui.s(12) - right.y;
    right.y = bottom + ui.s(12);
    if (sideTab_ == 1) drawLive(right);
    else if (sideTab_ == testTab) drawTest(right);
    else if (sideTab_ == reviewsTab) drawReviews(right);
    else {
        const float listH = std::max(ui.s(160), right.h * 0.46f);
        drawList({right.x, right.y, right.w, listH});
        drawDetail({right.x, right.y + listH + ui.s(14), right.w, right.h - listH - ui.s(14)});
    }
    ui.popId();
}

void AdminRaids::drawReviews(const Rect& r) {
    // 2.77.4: every review of the selected event (masked ones and their reports included): « Masquer le
    // commentaire » keeps its stars, « Rétablir » clears its reports; each action goes to the Journal.
    UIContext& ui = g_.ui;
    if (selected_.empty()) {
        const float top = section(ui, r, "AVIS DES JOUEURS", kSky);
        drawLines(ui, wrap(ui, "Choisissez un événement dans l'onglet « Événements » pour lire les avis de ses joueurs.", FontFace::Body, 15, r.w - ui.s(28), 3),
                  {r.x + ui.s(14), top}, 15, ui.s(22), kDim);
        return;
    }
    reviews_.open(selected_);
    reviews_.draw(r);
}

void AdminRaids::loadLive() {
    if (selected_.empty()) return;
    liveAt_ = g_.ui.time();
    const int gen = ++liveGen_;
    const std::string id = selected_;
    g_.online.get("/api/v1/admin/raids/" + id + "/live", OnlineService::guard(life_, [this, gen, id](const ApiResult& r) {
                      if (gen != liveGen_) return;
                      if (lostRole_(r)) return;
                      if (!r.ok) return say_(r.message, true);
                      live_ = r.data;
                      liveFor_ = id;
                      if (!r.fromCache) skew_ = skewOf(r.data);
                  }),
                  false);
}

void AdminRaids::action(const std::string& path, const Json& body, const std::string& done) {
    if (selected_.empty() || busy_) return;
    busy_ = true;
    g_.online.send("POST", "/api/v1/admin/raids/" + selected_ + path, body, OnlineService::guard(life_, [this, done](const ApiResult& r) {
                       busy_ = false;
                       if (lostRole_(r)) return;
                       if (!r.ok) {
                           confirmError_ = r.message;
                           return say_(r.message, true);
                       }
                       confirm_ = false;
                       std::string text = done;
                       if (const Json map = jfield(r.data, "map", Json()); map.is_object())
                           text = jget<bool>(map, "ok", false)
                                      ? "Carte validée : " + std::to_string(jget<int>(map, "zones", 0)) + " zones, " + std::to_string(jget<int>(map, "bosses", 0)) +
                                            " antres de gigaboss, " + std::to_string(jget<int>(map, "fights", 0)) + " combat(s) prêt(s) (inscrit au Journal)."
                                      : "Carte refusée : " + firstProblem(map);
                       say_(text, false);
                       load();
                       loadLive();
                   }));
}

void AdminRaids::drawLive(const Rect& r) {
    // 2.69 (maquette « Administration », EN DIRECT): real figures only, read again every 10 s.
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    ui.pushId("live");
    raids::Event e;
    for (const Json& j : events_)
        if (jstr(j, "id") == selected_) e = raids::parseEvent(j);
    if (!selected_.empty() && g_.ui.time() - liveAt_ >= 10.0f) loadLive();
    const bool fresh = liveFor_ == selected_ && live_.is_object();
    const int64_t now = nowUtc(skew_);
    const raids::State st = e.valid ? raids::stateAt(e, now) : raids::State::Draft;
    const Json& ev = at(live_, "event");
    const bool suspended = fresh && jget<bool>(ev, "suspended", false);
    std::string title = e.valid ? "EN DIRECT · " + whenShort(e.startsAt) : "EN DIRECT";
    const float top = section(ui, r, title, kSky);
    const float x = r.x + ui.s(14), w = r.w - ui.s(28);
    if (!e.valid) {
        drawLines(ui, wrap(ui, "Choisissez un événement dans l'onglet « Événements » pour suivre son déroulement en direct.", FontFace::Body, 15, w, 3), {x, top}, 15,
                  ui.s(22), kDim);
        ui.popId();
        return;
    }
    float y = top;
    // The state, then the actions (each measured; they share the width when it is short).
    {
        std::string state = suspended ? "SUSPENDU" : raids::stateLabel(st);
        if (st == raids::State::Running && !suspended) state += " · " + raids::countdownClock(std::max<int64_t>(0, now - e.startsAt));
        if (e.catchup) state = "RATTRAPAGE · " + state;
        const float pw = pill(ui, x, y + ui.s(20), state, suspended ? Color{122, 26, 26, 255} : stateFill(st), suspended ? kText : stateText(st), x + w);
        struct Act {
            std::string id, label;
            bool danger, enabled;
        };
        std::vector<Act> acts;
        const bool live = e.published && !e.cancelled && st != raids::State::Finished;
        if (live && !suspended) acts.push_back({"suspend", "Suspendre l'événement…", true, !busy_});
        if (live && suspended) acts.push_back({"resume", "Reprendre l'événement", false, !busy_});
        acts.push_back({"map", "Valider la carte", false, !busy_ && !e.cancelled});
        if (e.published && !e.cancelled && !e.catchup && st == raids::State::Finished) acts.push_back({"catchup", "Session de rattrapage…", false, !busy_});
        const float gap = ui.s(8), room = w - pw - ui.s(12);
        float need = 0.0f;
        for (const Act& a : acts) need += textW(ui, a.label, 14, FontFace::Bold) + ui.s(28);
        need += gap * static_cast<float>(acts.size() - 1);
        const float scale = need > room ? room / need : 1.0f;
        float bx = x + w;
        for (auto it = acts.rbegin(); it != acts.rend(); ++it) {
            const float bw = (textW(ui, it->label, 14, FontFace::Bold) + ui.s(28)) * scale;
            bx -= bw;
            UIContext::ButtonStyle bs;
            bs.small = true;
            bs.fontSize = 14;
            bs.danger = it->danger;
            bs.enabled = it->enabled;
            if (cframe::button(ui, it->id, {bx, y, bw, ui.s(40)}, it->label, bs)) {
                if (it->id == "suspend") {
                    reason_.clear();
                    confirmError_.clear();
                    confirmKind_ = Confirm::Suspend;
                    confirm_ = true;
                } else if (it->id == "resume") {
                    action("/resume", Json::object(), "Événement repris : le temps suspendu est rendu à l'événement (inscrit au Journal).");
                } else if (it->id == "map") {
                    action("/validate-map", Json::object(), "");
                } else if (it->id == "catchup") {
                    confirmError_.clear();
                    confirmKind_ = Confirm::Catchup;
                    confirm_ = true;
                }
            }
            bx -= gap;
        }
        y += ui.s(52);
    }
    if (!fresh) {
        fit(ui, "Lecture des chiffres en direct…", {x, y + ui.s(14)}, 15, w, kDim);
        ui.popId();
        return;
    }
    const Json& stats = at(live_, "stats");
    // Five figures (maquette): players in play, instances, gigaboss down, reconnections, refused reports.
    {
        const float gap = ui.s(8), tw = (w - 4 * gap) / 5.0f, th = ui.s(64);
        struct Fig {
            std::string caption, value;
            Color c;
        };
        const Fig figs[5] = {
            {"Joueurs connectés", std::to_string(jget<int>(stats, "players", 0)), kText},
            {"Instances", std::to_string(jget<int>(stats, "instances", 0)) + " / " + std::to_string(jget<int>(stats, "instances_total", 0)), kText},
            {"Gigaboss vaincus", std::to_string(jget<int>(stats, "gigaboss_defeated", 0)) + " / " + std::to_string(jget<int>(stats, "gigaboss", 7)), kGold},
            {"Reconnexions", std::to_string(jget<int>(stats, "reconnects", 0)), kText},
            {"Rapports refusés", std::to_string(jget<int>(stats, "rejected", 0)), jget<int>(stats, "rejected", 0) > 0 ? Color{255, 138, 138, 255} : kText},
        };
        for (int i = 0; i < 5; ++i) {
            const Rect t{x + static_cast<float>(i) * (tw + gap), y, tw, th};
            art.panel(t, ui.s(10), Color{13, 18, 38, 255});
            fit(ui, figs[i].caption, {t.x + ui.s(10), t.y + ui.s(18)}, 12, t.w - ui.s(20), kDim);
            fit(ui, figs[i].value, {t.x + ui.s(10), t.y + ui.s(44)}, 19, t.w - ui.s(20), figs[i].c, FontFace::Title);
        }
        y += th + ui.s(8);
    }
    // One line of context: registrations, the world's progress, what waits, the duplicates counted once.
    {
        std::string ctx = std::to_string(jget<int>(stats, "registered", 0)) + " inscrits · " + std::to_string(jget<int>(stats, "clans", 0)) + " clans · progression mondiale " +
                          std::to_string(jget<int>(stats, "progress", 0)) + " % · en attente : " + std::to_string(jget<int>(stats, "pending_tables", 0)) + " tableaux, " +
                          std::to_string(jget<int>(stats, "pending_objectives", 0)) + " objectifs · doublons comptés une fois : " +
                          std::to_string(jget<int>(stats, "duplicates", 0));
        if (const std::string outcome = jstr(ev, "outcome"); !outcome.empty()) ctx = "Résultat officiel figé : " + outcome + " · " + ctx;
        y += drawLines(ui, wrap(ui, ctx, FontFace::Body, 13, w, 2), {x, y}, 13, ui.s(18), kDim) + ui.s(6);
    }
    // The map's check at the bottom (its lines first).
    std::string mapText;
    Color mapColor = kDim;
    if (const Json& map = at(live_, "map"); map.is_object()) {
        const bool ok = jget<bool>(map, "ok", false);
        mapText = ok ? "Carte validée par " + jstr(map, "by", "?") + " : " + std::to_string(jget<int>(map, "zones", 0)) + " zones, " +
                           std::to_string(jget<int>(map, "bosses", 0)) + " antres, " + std::to_string(jget<int>(map, "fights", 0)) + " combat(s) prêt(s)" +
                           (jget<bool>(map, "current", false) ? "" : " · les catalogues ont changé depuis : validez de nouveau")
                     : "Carte refusée : " + firstProblem(map);
        mapColor = ok && jget<bool>(map, "current", false) ? kGreen : Color{255, 196, 92, 255};
    } else {
        mapText = "Carte jamais validée pour cet événement : la publication la vérifie d'office.";
    }
    const auto mapLines = wrap(ui, mapText, FontFace::Body, 13, w, 2);
    const float mapH = static_cast<float>(mapLines.size()) * ui.s(18);
    drawLines(ui, mapLines, {x, r.bottom() - ui.s(10) - mapH}, 13, ui.s(18), mapColor);
    // Two columns: the instances, the journal.
    const float colGap = ui.s(12), colW = (w - colGap) * 0.5f;
    const Rect li{x, y, colW, r.bottom() - ui.s(16) - mapH - y};
    const Rect lj{x + colW + colGap, y, colW, li.h};
    if (li.h < ui.s(70)) {
        ui.popId();
        return;
    }
    art.panel(li, ui.s(10), Color{13, 18, 38, 255});
    art.panel(lj, ui.s(10), Color{13, 18, 38, 255});
    fit(ui, "INSTANCES", {li.x + ui.s(10), li.y + ui.s(16)}, 13, li.w - ui.s(20), kSky, FontFace::Bold);
    fit(ui, "JOURNAL (ACTIONS ADMIN ET ANOMALIES)", {lj.x + ui.s(10), lj.y + ui.s(16)}, 13, lj.w - ui.s(20), kSky, FontFace::Bold);
    {
        const Json& list = at(live_, "instances");
        const Rect area{li.x + ui.s(8), li.y + ui.s(30), li.w - ui.s(10), li.h - ui.s(36)};
        if (!list.is_array() || list.empty()) {
            drawLines(ui, wrap(ui, "Aucune instance : elles s'ouvrent quand les joueurs entrent en jeu.", FontFace::Body, 13, area.w - ui.s(8), 3), {area.x, area.y + ui.s(4)},
                      13, ui.s(18), kDim);
        } else {
            const float rowH = ui.s(26);
            ui.beginScroll("instances", area, static_cast<float>(list.size()) * rowH);
            float ry = area.y - ui.scrollOffset();
            const float idW = ui.s(44), nW = ui.s(48), msW = ui.s(64), aw = area.w - ui.s(14);
            for (const Json& i : list) {
                const float cy = ry + rowH * 0.5f;
                ry += rowH;
                if (cy < area.y || cy > area.bottom()) continue;
                const int players = jget<int>(i, "players", 0);
                const Json lat = i.value("latency_ms", Json());
                const int ms = lat.is_number_integer() ? lat.get<int>() : -1;
                fit(ui, "#" + std::to_string(jget<int>(i, "number", 0)), {area.x, cy}, 13, idW, kDim);
                fit(ui, "[" + jstr(i, "clan_tag") + "]·" + std::to_string(jget<int>(i, "group", 1)) + " · " + jstr(i, "branch_name") + " · " + jstr(i, "zone_name"),
                    {area.x + idW, cy}, 13, aw - idW - nW - msW - ui.s(12), players > 0 ? kText : kDim);
                fit(ui, std::to_string(players) + " / 8", {area.x + aw - msW - ui.s(6), cy}, 13, nW, kText, FontFace::Body, Align::Right);
                const Color mc = ms < 0 ? kDim : ms <= 100 ? kGreen : ms <= 180 ? kGold : Color{255, 138, 138, 255};
                fit(ui, ms < 0 ? std::string("—") : std::to_string(ms) + " ms", {area.x + aw, cy}, 13, msW, mc, FontFace::Body, Align::Right);
            }
            ui.endScroll();
        }
    }
    {
        const Json& list = at(live_, "journal");
        const Rect area{lj.x + ui.s(8), lj.y + ui.s(30), lj.w - ui.s(10), lj.h - ui.s(36)};
        if (!list.is_array() || list.empty()) {
            fit(ui, "Rien à signaler.", {area.x, area.y + ui.s(12)}, 13, area.w, kDim);
        } else {
            const float timeW = ui.s(48), lineH = ui.s(17), tw = area.w - timeW - ui.s(16);
            std::vector<std::vector<std::string>> lines;
            float total = 0.0f;
            for (const Json& j : list) {
                lines.push_back(wrap(ui, jstr(j, "text"), FontFace::Body, 13, tw, 3));
                total += static_cast<float>(lines.back().size()) * lineH + ui.s(6);
            }
            ui.beginScroll("journal", area, total);
            float ry = area.y - ui.scrollOffset();
            size_t k = 0;
            for (const Json& j : list) {
                const auto& ls = lines[k++];
                const float h = static_cast<float>(ls.size()) * lineH;
                if (ry + h >= area.y && ry <= area.bottom()) {
                    std::string when;
                    if (auto t = raids::parseUtc(jstr(j, "at"))) when = raids::hhmm(raids::toSystemLocal(*t));
                    const std::string kind = jstr(j, "kind");
                    const Color c = kind == "anomaly" ? Color{255, 138, 138, 255} : kind == "admin" ? kSky : kText;
                    fit(ui, when, {area.x, ry + lineH * 0.5f}, 13, timeW, kDim);
                    drawLines(ui, ls, {area.x + timeW, ry}, 13, lineH, c);
                }
                ry += h + ui.s(6);
            }
            ui.endScroll();
        }
    }
    ui.popId();
}

void AdminRaids::setTestRaid(int index, int mode) {
    testRaid_ = index;
    testMode_ = std::clamp(mode, 0, 1);
    testRaidOpen_ = false;
}

const raid::CatalogEntry* AdminRaids::testedRaid() const {
    const auto& cat = raid::catalog();
    return cat.empty() ? nullptr : &cat[static_cast<size_t>(std::clamp(testRaid_, 0, static_cast<int>(cat.size()) - 1))];
}

void AdminRaids::drawTest(const Rect& r) {
    // 2.68: a branch of the raid tested, one of its zones, then « Lancer le test »: solo, local, never reported. The SAME two
    // menus for every raid of the catalogue (its parts, its hub, its simulation: nothing here names one).
    UIContext& ui = g_.ui;
    ui.pushId("test");
    // 2.81.2: « Raid à tester », above the setup it drives: the raids that can be tested (2.83: the raids of the
    // catalogue, each with its icon). Open, its list pushes the setup down.
    const auto& cat = raid::catalog();
    std::vector<std::string> raidNames;
    for (const raid::CatalogEntry& e : cat) raidNames.push_back(e.title);
    testLayout_ = {};
    testLayout_.panel = r;
    float top = section(ui, r, "TESTER LE RAID · ADMINISTRATEURS", kGold);
    {
        top = dropdown(ui, "raid", {r.x + ui.s(14), top, r.w - ui.s(28), ui.s(44)}, "Raid à tester", raidNames, testRaid_, testRaidOpen_,
                       [&](int i, const Rect& ir) { drawIcon(&cat[static_cast<size_t>(i)], ir); }) +
              ui.s(10);
        if (testRaidOpen_) {
            ui.popId();
            return;  // the list open: its choice first (nothing under it to click by mistake)
        }
    }
    // Another raid chosen: its own parts, zones and players (nothing kept from the other one).
    const raid::CatalogEntry* tested = testedRaid();
    if (const std::string id = tested ? tested->id : std::string(); id != testRaidId_) {
        testRaidId_ = id;
        testBranch_ = 0;
        testZone_ = -1;
        testPhase_ = 0;
        simPlayers_ = -1;
    }
    {
        // 2.77: one zone of a part, or the whole clan raid simulated (every part, then its heart).
        std::vector<bool> on{testMode_ == 0, testMode_ == 1};
        float bottom = top;
        const int m = chips(ui, "mode", r.x + ui.s(14), top, r.right() - ui.s(14), {"Une zone", "Simuler un raid complet"}, on, bottom);
        if (m >= 0) testMode_ = m;
        top = bottom + ui.s(10);
    }
    testLayout_.mode = testMode_;
    if (testMode_ == 1) {
        ui.popId();
        drawSim({r.x, top, r.w, r.bottom() - top});
        return;
    }
    drawZoneTest({r.x, top, r.w, r.bottom() - top}, tested);
    ui.popId();
}

// The hub of a raid whose parts are chosen in it (its catalogue's « hub »), in the administrators' local test: defined with
// that hub's screen (this screen names no raid: everything comes from the catalogue).
std::unique_ptr<Scene> makeRaidHub(GameServices& g, const std::string& hub, RaidTestSetup test);

void AdminRaids::drawZoneTest(const Rect& r, const raid::CatalogEntry* tested) {
    UIContext& ui = g_.ui;
    // The parts of the raid tested, in their order (raid::Branch::ofParts: its branches, its worlds, its final route, its last
    // gigaboss's arena), then its hub when it has one (its local test: the parts chosen in it). Only this raid's.
    std::vector<const raid::Branch*> branches = tested ? raid::Branch::ofParts(tested->partIds) : std::vector<const raid::Branch*>{};
    if (branches.empty()) branches = raid::Branch::all();
    const bool hasHub = tested && !tested->hub.empty();
    std::vector<std::string> branchNames;
    for (const raid::Branch* x : branches) {
        const std::string n = tested ? tested->partName(x->part) : std::string();
        branchNames.push_back(n.empty() ? x->name : n);
    }
    if (hasHub) branchNames.push_back(tested->hubName.empty() ? tested->hub : tested->hubName);
    testBranch_ = std::clamp(testBranch_, 0, static_cast<int>(branchNames.size()) - 1);
    const bool atHub = hasHub && testBranch_ == static_cast<int>(branches.size());
    const raid::Branch* b = atHub ? nullptr : branches[static_cast<size_t>(testBranch_)];
    // Its zones, then its armories (2.75: before its zones; 2.78: before its lair), last in the list (their ids kept).
    std::vector<std::string> zoneNames;
    std::vector<int> zoneIds;
    int bossZone = 0;
    if (b) {
        for (const raid::ZoneInfo& z : b->zones) {
            zoneNames.push_back(std::to_string(z.id) + " · " + z.name + (z.boss ? " (" + b->gigaboss + ")" : ""));
            zoneIds.push_back(z.id);
            if (z.boss && bossZone == 0) bossZone = static_cast<int>(zoneNames.size()) - 1;
        }
        if (b->hasArmory()) {
            zoneNames.push_back("Vestiaire (choix des pouvoirs)");
            zoneIds.push_back(raid::RaidRun::kArmory);
        }
        if (b->hasLairArmory()) {
            zoneNames.push_back("Vestiaire de l'antre (choix des pouvoirs)");
            zoneIds.push_back(raid::kLairArmory);
        }
    } else {
        zoneNames.push_back("Le choix d'une partie (test local)");
        zoneIds.push_back(0);
    }
    if (testZone_ < 0 || testZone_ >= static_cast<int>(zoneNames.size())) testZone_ = bossZone;  // the gigaboss's fight by default
    const int zoneId = zoneIds[static_cast<size_t>(testZone_)];
    const bool armoryZone = zoneId == raid::RaidRun::kArmory || zoneId == raid::kLairArmory;
    const raid::ZoneRules* rules = b && !armoryZone ? b->zoneRules(zoneId) : nullptr;
    const bool giga = rules && rules->gigaboss.present;
    // Each setting on its row, one under the other, in a region that scrolls when the panel is too short (its focus followed);
    // two side by side only when both captions and values fit at half the width (measured), else each on the whole width.
    const float x = r.x + ui.s(14), w = r.w - ui.s(28) - ui.s(14), gap = ui.s(10), rowH = ui.s(44);  // the lane of the scroll bar kept
    const float half = (w - gap) * 0.5f;
    const Rect area{r.x, r.y, r.w - ui.s(14), r.h};
    testLayout_.area = area;
    testLayout_.branches = branchNames;
    testLayout_.zones = zoneNames;
    ui.beginScroll("zonescroll", area, testContent_);
    const float y0 = r.y - ui.scrollOffset();
    float y = y0;
    // The two rects of a pair of settings: side by side, else one under the other (y moved under them).
    auto pair = [&](bool sideBySide, Rect& a, Rect& b) {
        a = {x, y, sideBySide ? half : w, rowH};
        if (!sideBySide) y += rowH + gap;
        b = {sideBySide ? x + half + gap : x, y, sideBySide ? half : w, rowH};
        y += rowH + gap;
    };
    // The part and its zone: each on the whole width (their names are long).
    const int prevBranch = testBranch_;
    testCycle("branch", {x, y, w, rowH}, "Branche", testBranch_, branchNames);
    y += rowH + gap;
    if (testBranch_ != prevBranch) testZone_ = -1;
    testCycle("zone", {x, y, w, rowH}, "Zone", testZone_, zoneNames);
    y += rowH + gap;
    // 2.75: the simulated players only (the administrator is not counted): 0 (alone) to 7; seats = 1 + them.
    static const std::vector<std::string> kPlayers = {"0 (vous seul)", "1", "2", "3", "4", "5", "6", "7"};
    // 2.74 (phase 6): a heart of four phases; the gigaboss three; 2.134: a last gigaboss of seven (its routine says so).
    const bool heart = b && b->part == raid::kHeartPart;
    static const std::vector<std::string> kPhases = {"1", "2", "3"};
    static const std::vector<std::string> kHeartPhases = {"1", "2", "3", "4"};
    static const std::vector<std::string> kSevenPhases = {"1", "2", "3", "4", "5", "6", "7"};
    const bool seven = giga && rules->gigaboss.routine == "innomme";
    const std::vector<std::string>& phases = heart ? kHeartPhases : seven ? kSevenPhases : kPhases;
    testPhase_ = std::min(testPhase_, static_cast<int>(phases.size()) - 1);
    {
        const std::string playersCap = "Joueurs simulés (sans vous)", phaseCap = giga ? "Phase de départ" : "Phase (sans gigaboss)";
        Rect pr, ph;
        pair(cycleFits(ui, half, playersCap, kPlayers) && cycleFits(ui, half, phaseCap, phases), pr, ph);
        testCycle("players", pr, playersCap, testPlayers_, kPlayers);  // 2.77.3: said whom it counts
        const bool ro = ui.readOnly;
        ui.readOnly = !giga;
        testCycle("phase", ph, phaseCap, testPhase_, phases);
        ui.readOnly = ro;
    }
    if (heart) {
        // The parts simulated as fallen (their effects on the heart), and the relics. 2.83: its parts with a gigaboss and its
        // heart as the raid catalogue names them (bit p: the p-th of them).
        const std::vector<std::string> noParts;
        const std::vector<std::string>& parts = tested ? tested->gigabossParts : noParts;
        const int partCount = std::min(static_cast<int>(parts.size()), 31);
        const float th = ui.s(34), tgap = ui.s(6);
        const int perRow = 2;  // the label of a toggle needs its room beside the switch
        const float tw = (w - tgap * static_cast<float>(perRow - 1)) / static_cast<float>(perRow);
        const std::string heartName = tested ? tested->heartLabel : std::string();
        fit(ui, "Parties du titan simulées comme tombées (leurs effets sur " + heartName + ") :", {x, y + ui.s(10)}, 13, w, kDim);
        y += ui.s(22);
        for (int p = 0; p < partCount; ++p) {
            bool on = (testParts_ >> p) & 1u;
            const float px = x + static_cast<float>(p % perRow) * (tw + tgap), py = y + static_cast<float>(p / perRow) * (th + tgap);
            if (testToggle("part" + std::to_string(p), {px, py, tw, th}, parts[static_cast<size_t>(p)], on))
                testParts_ = on ? (testParts_ | (1u << p)) : (testParts_ & ~(1u << p));
        }
        y += static_cast<float>((partCount + perRow - 1) / perRow) * (th + tgap) + gap - tgap;
        static const std::vector<std::string> kRelics = {"0", "1", "2", "3", "4", "5", "6", "7"};
        testCycle("relics", {x, y, w, rowH}, "Reliques validées", testRelics_, kRelics);
        y += rowH + gap;
    }
    {
        // 2.77: the simulated players' level (their reaction time and precision), the whole width.
        static const std::vector<std::string> kSkills = {"Débutant", "Confirmé", "Expert"};
        testCycle("skill", {x, y, w, rowH}, "Niveau des joueurs simulés", testSkill_, kSkills);
        y += rowH + gap;
    }
    noteTest({x, y, w, rowH}, "Difficulté", AdminTestLayout::kRow);
    y = difficultyRow({x, y, w, rowH}) + gap;  // titan 13
    // 2.80: invited players (the test then goes through the server); a hub's local test invites nobody (its parts are each
    // launched from it, alone): a part chosen in « Branche » does.
    if (b) {
        // 2.144: the settings as the test's screen sends them (its lobby on the server follows them).
        raid::RelayedTestConfig c;
        c.branch = b->id;
        c.zone = zoneId;
        c.players = 1 + testPlayers_;
        c.startPhase = giga ? testPhase_ + 1 : 1;
        c.parts = testParts_;
        c.relics = testRelics_;
        c.skill = testSkill_;
        c.difficulty = testDifficulty_ + 1;
        c.invincible = g_.settings.gameplay.adminInvincible;
        c.botsInvincible = simBotsInvincible_;
        guests_->setConfig(c.mode(), c.toJson());
    }
    noteTest({x, y, w, rowH}, guestsRow({x, y, w, rowH}, false, !atHub), AdminTestLayout::kButton);
    y += rowH + gap;
    {
        // « Joueurs simulés invincibles »: a test's setting only (never in a real raid), as in « Simuler un raid complet ».
        const std::string invCap = "Invincible (admin) · non classé", botsCap = "Joueurs simulés invincibles";
        Rect a, c;
        pair(toggleFits(ui, half, invCap) && toggleFits(ui, half, botsCap), a, c);
        bool inv = g_.settings.gameplay.adminInvincible;
        if (testToggle("invincible", a, invCap, inv)) {
            g_.settings.gameplay.adminInvincible = inv;
            g_.saveSettings();
        }
        testToggle("botsinvincible", c, botsCap, simBotsInvincible_);
    }
    UIContext::ButtonStyle bs;
    bs.primary = true;
    // 2.144: the invited players who accepted, and those whose game is ready (the test may start before all are).
    const int accepted = guests_->acceptedCount();
    const std::string launch = accepted > 0 ? "Lancer le test · " + std::to_string(guests_->readyCount()) + "/" + std::to_string(accepted) + " prêts" : std::string("Lancer le test");
    bs.fontSize = ui.fitFont(launch, FontFace::Bold, 18, w - ui.s(24));
    noteTest({x, y, w, rowH}, launch, AdminTestLayout::kButton);
    if (cframe::button(ui, "launch", {x, y, w, rowH}, launch, bs)) {
        RaidTestSetup t;
        t.players = 1 + testPlayers_;  // 2.75: the administrator + the simulated players chosen
        t.invincible = g_.settings.gameplay.adminInvincible;
        t.botsInvincible = simBotsInvincible_;
        t.skill = testSkill_;  // 2.77
        t.difficulty = testDifficulty_ + 1;  // titan 13
        if (atHub) {
            // Raid 2: its hub in local (each part opened there is a zone's test with these settings).
            if (auto hub = makeRaidHub(g_, tested->hub, t)) g_.app.pushScene(std::move(hub));
        } else {
            t.branch = b->id;
            t.zone = zoneId;
            t.startPhase = giga ? testPhase_ + 1 : 1;
            t.parts = testParts_;  // 2.74 (phase 6): the heart's test only
            t.relics = testRelics_;
            t.guests = guests_->chosen();  // 2.80: invited with the launch (the test then goes through the server)
            const RaidTestGuests::Lobby lobby = guests_->handOver();  // 2.144: its lobby, launched by its screen
            t.lobby = {lobby.testId, lobby.mode, lobby.config, lobby.rev};
            g_.app.pushScene(makeRaidTest(g_, t));
        }
    }
    y += rowH + ui.s(6);
    const std::string skill = testSkill_ == 0 ? "réaction 0,3 s, 60 % de précision" : testSkill_ == 2 ? "réaction 0,05 s, toujours précis" : "réaction 0,15 s, 85 % de précision";
    const std::string text =
        atHub ? branchNames.back() + " en test local : chaque partie ouverte s'y joue comme le test d'une zone, vous et vos joueurs simulés (" + skill +
                    "), ses missions, ses embuscades et ses mini-boss, son portail et son vestiaire, jusqu'à son gardien. L'état de chaque partie "
                    "(missions faites, réparation) reste pour la session. Aucun rapport, ni classement, ni contribution, ni récompense."
              : std::string(guests_->active() > 0 ? "Avec des joueurs invités, par le serveur et sans rien compter : aucun rapport, ni classement, ni contribution, ni récompense. "
                                                  : "En local et seul : aucun rapport, ni consensus, ni état de branche, ni classement, ni contribution, ni récompense. ") +
                    "Les joueurs simulés jouent la zone eux-mêmes (" + skill + ") ; après 15 s sans commande, votre joueur passe en pilote automatique.";
    const float lineH = ui.s(18);
    testLayout_.lines = wrap(ui, text, FontFace::Body, 13, w, 40);
    testLayout_.text = {x, y, w, static_cast<float>(testLayout_.lines.size()) * lineH};
    y += drawLines(ui, testLayout_.lines, {x, y}, 13, lineH, kDim) + ui.s(10);
    ui.endScroll();
    testContent_ = y - y0;
    testLayout_.content = testContent_;
}

void AdminRaids::drawSim(const Rect& r, bool capture) {
    // 2.77: « Simuler un raid complet » — the whole clan raid in local: its parts (each one's armory first), their zones, then
    // its heart with every group. Nothing is ever sent. §41 (titan 16): its players spread over its groups as in a real raid
    // (the catalogue's « simulation »: one group per part, or groups of N complete spread over its parts).
    UIContext& ui = g_.ui;
    ui.pushId("sim");
    const raid::CatalogEntry* tested = testedRaid();
    const raid::SimRaid sr = raid::simRaidOf(tested ? tested->id : std::string());
    if (simPlayers_ < sr.minPlayers || simPlayers_ > sr.maxPlayers) simPlayers_ = sr.defaultPlayers;
    const float x = r.x + ui.s(14), w = r.w - ui.s(28) - ui.s(14), gap = ui.s(10), rowH = ui.s(44);  // the lane of the scroll bar kept
    const float half = (w - gap) * 0.5f;
    const Rect area{r.x, r.y, r.w - ui.s(14), r.h};
    testLayout_.area = area;
    std::vector<std::string> counts;
    for (int n = sr.minPlayers; n <= sr.maxPlayers; ++n) counts.push_back(std::to_string(n));
    static const std::vector<std::string> kSkills = {"Débutant", "Confirmé", "Expert"};
    static const std::vector<std::string> kSpeeds = {"×1 (temps réel)", "×2 (accéléré)", "×4 (accéléré)"};
    ui.beginScroll("simscroll", area, simContent_);
    const float y0 = r.y - ui.scrollOffset();
    float y = y0;
    // Each setting on the whole width (its caption has room).
    int pi = simPlayers_ - sr.minPlayers;
    testCycle("players", {x, y, w, rowH}, "Joueurs du raid (vous compris)", pi, counts);
    simPlayers_ = sr.minPlayers + std::clamp(pi, 0, static_cast<int>(counts.size()) - 1);
    y += rowH + ui.s(4);
    const std::vector<int> sizes = sr.groups(simPlayers_);
    const int large = sizes.empty() ? 1 : *std::max_element(sizes.begin(), sizes.end());
    const int small = sizes.empty() ? 1 : *std::min_element(sizes.begin(), sizes.end());
    const int groups = static_cast<int>(sizes.size()), parts = static_cast<int>(sr.parts.size());
    const std::string you = std::to_string(large - 1), all = std::to_string(groups);
    std::string shape;
    if (sr.groupSize <= 0) {
        const std::string each = small == large ? std::to_string(large) : std::to_string(small) + " ou " + std::to_string(large);
        shape = all + " groupes de " + each + " joueurs, un par branche · le vôtre : vous + " + you + (large - 1 > 1 ? " joueurs simulés" : " joueur simulé");
    } else if (small != large) {
        shape = all + " groupes de " + std::to_string(large) + " joueurs (le dernier : " + std::to_string(small) + "), répartis sur ses " + std::to_string(parts) +
                " parties · le vôtre : vous + " + you + " joueurs simulés";
    } else {
        shape = all + (groups > 1 ? " groupes de " : " groupe de ") + std::to_string(large) + " joueurs, répartis sur ses " + std::to_string(parts) +
                " parties · le vôtre : vous + " + you + " joueurs simulés";
    }
    fit(ui, shape, {x, y + ui.s(10)}, 14, w, kGold, FontFace::Bold);
    testLayout_.shape = {x, y, w, ui.s(20)};
    testLayout_.shapeText = shape;
    y += ui.s(20) + gap;
    testCycle("skill", {x, y, w, rowH}, "Niveau des joueurs simulés", testSkill_, kSkills);
    y += rowH + gap;
    noteTest({x, y, w, rowH}, "Difficulté", AdminTestLayout::kRow);
    y = difficultyRow({x, y, w, rowH}) + gap;  // titan 13
    testCycle("speed", {x, y, w, rowH}, "Vitesse des groupes non regardés", simSpeed_, kSpeeds);
    y += rowH + gap;
    {
        // Side by side when both captions fit at half the width (measured), else one under the other.
        const std::string invCap = "Invincible (admin) · non classé", botsCap = "Joueurs simulés invincibles";
        const bool sideBySide = toggleFits(ui, half, invCap) && toggleFits(ui, half, botsCap);
        bool inv = g_.settings.gameplay.adminInvincible;
        if (testToggle("invincible", {x, y, sideBySide ? half : w, rowH}, invCap, inv)) {
            g_.settings.gameplay.adminInvincible = inv;
            if (!capture) g_.saveSettings();
        }
        if (!sideBySide) y += rowH + gap;
        testToggle("botsinvincible", {sideBySide ? x + half + gap : x, y, sideBySide ? half : w, rowH}, botsCap, simBotsInvincible_);
        y += rowH + gap;
    }
    if (!capture) {
        // 2.144: the settings as the simulation's screen sends them (its lobby on the server follows them).
        raid::RelayedTestConfig c;
        c.fullRaid = true;
        c.raid = tested ? tested->id : c.raid;
        c.raidPlayers = simPlayers_;
        c.fullGroups = true;
        c.skill = testSkill_;
        c.difficulty = testDifficulty_ + 1;
        c.invincible = g_.settings.gameplay.adminInvincible;
        c.botsInvincible = simBotsInvincible_;
        guests_->setConfig(c.mode(), c.toJson());
        noteTest({x, y, w, rowH}, guestsRow({x, y, w, rowH}, true), AdminTestLayout::kButton);  // 2.80
        y += rowH + gap;
    }
    UIContext::ButtonStyle bs;
    bs.primary = true;
    // 2.144: the invited players who accepted, and those whose game is ready (the simulation may start before all are).
    const int accepted = capture ? 0 : guests_->acceptedCount();
    const std::string launch = accepted > 0 ? "Lancer la simulation · " + std::to_string(guests_->readyCount()) + "/" + std::to_string(accepted) + " prêts"
                                            : std::string("Lancer la simulation");
    bs.fontSize = std::max(ui.fitFont(launch, FontFace::Bold, 17, w - ui.s(20), 0.7f), 12.0f / ui.s(1.0f));
    noteTest({x, y, w, rowH}, launch, AdminTestLayout::kButton);
    if (cframe::button(ui, "launch", {x, y, w, rowH}, launch, bs) && !capture) {
        RaidSimSetup s;
        s.raid = tested ? tested->id : s.raid;
        s.players = simPlayers_;  // §41: the administrator's place counted
        s.fullGroups = true;
        s.skill = testSkill_;
        s.difficulty = testDifficulty_ + 1;  // titan 13
        s.background = simSpeed_ == 2 ? 4 : simSpeed_ == 1 ? 2 : 1;
        s.invincible = g_.settings.gameplay.adminInvincible;
        s.botsInvincible = simBotsInvincible_;
        s.guests = guests_->chosen();  // 2.80: invited with the launch, each in their group (the raid then ×1, by the server)
        const RaidTestGuests::Lobby lobby = guests_->handOver();  // 2.144: its lobby, launched by its screen
        s.lobby = {lobby.testId, lobby.mode, lobby.config, lobby.rev};
        g_.app.pushScene(makeRaidSim(g_, s));
    }
    y += rowH + ui.s(10);
    // What it is (its parts counted, its heart named by the raid catalogue), wrapped to the panel's width.
    const std::string heart = tested ? tested->heartLabel : std::string();
    const std::string text =
        sr.move ? "Ses " + std::to_string(parts) + " parties et toutes leurs zones, puis " + heart + " avec tous les groupes : " + std::to_string(simPlayers_) +
                      " joueurs en " + std::to_string(groups) + (groups > 1 ? " groupes, " : " groupe, ") + std::to_string(sr.minutes) +
                      " min pour vaincre. Un groupe dont la partie est finie va aider celle qui a le moins de groupes ; la vie de chaque gardien "
                      "est partagée par tous les groupes qui le combattent. Événements mondiaux, parties, zones terminées, contributions et défaite "
                      "comme dans un vrai raid. Rejoignez un autre groupe depuis la pause (vous y remplacez un joueur simulé : il garde sa taille) "
                      "ou regardez-le."
                : "Les " + std::to_string(parts) + " branches et toutes leurs zones (vestiaire compris), puis " + heart + " avec tous les groupes : " +
                      std::to_string(simPlayers_) + " joueurs en 7 groupes, un par branche, 60 min pour vaincre. "
                      "Événements mondiaux, carte du titan, zones terminées, contributions, groupes en attente, remplacements et défaite comme "
                      "dans un vrai raid. Rejoignez un autre groupe depuis la pause (vous y remplacez un joueur simulé : il garde sa taille) "
                      "ou regardez-le.";
    const float lineH = ui.s(18);
    testLayout_.lines = wrap(ui, text, FontFace::Body, 13, w, 40);
    testLayout_.text = {x, y, w, static_cast<float>(testLayout_.lines.size()) * lineH};
    y += drawLines(ui, testLayout_.lines, {x, y}, 13, lineH, kDim) + ui.s(6);
    const std::string banner = !capture && guests_->active() > 0 ? "TEST EN LIGNE — avec les joueurs invités, par le serveur : aucun résultat, aucune récompense."
                                                                 : "TEST LOCAL — rien n'est envoyé : aucun appel réseau, aucun résultat, aucune récompense.";
    fit(ui, banner, {x, y + ui.s(10)}, 13, w, kGold, FontFace::Bold);
    y += ui.s(26);
    ui.endScroll();
    simContent_ = y - y0;
    testLayout_.content = simContent_;
    ui.popId();
}

float AdminRaids::difficultyRow(const Rect& row) {
    UIContext& ui = g_.ui;
    static const std::vector<std::string> kLevels = {"1 / 5", "2 / 5", "3 / 5", "4 / 5", "5 / 5"};
    ui.cycle("difficulty", row, "Difficulté", testDifficulty_, kLevels);
    testDifficulty_ = std::clamp(testDifficulty_, 0, 4);
    // What it changes, under it (one line, fitted to the width).
    const float y = row.bottom() + ui.s(4);
    fit(ui, raids::difficultyEffects(testDifficulty_ + 1), {row.x, y + ui.s(9)}, 13, row.w, kDim);
    return y + ui.s(18);
}

void AdminRaids::drawForm(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    raids::Event cur;
    for (const Json& e : events_)
        if (jstr(e, "id") == selected_) cur = raids::parseEvent(e);
    const bool editing = !selected_.empty() && cur.valid;
    const int64_t now = nowUtc(skew_);
    const raids::State st = editing ? raids::stateAt(cur, now) : raids::State::Draft;
    const std::string title = !editing ? "PROGRAMMER UN ÉVÉNEMENT MONDIAL" : !cur.published ? "BROUILLON · ÉVÉNEMENT MONDIAL" : "ÉVÉNEMENT MONDIAL · " + raids::stateLabel(st);
    const float top = section(ui, r, title, kPeach);
    const float x = r.x + ui.s(16), w = r.w - ui.s(32), right = x + w;
    const float labelW = std::min(ui.s(200), w * 0.38f), fx = x + labelW + ui.s(10), fw = right - fx;
    const float rowH = ui.s(56);
    const bool locked = editing && (st == raids::State::Running || st == raids::State::Finished || st == raids::State::Cancelled);
    // The buttons under the form, one row each sharing its width: « Nouvel événement » and the save; a draft's « Valider la
    // carte » and its publication, or an upcoming event's registrations; §52: « Supprimer l'événement… » (any event selected),
    // disabled while it may not be deleted, its reason under it (wrapped to the form's width, measured here).
    const raids::Deletion del = editing ? raids::deletionOf(cur, parsedEvents(events_), now) : raids::Deletion{};
    const bool middleRow = editing && (!cur.published || !locked);
    const int rows = editing && middleRow ? 3 : 2;
    float reasonSize = 13.0f;
    std::vector<std::string> reasonLines;
    if (editing && !del.allowed) {
        reasonLines = wrap(ui, del.reason, FontFace::Body, reasonSize, w, 3);
        if (reasonLines.size() > 2) {
            reasonSize = 12.0f;
            reasonLines = wrap(ui, del.reason, FontFace::Body, reasonSize, w, 2);
        }
    }
    const float reasonLineH = ui.s(reasonSize + 5.0f);
    const float reasonH = reasonLines.empty() ? 0.0f : ui.s(4) + static_cast<float>(reasonLines.size()) * reasonLineH;
    const float rowsH = static_cast<float>(rows) * ui.s(44) + static_cast<float>(rows - 1) * ui.s(10) + reasonH;
    const float buttonsH = rowsH + ui.s(18), previewH = ui.s(104);
    const Rect fields{x, top, w + ui.s(10), r.bottom() - ui.s(14) - buttonsH - previewH - top};
    // 2.83: the raid (its list, each raid of the catalogue with its icon; open, it pushes the form down), its
    // poster, then the form; its formats and difficulty range are the raid's.
    const auto& cat = raid::catalog();
    const raid::CatalogEntry* raidE = formRaid();
    std::vector<std::string> raidNames;
    for (const raid::CatalogEntry& e : cat) raidNames.push_back(e.title);
    const float listH = raidOpen_ ? static_cast<float>(cat.size()) * (ui.s(4) + std::max(ui.s(36), ui.s(44) - ui.s(8))) : 0.0f;
    const float posterH = raidE ? layoutRaidPoster(ui, {x, 0.0f, w, 0.0f}, *raidE).height + ui.s(12) : 0.0f;
    // Titan 13: what the difficulty chosen changes, wrapped under its row (measured here: the scroll's height).
    const int formDifficulty = (raidE ? raidE->difficultyMin : 1) + difficultyIdx_;
    const std::vector<std::string> effects = wrap(ui, raids::difficultyEffects(formDifficulty), FontFace::Body, 14, w, 3);
    const float effectsH = static_cast<float>(effects.size()) * ui.s(19) + ui.s(10);
    const float contentH = 10 * rowH + listH + posterH + effectsH;
    ui.beginScroll("fields", fields, contentH);
    float y = fields.y - ui.scrollOffset();
    auto label = [&](const std::string& t) { fit(ui, t, {x, y + rowH * 0.5f}, 15, labelW, kDim); };
    const bool ro = ui.readOnly;
    ui.readOnly = locked;
    layout_.form = r;
    layout_.fields = fields;
    layout_.labelW = labelW;
    layout_.plates.clear();
    layout_.buttons.clear();
    layout_.deleteReason.clear();
    layout_.deleteButton = {};
    layout_.deleteEnabled = false;
    layout_.plateLabels.clear();
    layout_.plateFonts.clear();
    layout_.poster = RaidPosterLayout{};
    label("Raid");
    {
        layout_.raidBox = {fx, y + ui.s(6), fw, ui.s(44)};
        int idx = raidIdx_;
        const float under = dropdown(ui, "raid", layout_.raidBox, "", raidNames, idx, raidOpen_,
                                     [&](int i, const Rect& ir) { drawIcon(&cat[static_cast<size_t>(i)], ir); });
        if (idx != raidIdx_ && !locked) setRaid(idx);
        y = std::max(y + rowH, under + ui.s(8));
    }
    if (raidE) {
        layout_.poster = layoutRaidPoster(ui, {x, y, w, 0.0f}, *raidE);
        drawPoster(layout_.poster, *raidE);
        y += layout_.poster.height + ui.s(12);
    }
    label("Format");
    if (raidE && !raidE->formats.empty()) {
        // One plate per format of the raid, each label measured into its plate.
        const size_t n = raidE->formats.size();
        const float bw = (fw - static_cast<float>(n - 1) * ui.s(8)) / static_cast<float>(n);
        for (size_t i = 0; i < n; ++i) {
            const raid::CatalogFormat& f = raidE->formats[i];
            UIContext::ButtonStyle st2;
            st2.small = true;
            st2.selected = formatIdx_ == static_cast<int>(i);
            st2.fontSize = ui.fitFont(f.name, FontFace::Bold, 17, bw - ui.s(20), 0.6f);
            const Rect plate{fx + static_cast<float>(i) * (bw + ui.s(8)), y + ui.s(6), bw, ui.s(44)};
            layout_.plates.push_back(plate);
            layout_.plateLabels.push_back(f.name);
            layout_.plateFonts.push_back(st2.fontSize);
            if (cframe::button(ui, "format/" + f.id, plate, f.name, st2) && !locked) formatIdx_ = static_cast<int>(i);
        }
    }
    y += rowH;
    label("Début (votre heure)");
    {
        const float dw = fw * 0.58f;
        ui.textField("date", {fx, y + ui.s(6), dw, ui.s(44)}, date_, "21/11/2026", 10);
        ui.textField("clock", {fx + dw + ui.s(8), y + ui.s(6), fw - dw - ui.s(8), ui.s(44)}, clock_, "21:00", 5);
    }
    y += rowH;
    std::vector<std::string> locks;
    for (int m : kLocks) locks.push_back(std::to_string(m) + " min avant le début");
    ui.cycle("lock", {x, y + ui.s(4), w, ui.s(48)}, "Verrouillage des inscriptions", lockIdx_, locks);
    lockIdx_ = std::clamp(lockIdx_, 0, 4);
    y += rowH;
    ui.toggle("open", {x, y + ui.s(4), w, ui.s(48)}, "Inscriptions ouvertes", open_);
    y += rowH;
    label("Joueurs maximum (0 : illimité)");
    ui.numberField("capacity", {fx, y + ui.s(6), std::min(fw, ui.s(240)), ui.s(44)}, capacity_, 10.0f, 0.0f, 100000.0f, "%.0f");
    y += rowH;
    label("Joueurs par clan (1 à 100)");  // §44: a clan counts up to 100 members (56 in play, the others wait)
    ui.numberField("clancap", {fx, y + ui.s(6), std::min(fw, ui.s(240)), ui.s(44)}, clanCapacity_, 1.0f, 1.0f, 100.0f, "%.0f");
    y += rowH;
    {
        // 2.83: the raid's difficulty range (« 3 / 5 »).
        const int dMin = raidE ? raidE->difficultyMin : 1, dMax = raidE ? raidE->difficultyMax : 1;
        std::vector<std::string> levels;
        for (int d = dMin; d <= dMax; ++d) levels.push_back(std::to_string(d) + " / " + std::to_string(dMax));
        ui.cycle("difficulty", {x, y + ui.s(4), w, ui.s(48)}, "Difficulté", difficultyIdx_, levels);
        difficultyIdx_ = std::clamp(difficultyIdx_, 0, dMax - dMin);
    }
    y += rowH;
    // Titan 13: what it changes (the lines measured above), under its row.
    drawLines(ui, effects, {x, y}, 14, ui.s(19), kDim);
    y += effectsH;
    // 2.69: the late arrivals: a newcomer may still enter play this long after the start.
    {
        std::vector<std::string> lates;
        for (int m : kLate) lates.push_back(lateLabel(m));
        ui.cycle("late", {x, y + ui.s(4), w, ui.s(48)}, "Arrivée en retard", lateIdx_, lates);
        lateIdx_ = std::clamp(lateIdx_, 0, 4);
    }
    y += rowH;
    label("Récompenses (texte)");
    ui.textField("rewards", {fx, y + ui.s(6), fw, ui.s(44)}, rewards_, "Vide : le texte du raid", raids::kMaxRewardsText);
    ui.readOnly = ro;
    ui.endScroll();

    // The start: read in this computer's zone, sent in UTC, previewed in several zones.
    std::string problem;
    int64_t utc = 0;
    int yy = 0, mo = 0, dd = 0, hh = 0, mi = 0;
    if (!raids::parseDate(date_, yy, mo, dd)) problem = "Date attendue : JJ/MM/AAAA.";
    else if (!raids::parseClock(clock_, hh, mi)) problem = "Heure attendue : HH:MM.";
    else {
        raids::Civil wall;
        wall.year = yy;
        wall.month = mo;
        wall.day = dd;
        wall.hour = hh;
        wall.minute = mi;
        utc = raids::fromSystemLocal(wall);
    }
    const Json body = formJson(utc);
    Json changes = Json::object();
    if (editing && saved_.is_object())
        for (auto it = body.begin(); it != body.end(); ++it)
            if (!saved_.contains(it.key()) || saved_[it.key()] != it.value()) changes[it.key()] = it.value();
    const bool startChanged = !editing || changes.contains("starts_at");
    if (problem.empty() && startChanged) {
        const int lead = std::max(raids::kMinAheadMinutes, kLocks[lockIdx_] + 5);
        if (utc < now + 60LL * lead) problem = "Au moins " + std::to_string(lead) + " minutes à l'avance.";
        else if (utc > now + 365LL * 86400) problem = "Au plus un an à l'avance.";
    }
    const float py = fields.bottom() + ui.s(8);
    const Rect prev{x, py, w, previewH - ui.s(14)};
    layout_.preview = prev;
    art.panel(prev, ui.s(10), Color{13, 18, 38, 255});
    art.rim(prev, ui.s(10), kBorder, ui.s(1));
    std::string text;
    if (!problem.empty()) text = problem;
    else {
        std::string zones;
        for (const raids::Zone& z : raids::previewZones()) {
            const raids::Civil c = raids::toLocal(utc, z);
            zones += (zones.empty() ? "" : " · ") + z.name + " " + raids::weekdayShort(c.weekday) + " " + raids::hhmm(c);
        }
        text = "Enregistré en UTC : " + raids::isoUtc(utc) + ". Aperçu des heures locales : " + zones +
               ". Le changement d'heure est calculé par le jeu de chaque joueur.";
    }
    drawLines(ui, wrap(ui, text, FontFace::Body, 13, prev.w - ui.s(20), static_cast<int>((prev.h - ui.s(12)) / ui.s(18))), {prev.x + ui.s(10), prev.y + ui.s(6)}, 13,
              ui.s(18), problem.empty() ? kDim : ui.theme().danger);

    // The buttons (their rows measured above).
    const float by0 = r.bottom() - ui.s(14) - rowsH;
    const float by1 = by0, by2 = by0 + ui.s(54);
    const float half = (w - ui.s(10)) * 0.5f;
    auto button = [&](const char* id, const Rect& b, const std::string& label, const UIContext::ButtonStyle& bs) {
        layout_.buttons.push_back(b);
        return cframe::button(ui, id, b, label, bs);
    };
    UIContext::ButtonStyle plain;
    plain.small = true;
    plain.enabled = !busy_;
    if (button("new", {x, by1, half, ui.s(44)}, "Nouvel événement", plain)) clearForm();
    UIContext::ButtonStyle saveSt = plain;
    saveSt.primary = !editing;
    saveSt.enabled = !busy_ && raidE && problem.empty() && !locked && (!editing || !changes.empty());
    if (button("save", {x + half + ui.s(10), by1, half, ui.s(44)}, editing ? "Enregistrer les changements" : "Créer le brouillon", saveSt))
        save(editing ? changes : body);
    if (editing && !cur.published) {
        // 2.69: « Valider la carte » (the server checks the titan's catalogs; publishing needs a valid map).
        UIContext::ButtonStyle check = plain;
        if (button("validate", {x, by2, half, ui.s(44)}, "Valider la carte", check)) action("/validate-map", Json::object(), "");
        UIContext::ButtonStyle pub = plain;
        pub.primary = true;
        pub.enabled = !busy_ && changes.empty() && st == raids::State::Draft && now < cur.lockAt;
        if (button("publish", {x + half + ui.s(10), by2, half, ui.s(44)}, changes.empty() ? "Publier et notifier tous les clans" : "Enregistrez avant de publier", pub)) {
            busy_ = true;
            g_.online.send("POST", "/api/v1/admin/raids/" + selected_ + "/publish", Json::object(), OnlineService::guard(life_, [this](const ApiResult& res) {
                               busy_ = false;
                               if (lostRole_(res)) return;
                               if (!res.ok) return say_(res.message, true);
                               const int n = jget<int>(res.data, "notified", 0);
                               say_("Événement publié : " + plural(n, "joueur prévenu", "joueurs prévenus") + " (inscrit au Journal).", false);
                               load();
                           }));
        }
    } else if (editing && !locked) {
        UIContext::ButtonStyle tog = plain;
        tog.enabled = !busy_ && changes.empty();
        if (button("toggle", {x, by2, w, ui.s(44)}, cur.registrationOpen ? "Fermer les inscriptions" : "Ouvrir les inscriptions", tog))
            save({{"registration_open", !cur.registrationOpen}});
    }
    if (editing) {
        // §52: « Supprimer l'événement… » (its confirmation says what it does in this state), on the last row.
        const Rect db{x, by0 + static_cast<float>(rows - 1) * ui.s(54), w, ui.s(44)};
        UIContext::ButtonStyle dst = plain;
        dst.danger = true;
        dst.enabled = !busy_ && del.allowed;
        layout_.deleteButton = db;
        layout_.deleteEnabled = dst.enabled;
        if (button("delete", db, "Supprimer l'événement…", dst)) askDelete();
        drawLines(ui, reasonLines, {x, db.bottom() + ui.s(4)}, reasonSize, reasonLineH, kDim);
        for (size_t i = 0; i < reasonLines.size(); ++i)
            layout_.deleteReason.push_back({{x, db.bottom() + ui.s(4) + static_cast<float>(i) * reasonLineH, w, reasonLineH}, reasonLines[i], reasonSize, FontFace::Body, true});
    }
}

void AdminRaids::drawList(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const float top = section(ui, r, "ÉVÉNEMENTS MONDIAUX", kSky);
    const Rect list{r.x + ui.s(14), top, r.w - ui.s(20), r.bottom() - ui.s(12) - top};
    if (events_.empty()) {
        fit(ui, loaded_ ? "Aucun événement mondial pour l'instant : programmez-en un à gauche." : "Chargement…", {list.x, list.y + ui.s(14)}, 15, list.w - ui.s(10), kDim);
        return;
    }
    const int64_t now = nowUtc(skew_);
    const float rowH = ui.s(52), gap = ui.s(6);
    ui.beginScroll("events", list, static_cast<float>(events_.size()) * (rowH + gap));
    float ry = list.y - ui.scrollOffset();
    for (const Json& j : events_) {
        const raids::Event e = raids::parseEvent(j);
        const Rect row{list.x, ry, list.w - ui.s(14), rowH};
        ry += rowH + gap;
        if (!e.valid || row.bottom() < list.y || row.y > list.bottom()) continue;
        bool hover = false;
        if (ui.hotspot("ev/" + e.id, row, &hover)) select(j);
        const bool sel = e.id == selected_;
        art.panel(row, ui.s(9), sel ? Color{58, 28, 34, 245} : hover ? Color{34, 44, 92, 245} : kCard);
        if (sel) art.rim(row, ui.s(9), kOrange, ui.s(1.5f));
        const raids::State st = raids::stateAt(e, now);
        const std::string sl = raids::stateLabel(st);
        const float pw = textW(ui, sl, 13, FontFace::Bold) + ui.s(22);
        pill(ui, row.right() - ui.s(10) - pw, row.center().y, sl, stateFill(st), stateText(st), row.right(), 13);
        const std::string count = plural(e.clans, "clan", "clans") + " · " + plural(e.players, "joueur", "joueurs");
        const float cw = std::min(textW(ui, count, 13), (row.w - pw) * 0.35f);
        fit(ui, count, {row.right() - ui.s(22) - pw, row.center().y}, 13, cw, kDim, FontFace::Body, Align::Right);
        // 2.83: its raid's icon, then « date · Raid — Format » (the raid catalogue's names; the server's otherwise).
        const raid::CatalogEntry* re = raid::findRaid(e.raid);
        const float is = rowH - ui.s(16);
        drawIcon(re, {row.x + ui.s(10), row.center().y - is * 0.5f, is, is});
        const float tx = row.x + ui.s(10) + is + ui.s(10);
        const std::string what = (re ? re->name : e.name) + " — " + (re && re->formatIndex(e.format) >= 0 ? re->formatName(e.format) : raids::formatLabel(e.format));
        fit(ui, whenShort(e.startsAt) + " · " + what, {tx, row.center().y}, 15, row.right() - ui.s(34) - pw - cw - tx, kText, FontFace::Bold);
    }
    ui.endScroll();
}

void AdminRaids::drawDetail(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    raids::Event e = raids::parseEvent(at(detail_, "event"));
    const std::string title = e.valid && e.id == selected_ ? "INSCRIPTIONS · " + whenShort(e.startsAt) : "INSCRIPTIONS";
    const float top = section(ui, r, title, kSky);
    const float x = r.x + ui.s(14), w = r.w - ui.s(28);
    const auto note = wrap(ui, "Les chiffres du combat (joueurs en jeu, instances, gigaboss, reconnexions, rapports refusés, journal) sont dans l'onglet « En direct ».",
                           FontFace::Body, 13, w, 3);
    const float noteH = static_cast<float>(note.size()) * ui.s(18);
    drawLines(ui, note, {x, r.bottom() - ui.s(12) - noteH}, 13, ui.s(18), kDim);
    if (!e.valid || e.id != selected_) {
        fit(ui, "Choisissez un événement pour voir ses inscriptions.", {x, top + ui.s(14)}, 15, w, kDim);
        return;
    }
    // Three figures, then the clans.
    const float tw = (w - 2 * ui.s(10)) / 3.0f, th = ui.s(70);
    const std::string vals[3] = {std::to_string(e.clans), std::to_string(e.players), e.capacity > 0 ? std::to_string(e.capacity) : std::string("illimitées")};
    const char* caps[3] = {"Clans inscrits", "Joueurs inscrits", "Places"};
    for (int i = 0; i < 3; ++i) {
        const Rect t{x + static_cast<float>(i) * (tw + ui.s(10)), top, tw, th};
        art.panel(t, ui.s(10), Color{13, 18, 38, 255});
        fit(ui, caps[i], {t.x + ui.s(10), t.y + ui.s(18)}, 12, t.w - ui.s(20), kDim);
        fit(ui, vals[i], {t.x + ui.s(10), t.y + ui.s(46)}, 20, t.w - ui.s(20), kText, FontFace::Title);
    }
    const Rect list{x, top + th + ui.s(12), w + ui.s(6), r.bottom() - ui.s(18) - noteH - (top + th + ui.s(12))};
    const Json& cl = at(detail_, "clans");
    if (!cl.is_array() || cl.empty()) {
        fit(ui, "Aucun clan inscrit pour l'instant.", {x, list.y + ui.s(14)}, 15, w, kDim);
        return;
    }
    const float rowH = ui.s(30);
    ui.beginScroll("clans", list, static_cast<float>(cl.size()) * rowH);
    float ry = list.y - ui.scrollOffset();
    for (const Json& c : cl) {
        const float cy = ry + rowH * 0.5f;
        ry += rowH;
        if (cy < list.y || cy > list.bottom()) continue;
        const std::string n = plural(jget<int>(c, "players", 0), "inscrit", "inscrits");
        const float nw = fit(ui, n, {x + w - ui.s(8), cy}, 14, w * 0.25f, kGold, FontFace::Bold, Align::Right).x;
        const std::string leader = jstr(c, "leader");
        const float lw = leader.empty() ? 0.0f : std::min(textW(ui, "chef : " + leader, 13), w * 0.3f);
        if (!leader.empty()) fit(ui, "chef : " + leader, {x + w - ui.s(20) - nw, cy}, 13, lw, kDim, FontFace::Body, Align::Right);
        fit(ui, clans::tagged(jstr(c, "name"), jstr(c, "tag")), {x, cy}, 14, w - nw - lw - ui.s(36), kText, FontFace::Body, Align::Left, true);
    }
    ui.endScroll();
}

void AdminRaids::drawModal() {
    // The confirmation of an action on the selected event: delete it (§52: what it does in its state), suspend it
    // (2.69), or open a catch-up session after it (2.69). Each one goes to the Journal; the server checks the role.
    // 2.80: or the window of the players invited to the next test.
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    if (guests_->isOpen()) {
        guests_->update(g_.app.frameTime() / 1000.0f);
        guests_->draw();
        return;
    }
    const raids::Event cur = eventOf(events_, selected_);
    if (!cur.valid) {  // no longer in the list (deleted meanwhile)
        confirm_ = false;
        return;
    }
    ui.dim(Color{2, 4, 12, 175});
    const float w = std::min(ui.screenW() - ui.s(40), ui.s(680)), tw = w - ui.s(60);
    const bool deleteKind = confirmKind_ == Confirm::Delete, suspendKind = confirmKind_ == Confirm::Suspend;
    const raids::Deletion del = raids::deletionOf(cur, parsedEvents(events_), nowUtc(skew_));
    const std::string title = deleteKind ? "Supprimer l'événement" : suspendKind ? "Suspendre l'événement" : "Session de rattrapage";
    // Its texts, each wrapped to the window's width: paragraphs, and (§52) the notification the registered players receive.
    struct Block {
        std::vector<std::string> lines;
        float size = 16.0f, lineH = 22.0f;
        FontFace face = FontFace::Body;
        Color color;
        bool quote = false;
    };
    std::vector<Block> blocks;
    auto para = [&](const std::string& t, Color c, int maxLines = 4) { blocks.push_back({wrap(ui, t, FontFace::Body, 16, tw, maxLines), 16.0f, 22.0f, FontFace::Body, c, false}); };
    const Color dim = ui.theme().textDim;
    if (deleteKind) {
        switch (del.kind) {
            case raids::Deletion::Kind::Draft:
                para("Ce brouillon n'a jamais été publié : il est supprimé aussitôt et personne n'est prévenu.", dim);
                break;
            case raids::Deletion::Kind::Upcoming:
                para("L'événement n'a pas commencé : il est supprimé avec ses inscriptions, ses groupes, ses invitations et ses rappels programmés.", dim);
                para("Inscrits à cet instant : " + plural(cur.players, "joueur", "joueurs") + " · " + plural(cur.clans, "clan", "clans"), dim, 2);
                para("Chaque joueur inscrit et le chef de chaque clan inscrit reçoivent cette notification :", dim);
                blocks.push_back({wrap(ui, raids::cancelledNotice(cur), FontFace::Bold, 15, tw - ui.s(24), 2), 15.0f, 21.0f, FontFace::Bold, kText, true});
                break;
            case raids::Deletion::Kind::Finished:
                para("L'événement est terminé : il disparaît des listes et de l'historique des clans. Personne n'est prévenu.", dim);
                para("Les récompenses et les statistiques déjà accordées aux joueurs restent acquises.", kText);
                if (del.catchups > 0)
                    para(del.catchups > 1 ? std::to_string(del.catchups) + " sessions de rattrapage de cet événement sont supprimées avec lui."
                                          : std::string("Sa session de rattrapage est supprimée avec lui."),
                         dim);
                break;
            default:  // in progress, its results being validated, a catch-up session of it in progress: refused
                para(del.reason, ui.theme().danger);
                break;
        }
        para("Le Journal garde la trace de la suppression.", dim, 2);
    } else if (suspendKind)
        para("Suspendre cet événement ? Plus personne n'entre en jeu et aucun rapport n'est accepté jusqu'à la reprise ; le temps suspendu est rendu à "
             "l'événement. Les inscrits sont prévenus ; le Journal garde la trace.",
             dim, 5);
    else
        para("Ouvrir une session de rattrapage ? Les joueurs absents découvrent le raid avec ses propres instances et gagnent des versions argentées ; le "
             "résultat officiel de l'événement ne change jamais. Tous les clans sont prévenus ; le Journal garde la trace.",
             dim, 5);
    const float gap = ui.s(8), quotePad = ui.s(10);
    float introH = 0.0f;
    for (const Block& bl : blocks)
        introH += static_cast<float>(bl.lines.size()) * ui.s(bl.lineH) + (bl.quote ? 2.0f * quotePad : 0.0f) + gap;
    const float h = ui.s(80) + introH + ui.s(8) + ui.s(76) + ui.s(44) + ui.s(76);
    const Rect box{(ui.screenW() - w) * 0.5f, (ui.screenH() - h) * 0.5f, w, h};
    cframe::panel(ui, box, true, 18);
    art.rim(box, ui.s(18), confirmKind_ == Confirm::Catchup ? kSky : ui.theme().danger, ui.s(1.5f));
    layout_.modal = box;
    layout_.modalTexts.clear();
    layout_.modalBoxes.clear();
    ui.pushId("admin/raids/modal");
    const float x = box.x + ui.s(30);
    const float titleSize = ui.fitFont(title, FontFace::Title, 26, tw, 0.75f);  // as fit() draws it
    fit(ui, title, {x, box.y + ui.s(40)}, 26, tw, kText, FontFace::Title);
    layout_.modalTexts.push_back({{x, box.y + ui.s(40) - ui.s(titleSize) * 0.5f, tw, ui.s(titleSize)}, title, titleSize, FontFace::Title, false});
    float y = box.y + ui.s(70) - ui.s(11);  // the first line's top (its middle 70 under the box's top, as before)
    for (const Block& bl : blocks) {
        const float lh = ui.s(bl.lineH), bh = static_cast<float>(bl.lines.size()) * lh;
        float lx = x, ly = y;
        if (bl.quote) {
            const Rect q{x, y, tw, bh + 2.0f * quotePad};
            art.panel(q, ui.s(10), Color{13, 18, 38, 255});
            art.rim(q, ui.s(10), ui.theme().danger, ui.s(1));
            layout_.modalBoxes.push_back(q);
            lx += ui.s(12);
            ly += quotePad;
        }
        drawLines(ui, bl.lines, {lx, ly}, bl.size, lh, bl.color, bl.face);
        for (size_t i = 0; i < bl.lines.size(); ++i)
            layout_.modalTexts.push_back({{lx, ly + static_cast<float>(i) * lh, bl.quote ? tw - ui.s(24) : tw, lh}, bl.lines[i], bl.size, bl.face, true});
        y += bh + (bl.quote ? 2.0f * quotePad : 0.0f) + gap;
    }
    y += ui.s(8);
    if (confirmKind_ == Confirm::Catchup) {
        std::vector<std::string> days;
        for (int d : kCatchupDays) days.push_back(std::to_string(d) + (d > 1 ? " jours" : " jour"));
        ui.cycle("days", {x, y + ui.s(16), tw, ui.s(48)}, "Durée de la session", catchupIdx_, days);
        catchupIdx_ = std::clamp(catchupIdx_, 0, 4);
        layout_.modalBoxes.push_back({x, y + ui.s(16), tw, ui.s(48)});
    } else {
        const std::string caption = "Motif (facultatif, gardé au Journal)";
        fit(ui, caption, {x, y + ui.s(10)}, 15, tw, dim);
        layout_.modalTexts.push_back({{x, y + ui.s(10) - ui.s(7.5f), tw, ui.s(15)}, caption, 15.0f, FontFace::Body, false});
        ui.textField("reason", {x, y + ui.s(24), tw, ui.s(44)}, reason_, deleteKind ? "Erreur d'horaire, événement de test…" : "Désynchronisation, triche signalée…",
                     200);
        layout_.modalBoxes.push_back({x, y + ui.s(24), tw, ui.s(44)});
    }
    y += ui.s(76);
    // The server's refusal (the event changed meanwhile…), on two lines at most.
    const std::vector<std::string> error = wrap(ui, confirmError_, FontFace::Body, 14, tw, 2);
    drawLines(ui, error, {x, y + ui.s(2)}, 14, ui.s(19), ui.theme().danger);
    for (size_t i = 0; i < error.size(); ++i)
        layout_.modalTexts.push_back({{x, y + ui.s(2) + static_cast<float>(i) * ui.s(19), tw, ui.s(19)}, error[i], 14.0f, FontFace::Body, true});
    const float by = box.bottom() - ui.s(66);
    UIContext::ButtonStyle ok;
    ok.danger = confirmKind_ != Confirm::Catchup;
    ok.primary = confirmKind_ == Confirm::Catchup;
    ok.enabled = !busy_ && (!deleteKind || del.allowed);
    const std::string okLabel = deleteKind ? "Supprimer l'événement" : suspendKind ? "Suspendre" : "Ouvrir la session";
    const float okW = std::min(textW(ui, okLabel, 17, FontFace::Bold) + ui.s(44), tw * 0.55f);
    const float cW = std::min(textW(ui, "Garder", 17, FontFace::Bold) + ui.s(44), tw * 0.4f);
    const Rect okR{box.right() - ui.s(30) - okW, by, okW, ui.s(48)}, keepR{box.right() - ui.s(30) - okW - ui.s(12) - cW, by, cW, ui.s(48)};
    layout_.modalBoxes.push_back(okR);
    layout_.modalBoxes.push_back(keepR);
    const bool go = cframe::button(ui, "ok", okR, okLabel, ok);
    const bool keep = cframe::button(ui, "keep", keepR, "Garder") || (ui.backPressed() && !ui.editingText());
    ui.popId();
    if (keep) {
        confirm_ = false;
        return;
    }
    if (!go || busy_ || !ok.enabled) return;
    Json body = Json::object();
    if (confirmKind_ != Confirm::Catchup && !clans::cleanName(reason_).empty()) body["reason"] = clans::cleanName(reason_);
    if (suspendKind) return action("/suspend", body, "Événement suspendu : les inscrits sont prévenus, rien ne compte jusqu'à la reprise (inscrit au Journal).");
    if (confirmKind_ == Confirm::Catchup) {
        body["days"] = kCatchupDays[catchupIdx_];
        return action("/catchup", body, "Session de rattrapage ouverte : tous les clans sont prévenus (inscrit au Journal).");
    }
    deleteSelected(body);
}

namespace {

/// 2.77, captures for the documentation (headless only, docs/BUILDING.md): the settings of « Simuler un
/// raid complet » as ADMINISTRATION › Raids › Tester le raid shows them (no account: nothing is launched).
class RaidSimMenuScene : public Scene {
public:
    explicit RaidSimMenuScene(GameServices& g)
        : g_(g), raids_(g, [](const std::string&, bool) {}, [](const ApiResult&) { return false; }) {}
    void onEnter() override { bg_.init(g_); }
    void update(float dt) override { bg_.update(dt); }
    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        bg_.render(g_, 0.6f);
        const float w = std::min(ui.s(760), ui.screenW() - ui.s(40)), h = std::min(ui.s(600), ui.screenH() - ui.s(40));
        const Rect r{(ui.screenW() - w) * 0.5f, (ui.screenH() - h) * 0.5f, w, h};
        const float top = section(ui, r, "SIMULER UN RAID COMPLET (TESTER LE RAID)", kGold);
        raids_.drawSim({r.x, top, r.w, r.bottom() - ui.s(12) - top}, true);
        const bool back = ui.backPressed();
        ui.end();
        if (back) g_.app.popScene();
    }

private:
    GameServices& g_;
    cframe::Backdrop bg_;
    AdminRaids raids_;
};

}  // namespace

std::unique_ptr<Scene> makeRaidSimMenu(GameServices& g) { return std::make_unique<RaidSimMenuScene>(g); }

}  // namespace cosmic
