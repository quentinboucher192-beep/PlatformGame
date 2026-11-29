#pragma once
// ADMINISTRATION › Ennemis: the windows' state (AdminEnemies.cpp, AdminEnemiesDialogs.cpp).

#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/rendering/Texture.h"
#include "game/enemies/EnemyPackage.h"
#include "ui/screens/AdminEnemies.h"

namespace cosmic {

/// « Créer nouveau »: its name, its id, the animation of the game it starts with.
struct AdminEnemies::Created {
    std::string name = "Nouvelle entité";
    std::string id;
    bool idTyped = false;
    struct Choice {
        std::string animation;  // its path
        std::string by;         // the name of an entity that plays it
        const EnemyDefinition* model = nullptr;
    };
    std::vector<Choice> choices;
    int choice = 0;
    AnimationSetPtr set;
    Animator anim;
    std::string setFor;
    std::string error;
    bool sending = false;
};

/// « Importer… »: where it comes from, what was read, checked and shown before it is published.
struct AdminEnemies::Import {
    int step = 0;                // 0 the source, 1 the preview
    int dialog = 0;              // a file window open (FileDialogs)
    bool loose = false;          // its window chooses several files (to their slots)
    int dialogSlot = -1;         // its window chooses the file of that slot
    EnemySlots slots;            // enemy.json, animation.json, sprite.png: dropped or chosen one at a time
    std::string source;          // what was read (a path, « 3 fichiers », « presse-papiers »)
    bool clipboard = false;      // a definition alone, on an animation of the game
    EnemyFiles files;            // package form (the clipboard: the definition only)
    EnemyCheck check;
    std::string readError;       // the files could not be read at all
    // The preview: its sheet and its clips playing one after the other.
    TexturePtr texture;
    AnimationSetPtr set;
    Animator anim;
    std::vector<std::string> clips;
    int clip = 0;
    float clipTime = 0.0f;
    // Its id taken: renamed (a free id offered) or, for an entity made online, replaced.
    bool conflict = false, conflictNative = false;
    std::string newId;
    bool replace = false;
    bool sending = false;
    std::string error;
};

/// « Exporter »: where the package and the folder of its three files were written, and what would stop its import.
struct AdminEnemies::Export {
    std::string path;    // the package
    std::string folder;  // the folder of its three files ("": not written, `folderError`)
    std::string folderError;
    std::string error;
    std::vector<std::string> warnings;
};

/// « Supprimer… »: where the entity is used, its confirmation, the next version of each level online it is in.
struct AdminEnemies::Deletion {
    std::string id, name;
    int step = 0;  // 0 reading where it is used, 1 the list and the confirmation, 2 preparing the levels, 3 sending
    Json usage;    // GET /admin/enemies/{id}/usage
    struct Row {
        std::string text;    // « Nom du niveau · 3 objets »
        int group = 0;       // 0 community, 1 campaign, 2 this computer's editor levels
    };
    std::vector<Row> rows;
    int localLevels = 0;
    std::string typed;       // its id, typed to confirm
    std::string error;
    std::string status;
    Json campaign = Json::array();   // the next revision of each campaign level, prepared
    Json community = Json::array();  // the next version of each community level, prepared
    size_t nextCommunity = 0;
};

}  // namespace cosmic
