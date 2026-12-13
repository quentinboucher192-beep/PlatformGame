#include "game/content/AssetCatalogJson.h"

#include <cmath>
#include <ostream>

#include <nlohmann/json.hpp>

#include "game/content/AssetCatalog.h"
#include "game/content/AssetOverrides.h"

namespace cosmic {

const char* assetTypeKey(AssetType t) {
    switch (t) {
        case AssetType::Image: return "image";
        case AssetType::Animation: return "animation";
        case AssetType::Sound: return "sound";
        case AssetType::Music: return "music";
        case AssetType::Font: return "font";
        case AssetType::Data: return "data";
        case AssetType::Count: break;
    }
    return "data";
}

const char* assetUseKindKey(AssetUseKind k) {
    switch (k) {
        case AssetUseKind::Core: return "core";
        case AssetUseKind::Code: return "code";
        case AssetUseKind::Cosmetic: return "cosmetic";
        case AssetUseKind::Enemy: return "enemy";
        case AssetUseKind::Boss: return "boss";
        case AssetUseKind::Level: return "level";
        case AssetUseKind::Planet: return "planet";
        case AssetUseKind::Power: return "power";
        case AssetUseKind::Story: return "story";
        case AssetUseKind::Effect: return "effect";
        case AssetUseKind::Jukebox: return "jukebox";
        case AssetUseKind::Descriptor: return "descriptor";
        case AssetUseKind::Count: break;
    }
    return "code";
}

bool writeAssetCatalogJson(const AssetCatalog& cat, std::ostream& out, const std::string& gameVersion) {
    // ordered_json: the keys in the order written here (the same file for the same catalogue).
    using OJson = nlohmann::ordered_json;
    const auto& folders = cat.folders();
    const auto& assets = cat.assets();
    auto folderKey = [&](int f) -> std::string {
        return f >= 0 && f < static_cast<int>(folders.size()) ? folders[static_cast<size_t>(f)].key : std::string();
    };

    OJson j = OJson::object();
    j["format"] = "cosmic.asset_catalog";
    j["formatVersion"] = 1;
    j["gameVersion"] = gameVersion;
    j["assetCount"] = assets.size();
    j["unusedCount"] = cat.unusedCount();
    j["totalBytes"] = cat.totalBytes();

    OJson fl = OJson::array();
    for (size_t i = 0; i < folders.size(); ++i) {
        const AssetFolder& f = folders[i];
        int order = 0;
        if (f.parent >= 0 && f.parent < static_cast<int>(folders.size())) {
            const std::vector<int>& sib = folders[static_cast<size_t>(f.parent)].children;
            for (size_t k = 0; k < sib.size(); ++k)
                if (sib[k] == static_cast<int>(i)) order = static_cast<int>(k);
        }
        OJson o = OJson::object();
        o["key"] = f.key;
        o["name"] = f.name;
        o["parent"] = f.parent < 0 ? OJson(nullptr) : OJson(folderKey(f.parent));
        o["depth"] = f.depth;
        o["order"] = order;
        o["count"] = f.count();
        o["own"] = f.own;
        o["bytes"] = f.bytes;
        fl.push_back(std::move(o));
    }
    j["folders"] = std::move(fl);

    OJson al = OJson::array();
    for (const AssetEntry& a : assets) {
        OJson o = OJson::object();
        o["path"] = a.path;
        o["name"] = a.name;
        o["type"] = assetTypeKey(a.type);
        o["folder"] = folderKey(a.folder);
        o["bytes"] = a.bytes;
        o["width"] = a.width;
        o["height"] = a.height;
        o["sheet"] = a.sheet;
        o["frames"] = a.frames;
        OJson clips = OJson::array();
        for (const AssetClipInfo& c : a.clips) {
            OJson cj = OJson::object();
            cj["name"] = c.name;
            cj["frames"] = c.frames;
            // Milliseconds kept, no float noise (0.6f is not 0.6000000238418579 in the file).
            cj["seconds"] = std::round(static_cast<double>(c.seconds) * 1000.0) / 1000.0;
            cj["loop"] = c.loop;
            clips.push_back(std::move(cj));
        }
        o["clips"] = std::move(clips);
        o["durationMs"] = a.durationMs;
        o["sampleRate"] = a.sampleRate;
        o["channels"] = a.channels;
        OJson uses = OJson::array();
        for (const AssetUse& u : a.uses) {
            OJson uj = OJson::object();
            uj["kind"] = assetUseKindLabel(u.kind);
            uj["kindId"] = assetUseKindKey(u.kind);
            uj["id"] = u.id;
            uj["name"] = u.name;
            uj["literal"] = u.literal;
            uj["count"] = u.count;
            uses.push_back(std::move(uj));
        }
        o["uses"] = std::move(uses);
        o["unused"] = a.unused();
        // 2.149 (docs/ASSET_OVERRIDES.md): an image the management site may never replace, and why ("simulation": read by
        // the deterministic simulation or the replays; "data": read as data, never drawn); null for every other file.
        if (const char* why = assetovr::lockedReason(a.path)) o["locked"] = why;
        else o["locked"] = nullptr;
        al.push_back(std::move(o));
    }
    j["assets"] = std::move(al);

    // A name that is not UTF-8 (a file copied from elsewhere) is written with U+FFFD rather than failing the whole file.
    out << j.dump(1, ' ', false, OJson::error_handler_t::replace) << '\n';
    return static_cast<bool>(out);
}

}  // namespace cosmic
