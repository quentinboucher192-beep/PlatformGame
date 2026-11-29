#pragma once

// 2.104 (docs/TAS.md « Conseiller l'IA »): an administrator frames a place of the level on the map of
// ADMINISTRATION › TAS and writes what the TAS's AI should try there. The game reads the words (French
// or English — the AI is not a language model: it knows the TAS's vocabulary, nothing else), shows what
// it understood as labels the administrator can correct, and writes the advice in a small file the
// training polls (`cosmic_tas --advice <file>`): its director gives one core, with priority, for the
// time asked, to the trajectory optimizer restricted to the anchor points inside the frame and to the
// constraints (tools/tas/Advice.h). What it finds goes through the same verification as any other run,
// and the progress file says where each advice stands (TasAdviceState).
//
//   {"format": "cosmic.tas.advice",
//    "advice": [{"id": 1, "kind": "trajectory", "rect": [4560, 640, 4900, 860], "section": 3,
//                "jump": "double", "hold1": "long", "hold2": "short", "slide": false, "when": "any",
//                "powers": ["dash"], "minutes": 10, "text": "essaie le double saut…"}, …]}
//
// Nothing in it is trusted further than its bounds: the tool reads the numbers clamped, the words
// from short lists, at most kMaxAdvice of them.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic {

inline constexpr const char* kTasAdviceFormat = "cosmic.tas.advice";

/// 2.106 (docs/TAS.md « Priorités dans une arène »): an enemy given a priority by an advice — « tue le chien
/// plus vite », « tue le volant de gauche en premier », « ne tue pas X », « évite X » — by its spawn object.
/// The tool's beam weighs it (tools/tas/Course.h TargetPriority) over the section where its arena is fought.
struct TasAdviceTarget {
    enum class Goal { First, Faster, Spare, Avoid };
    std::string id;    // the spawn object (« o219 »)
    Goal goal = Goal::First;
    std::string name;  // its short name, French (« sentinelle »: the dictionary translates it)
    int side = 0;      // -1 « de gauche », 1 « de droite » (picked among several of its kind), 0: not said
    bool operator==(const TasAdviceTarget&) const = default;
};
/// « first », « faster », « spare », « avoid ».
const char* tasTargetGoalId(TasAdviceTarget::Goal g);
bool tasTargetGoalFromId(const std::string& s, TasAdviceTarget::Goal& out);
/// « sentinelle de gauche (o219) » (French: the dictionary translates it).
std::string tasTargetLabel(const TasAdviceTarget& t);
/// « Tuer en premier », « Tuer plus vite », « Ne pas tuer (le dernier dans une arène) », « L'éviter (le
/// dernier dans une arène) ».
std::string tasTargetGoalLabel(TasAdviceTarget::Goal g);

struct TasAdvice {
    static constexpr int kMaxAdvice = 16;  // per training session
    static constexpr int kDefaultMinutes = 10, kMaxMinutes = 30;
    static constexpr size_t kMaxText = 400;
    /// How long a press is held when the administrator says « longtemps » / « pas longtemps ».
    static constexpr int kLongLo = 30, kLongHi = 44, kShortLo = 1, kShortHi = 8;
    /// Trajectory: a frame and words; Splice: the start run as a guide of the next splice; Config: a
    /// configuration of the memory searched again more widely (« On peut aller plus vite ici »);
    /// Forget: a configuration taken out of the memory (« Oublier… »); Apply: the tool's own, never in
    /// the file — an improved configuration applied where a run uses its older maneuver; Target (2.106):
    /// enemies of an arena given a priority (`targets`), the beam over that arena's section; Retry (2.106):
    /// a usage of a configuration given up after kMaxApplyTries trainings without a gain tried again (its
    /// count reset: `config`, `level`, `category`, `startFrame`); Focus (2.106): « Concentrer les essayeurs
    /// ici »: the next round's window starts at `section`, the rest re-joining the best run.
    /// Threads (2.109): the essayeurs of the training under way, changed live (`threads`, 1 to kMaxThreads).
    enum class Kind { Trajectory, Splice, Config, Forget, Apply, Target, Retry, Focus, Threads };
    static constexpr int kMaxThreads = 64;
    int threads = 0;  // Threads: the essayeurs wanted
    enum class Jump { Any, None, Single, Double };
    enum class Hold { Any, Long, Short, Exact };
    enum class When { Any, Earlier, Later };

    int id = 0;
    Kind kind = Kind::Trajectory;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;  // the frame (world px)
    int section = 0;                                   // 1-based: where the frame is on the best run (a splice: the section to take)
    Jump jump = Jump::Any;
    Hold hold1 = Hold::Any, hold2 = Hold::Any;
    int exact1 = 0, exact2 = 0;  // Hold::Exact: the frames said
    bool slide = false;
    When when = When::Any;
    std::vector<std::string> powers;  // ids
    uint64_t config = 0;              // Config, Forget, Apply: the configuration's key (Memory.h)
    int startFrame = -1;              // Apply, Retry: the spot's frame on the best run
    static constexpr int kMaxTargets = 4;
    std::vector<TasAdviceTarget> targets;  // Target: the enemies and their priority
    std::string level, category;           // Retry: the usage's level and category (categoryId)
    int minutes = kDefaultMinutes;
    std::string text;                 // as written (shown verbatim)

    /// The range of frames of a press held `h` (lo..hi; 0..0: every hold of the trajectories' grid).
    static std::pair<int, int> holdRange(Hold h, int exact);
    Json toJson() const;
    /// Nullopt for anything out of its bounds (an unknown word, a frame turned inside out…).
    static std::optional<TasAdvice> fromJson(const Json& j);
};

/// The advice file of a training (written whole by the game at each advice, read by cosmic_tas).
Json tasAdviceFileJson(const std::vector<TasAdvice>& advice);
std::vector<TasAdvice> tasAdviceFileParse(const std::string& text);
/// « X.progress.json » → « X.progress.advice.json ».
fs::path tasAdviceFileFor(const fs::path& progressFile);

/// A power the words can name: its id and its names (French, English), as the content gives them.
struct TasAdvicePower {
    std::string id;
    std::vector<std::string> names;
};

/// 2.106: an enemy the words can name (the map's level: those in the frame, and those of the arenas the frame
/// touches): its spawn object, its definition, its short name (French), the words that name it (folded:
/// tasEnemyWords), where it was placed, whether it is inside the frame.
struct TasAdviceEnemy {
    std::string id, kind, name;
    std::vector<std::string> words;
    float x = 0.0f, y = 0.0f;
    bool inFrame = false;
};
/// The words that name an enemy of definition `kind` (French and English names, its id, the TAS's nicknames:
/// « chien » / « dog » for a stalker, « volant » / « flyer » for anything that flies…), folded.
std::vector<std::string> tasEnemyWords(const std::string& kind, const std::string& nameFr, const std::string& nameEn, bool flying, bool boss);
/// Its short name, French (« sentinelle » for a sentinel; else its definition's name).
std::string tasEnemyShortName(const std::string& kind, const std::string& nameFr);

/// What the words say: the advice's constraints (its frame, section and id left to the caller),
/// the words not understood (as written: shown in orange, never sent). 2.106: « tue / ne tue pas / évite X »
/// makes it a Target advice, X among `enemies` (named by its kind, « de gauche » / « de droite » among
/// several), or `clicked` (the enemy clicked on the map), or the only one in the frame; `unresolved`: a
/// verb whose enemy could not be told (« none »: none named, « several »: which one is not said).
struct TasAdviceParse {
    TasAdvice advice;
    std::vector<std::string> unknown;
    std::string unresolved;
};
TasAdviceParse tasParseAdvice(const std::string& text, const std::vector<TasAdvicePower>& powers, const std::vector<TasAdviceEnemy>& enemies = {},
                              const std::string& clicked = {});

/// The labels of « Compris comme » (French: the dictionary translates them), in order; a click on
/// one changes it (tasAdviceCycle).
struct TasAdviceChip {
    enum class Kind { Jump, Hold1, Hold2, Slide, When, Power, Splice, Zone, Section, Budget, Unknown, Config, Target, Goal, NoTarget };
    Kind kind = Kind::Jump;
    std::string label;
    int index = 0;          // a power, an unknown word
    bool warn = false;      // not understood: not sent
    bool editable = false;  // a click changes it
};
/// `sectionName`: « CP2 → CP3 »; `powerName`: a power's name from its id.
std::vector<TasAdviceChip> tasAdviceChips(const TasAdvice& a, const std::vector<std::string>& unknown, const std::string& sectionName,
                                          const std::vector<TasAdvicePower>& powers, const std::string& unresolved = {});
/// A click on a label: the next value (a power or a word not understood: taken away).
void tasAdviceCycle(TasAdvice& a, std::vector<std::string>& unknown, const TasAdviceChip& chip);

}  // namespace cosmic
