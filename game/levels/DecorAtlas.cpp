#include "game/levels/DecorAtlas.h"

#include <cmath>
#include <mutex>

#include "engine/core/ArenaHeap.h"
#include "engine/core/Log.h"
#include "engine/resources/ResourceManager.h"

namespace cosmic {

Rect DecorSprite::frameRect(float time, float speed) const {
    int f = 0;
    if (frames > 1 && fps > 0.0f) f = static_cast<int>(std::floor(time * fps * speed)) % frames;
    if (f < 0) f += frames;
    return {rect.x + rect.w * f, rect.y, rect.w, rect.h};
}

bool DecorAtlas::load(ResourceManager& res, const std::string& jsonPath) {
    sprites_.clear();
    order_.clear();
    texture_.reset();
    texturePath_.clear();
    return append(res, jsonPath);
}

bool DecorAtlas::append(ResourceManager& res, const std::string& jsonPath, bool quiet) {
    auto j = res.json(jsonPath);
    if (!j) {
        if (!quiet) Log::error("Decor atlas not found: {}", jsonPath);
        return false;
    }
    std::string texPath = jstr(*j, "texture");
    TexturePtr tex = res.texture(texPath);
    if (!texture_) {
        texture_ = tex;
        texturePath_ = texPath;
    }
    if (j->contains("sprites") && (*j)["sprites"].is_object()) {
        for (auto& [name, sj] : (*j)["sprites"].items()) {
            if (sprites_.count(name)) continue;
            DecorSprite s;
            s.name = name;
            s.rect = rectFromJson(sj.value("rect", Json()), {0, 0, 16, 16});
            s.pivot = vec2FromJson(sj.value("pivot", Json()), {s.rect.w * 0.5f, s.rect.h});
            s.frames = std::max(1, jget<int>(sj, "frames", 1));
            s.fps = jget<float>(sj, "fps", 0.0f);
            if (sj.contains("glow") && sj["glow"].is_string()) s.glow = colorFromJson(sj["glow"], Color::transparent());
            s.glowRadius = jget<float>(sj, "glowRadius", 0.0f);
            s.glowOffset = vec2FromJson(sj.value("glowOffset", Json()), {});
            s.texture = tex;
            s.atlas = jsonPath;
            s.texturePath = texPath;
            sprites_[name] = s;
            order_.push_back(name);
        }
    }
    return true;
}

const DecorSprite* DecorAtlas::find(const std::string& name) const {
    auto it = sprites_.find(name);
    return it == sprites_.end() ? nullptr : &it->second;
}

const std::vector<std::string>& DecorAtlas::builtinAtlases() {
    // 2.135: confins_decor, the scenery of the giga arenas of the campaign.
    static const std::vector<std::string> a = {"sprites/decor/sylvanox_decor.json", "sprites/decor/pyralis_decor.json",
                                               "sprites/decor/glacior_decor.json", "sprites/decor/confins_decor.json",
                                               "sprites/decor/horloger_decor.json",   // raid 2's arenas (HORLOGER_REVISION 3)
                                               "sprites/decor/asterion_decor.json"};  // 2.140: the props of Asterion's arenas
    return a;
}

std::string DecorAtlas::worldOf(const std::string& atlasJson) {
    const size_t slash = atlasJson.find_last_of("/\\");
    std::string stem = slash == std::string::npos ? atlasJson : atlasJson.substr(slash + 1);
    if (const size_t dot = stem.rfind('.'); dot != std::string::npos) stem.erase(dot);
    if (const std::string tail = "_decor"; stem.size() > tail.size() && stem.compare(stem.size() - tail.size(), tail.size(), tail) == 0)
        stem.erase(stem.size() - tail.size());
    static const std::map<std::string, std::string> names = {{"sylvanox", "Sylvanox"},     {"pyralis", "Pyralis"},       {"glacior", "Glacior"},
                                                             {"confins", "Les Confins"}, {"horloger", "L'Horloger"}, {"asterion", "Asterion"}};
    auto it = names.find(stem);
    return it != names.end() ? it->second : stem;
}

DecorAtlas& DecorAtlas::shared(ResourceManager& res) {
    // Global, shared by every world (those of the machine's search load their levels on several
    // threads, each in its own arena): on the normal heap, loaded once under a lock.
    heap::ArenaOutside normalHeap;
    static std::mutex mutex;
    std::lock_guard<std::mutex> lock(mutex);
    static DecorAtlas atlas;
    static std::string mountKey;
    std::string key;
    for (const auto& m : res.mounts()) key += m.string() + ";";
    if (key != mountKey) {
        mountKey = key;
        atlas.load(res, builtinAtlases().front());
        for (size_t i = 1; i < builtinAtlases().size(); ++i) atlas.append(res, builtinAtlases()[i], true);
    }
    return atlas;
}

}  // namespace cosmic
