#include "game/tas/TasMemoryFile.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace cosmic {

namespace {

uint64_t fnv(uint64_t h, uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        h ^= (v >> (i * 8)) & 0xFFu;
        h *= 1099511628211ull;
    }
    return h;
}

}  // namespace

std::string tasHex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(v));
    return b;
}

bool tasHexParse(const std::string& s, uint64_t& out) {
    if (s.size() != 16 || s.find_first_not_of("0123456789abcdef") != std::string::npos) return false;
    out = std::strtoull(s.c_str(), nullptr, 16);
    return true;
}

uint64_t tasInputsHash(const std::vector<InputFrame>& run, size_t n) {
    uint64_t h = 1469598103934665603ull;
    h = fnv(h, n);
    for (size_t i = 0; i < n && i < run.size(); ++i) {
        const InputFrame& f = run[i];
        h = fnv(h, static_cast<uint64_t>(f.held) | (static_cast<uint64_t>(f.flags) << 32) | (static_cast<uint64_t>(f.choice) << 40) |
                       (static_cast<uint64_t>(static_cast<uint8_t>(f.moveX)) << 48) | (static_cast<uint64_t>(static_cast<uint8_t>(f.moveY)) << 56));
    }
    return h;
}

std::string tasFramesText(const std::vector<InputFrame>& frames) {
    std::string out;
    for (size_t i = 0; i < frames.size();) {
        size_t n = 1;
        const InputFrame& f = frames[i];
        while (i + n < frames.size() && frames[i + n].held == f.held && frames[i + n].moveX == f.moveX && frames[i + n].moveY == f.moveY && frames[i + n].flags == f.flags &&
               frames[i + n].choice == f.choice)
            ++n;
        char b[64];
        std::snprintf(b, sizeof b, "%s%x.%d.%d.%d.%d*%zu", out.empty() ? "" : ",", f.held, static_cast<int>(f.moveX), static_cast<int>(f.moveY), static_cast<int>(f.flags),
                      static_cast<int>(f.choice), n);
        out += b;
        i += n;
    }
    return out;
}

std::vector<InputFrame> tasFramesFrom(const std::string& text) {
    std::vector<InputFrame> out;
    uint32_t prev = 0;
    for (size_t at = 0; at < text.size();) {
        const size_t comma = text.find(',', at);
        const std::string part = text.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        at = comma == std::string::npos ? text.size() : comma + 1;
        unsigned held = 0;
        int mx = 0, my = 0, flags = 0, choice = 0;
        size_t n = 0;
        if (std::sscanf(part.c_str(), "%x.%d.%d.%d.%d*%zu", &held, &mx, &my, &flags, &choice, &n) != 6 || n == 0 || out.size() + n > 1200) return {};
        for (size_t k = 0; k < n; ++k) {
            InputFrame f;
            f.held = held;
            f.pressed = held & ~prev;
            f.released = prev & ~held;
            f.moveX = static_cast<int8_t>(std::clamp(mx, -127, 127));
            f.moveY = static_cast<int8_t>(std::clamp(my, -127, 127));
            f.flags = static_cast<uint8_t>(std::clamp(flags, 0, 255));
            f.choice = static_cast<uint8_t>(std::clamp(choice, 0, 255));
            out.push_back(f);
            prev = held;
        }
    }
    return out;
}

fs::path tasMemoryRunFile(const fs::path& memoryFile, uint64_t runHash) { return memoryFile.parent_path() / "memory_runs" / (tasHex(runHash) + ".cprz"); }

std::vector<InputFrame> tasSpliceFrames(const std::vector<InputFrame>& run, size_t frame, const std::vector<InputFrame>& frames, size_t from) {
    std::vector<InputFrame> out(run.begin(), run.begin() + static_cast<std::ptrdiff_t>(std::min(frame, run.size())));
    auto seam = [&](size_t at) {
        if (at >= out.size()) return;
        const uint32_t before = at > 0 ? out[at - 1].held : 0;
        out[at].pressed = out[at].held & ~before;
        out[at].released = before & ~out[at].held;
    };
    size_t at = out.size();
    out.insert(out.end(), frames.begin(), frames.end());
    seam(at);
    at = out.size();
    if (from < run.size()) out.insert(out.end(), run.begin() + static_cast<std::ptrdiff_t>(from), run.end());
    seam(at);
    return out;
}

Json TasMemoryUsage::toJson() const {
    Json j = {{"level", level}, {"category", categoryId(category)}, {"frame", frame}, {"end", end}, {"hash", tasHex(hash)}, {"lead", lead}};
    if (!resolved.empty()) j["resolved"] = resolved;
    if (tries > 0) j["tries"] = tries;
    return j;
}

std::optional<TasMemoryUsage> TasMemoryUsage::fromJson(const Json& j) {
    if (!j.is_object()) return std::nullopt;
    TasMemoryUsage u;
    u.level = jstr(j, "level").substr(0, 64);
    if (u.level.empty() || !categoryFromId(jstr(j, "category"), u.category) || !tasHexParse(jstr(j, "hash"), u.hash)) return std::nullopt;
    u.frame = std::clamp(jget<int>(j, "frame", 0), 0, 10000000);
    u.end = std::clamp(jget<int>(j, "end", 0), u.frame, 10000000);
    u.lead = std::clamp(jget<int>(j, "lead", 0), 0, 1000000);
    u.resolved = jstr(j, "resolved");
    if (u.resolved != "applied" && u.resolved != "nothing" && u.resolved != "tried") u.resolved.clear();
    u.tries = std::clamp(jget<int>(j, "tries", 0), 0, 1000);
    return u;
}

std::vector<const TasMemoryUsage*> TasMemoryRecord::improvable() const {
    std::vector<const TasMemoryUsage*> out;
    for (const TasMemoryUsage& u : usages)
        if (u.lead < leadFrames && u.resolved.empty()) out.push_back(&u);
    return out;
}

std::vector<const TasMemoryUsage*> TasMemoryRecord::givenUp() const {
    std::vector<const TasMemoryUsage*> out;
    for (const TasMemoryUsage& u : usages)
        if (u.lead < leadFrames && u.resolved == "tried") out.push_back(&u);
    return out;
}

std::vector<TasMemoryRecord> tasMemoryParse(const std::string& text) {
    std::vector<TasMemoryRecord> out;
    const Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || jstr(j, "format") != kTasMemoryFormat) return out;
    const Json es = jfield(j, "entries", Json::array());
    if (!es.is_array()) return out;
    for (const Json& e : es) {
        if (out.size() >= 4000) break;
        if (!e.is_object()) continue;
        TasMemoryRecord r;
        if (!tasHexParse(jstr(e, "key"), r.key)) continue;
        r.number = static_cast<int>(out.size()) + 1;
        r.dir = jget<int>(e, "dir", 1) < 0 ? -1 : 1;
        r.speed = std::clamp(jget<int>(e, "speed", 0), -5000, 5000);
        r.grounded = jget<bool>(e, "grounded", true);
        r.airJumps = std::clamp(jget<int>(e, "airJumps", 0), 0, 8);
        r.energy = std::clamp(jget<int>(e, "energy", 0), 0, 1000);
        r.powers = jstr(e, "powers").substr(0, 80);
        r.rise = std::clamp(jget<int>(e, "rise", 0), 0, 1000);
        r.riseAt = std::clamp(jget<int>(e, "riseAt", 0), 0, 1000);
        r.gap = std::clamp(jget<int>(e, "gap", 0), 0, 1000);
        // The tool's maneuver (key, an Action): the screen's (TasManeuver: its power by id).
        const Json m = jfield(e, "maneuver", Json::object());
        if (!m.is_object()) continue;
        constexpr int kHeld = 30000;
        TasManeuver& x = r.maneuver;
        x.dir = jget<int>(m, "dir", 1) < 0 ? -1 : 1;
        x.momentum = jget<bool>(m, "momentum", false);
        x.fastFall = jget<bool>(m, "fastFall", false);
        x.drop = jget<bool>(m, "drop", false);
        x.slideAt = std::clamp(jget<int>(m, "slideAt", -1), -1, kHeld);
        x.pressAt = std::clamp(jget<int>(m, "pressAt", -1), -1, kHeld);
        const int hold = std::clamp(jget<int>(m, "hold", kHeld), 1, kHeld), hold2 = std::clamp(jget<int>(m, "hold2", kHeld), 1, kHeld);
        x.hold = hold >= kHeld ? 0 : hold;
        x.gap = std::clamp(jget<int>(m, "gap", -1), -1, kHeld);
        if (x.pressAt < 0 || hold >= kHeld) x.gap = -1;
        x.hold2 = hold2 >= kHeld ? 0 : hold2;
        if (jget<int>(m, "key", -1) >= 0) {
            x.power = jstr(e, "power").empty() ? std::string("power") : jstr(e, "power").substr(0, 32);
            x.keyAt = std::clamp(jget<int>(m, "keyAt", -1), -1, kHeld);
            x.keyHold = std::clamp(jget<int>(m, "keyHold", 1), 1, kHeld);
            x.keyX = std::clamp(jget<int>(m, "keyX", 0), -1, 1);
            x.keyY = std::clamp(jget<int>(m, "keyY", 0), -1, 1);
        }
        r.leadFrames = std::clamp(jget<int>(e, "leadFrames", 0), 0, 1000000);
        r.uses = std::clamp(jget<int>(e, "uses", 0), 0, 1000000);
        r.gainMs = std::max<int64_t>(0, jget<int64_t>(e, "gainMs", 0));
        r.level = jstr(e, "level").substr(0, 64);
        if (e.contains("x") && e.contains("y")) {
            r.placed = true;
            r.x = static_cast<float>(std::clamp(jget<double>(e, "x", 0.0), -1.0e6, 1.0e6));
            r.y = static_cast<float>(std::clamp(jget<double>(e, "y", 0.0), -1.0e6, 1.0e6));
            r.clock = static_cast<float>(std::clamp(jget<double>(e, "clock", 0.0), 0.0, 86400.0));
        }
        if (!categoryFromId(jstr(e, "category", "ANY_PERCENT"), r.category)) r.category = RunCategory::AnyPercent;
        uint64_t run = 0;
        if (tasHexParse(jstr(e, "run"), run)) {
            r.runHash = run;
            r.frame = std::clamp(jget<int>(e, "frame", -1), -1, 10000000);
            r.joinAt = std::clamp(jget<int>(e, "joinAt", -1), -1, 10000000);
            r.frames = tasFramesFrom(jstr(e, "frames"));
        }
        if (const Json us = jfield(e, "usages", Json::array()); us.is_array())
            for (const Json& u : us) {
                if (r.usages.size() >= TasMemoryUsage::kMax) break;
                if (auto x2 = TasMemoryUsage::fromJson(u)) r.usages.push_back(std::move(*x2));
            }
        r.improvedFrom = std::clamp(jget<int>(e, "improvedFrom", 0), 0, 1000000);
        r.learnedAt = std::max<int64_t>(0, jget<int64_t>(e, "learnedAt", 0));
        // 2.106: the way its maneuver goes (pairs of world px), at most 160 points.
        if (const Json pa = jfield(e, "path", Json::array()); pa.is_array())
            for (size_t k = 0; k + 1 < pa.size() && r.path.size() < 160; k += 2)
                if (pa[k].is_number() && pa[k + 1].is_number())
                    r.path.push_back({static_cast<float>(std::clamp(pa[k].get<double>(), -1.0e6, 1.0e6)), static_cast<float>(std::clamp(pa[k + 1].get<double>(), -1.0e6, 1.0e6))});
        out.push_back(std::move(r));
    }
    return out;
}

std::string tasConfigName(const TasManeuver& m) {
    const bool slide = m.slideAt >= 0;
    if (m.pressAt >= 0 && m.gap >= 0) return slide ? "Glissade puis double saut" : "Double saut";
    if (m.pressAt >= 0) return slide ? "Glissade puis saut" : "Saut";
    if (!m.power.empty()) return slide ? "Glissade puis pouvoir" : "Pouvoir";
    return slide ? "Glissade" : "Course";
}

std::string tasConfigSituation(const TasMemoryRecord& e) {
    std::vector<std::string> parts;
    char b[120];
    parts.push_back(e.grounded ? "au sol" : "en l'air");
    std::snprintf(b, sizeof b, "élan %d px/s", e.speed);
    parts.push_back(b);
    if (e.gap > 0) {
        std::snprintf(b, sizeof b, "trou de %d px", e.gap);
        parts.push_back(b);
    }
    if (e.rise > 0) {
        std::snprintf(b, sizeof b, "marche de %d px à %d px", e.rise, e.riseAt);
        parts.push_back(b);
    }
    if (e.airJumps == 1) parts.push_back("1 saut en l'air");
    else if (e.airJumps > 1) {
        std::snprintf(b, sizeof b, "%d sauts en l'air", e.airJumps);
        parts.push_back(b);
    } else {
        parts.push_back("plus de saut en l'air");
    }
    std::string out;
    for (const std::string& p : parts) out += (out.empty() ? "" : " · ") + p;
    return out;
}

TasMemoryComments tasMemoryCommentsParse(const std::string& text) {
    TasMemoryComments out;
    const Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || jstr(j, "format") != "cosmic.tas.memory.comments") return out;
    const Json c = jfield(j, "comments", Json::object());
    if (!c.is_object()) return out;
    for (auto it = c.begin(); it != c.end() && out.size() < 4000; ++it) {
        uint64_t key = 0;
        if (!tasHexParse(it.key(), key) || !it.value().is_array()) continue;
        std::vector<TasMemoryComment> list;
        for (const Json& x : it.value()) {
            if (list.size() >= 50 || !x.is_object()) break;
            TasMemoryComment m{jstr(x, "text").substr(0, 400), jstr(x, "at").substr(0, 32)};
            if (!m.text.empty()) list.push_back(std::move(m));
        }
        if (!list.empty()) out.push_back({key, std::move(list)});
    }
    return out;
}

Json tasMemoryCommentsJson(const TasMemoryComments& c) {
    Json o = Json::object();
    for (const auto& [key, list] : c) {
        Json a = Json::array();
        for (const TasMemoryComment& m : list) a.push_back({{"text", m.text}, {"at", m.at}});
        o[tasHex(key)] = a;
    }
    return {{"format", "cosmic.tas.memory.comments"}, {"comments", o}};
}

}  // namespace cosmic
