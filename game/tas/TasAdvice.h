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
// 2.121: and, only when said, "noSlide": true, "noDouble": true, "noPowers": ["wave"], "shift": [1, 4]
// (with "when"), "keep": true, "order": ["slide", "jump"], "during": true (an older file reads as before).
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
    // 2.121 (docs/TAS.md « Conseiller l'IA »: nuances that change the search; every one optional in the file):
    // * negations — « pas de glissade », « jamais de double saut », « sans dash »: no variation slides, has a
    //   second press, presses those powers' keys (« sans saut » stays Jump::None);
    // * a relative amount — « un peu plus tôt » (1 to 4 frames), « beaucoup plus tard » (5 to 20), « 3 images
    //   plus tôt » (exactly 3): the press `shiftLo` to `shiftHi` frames before / after the best run's own press
    //   at the spot (`when` says which way; 0: anywhere before / after, as « plus tôt » alone);
    // * « garde le même saut »: the best run's own maneuver at the spot kept, only what else is said varied;
    // * an order — « glissade puis double saut », « dash pendant le saut »: the steps (« slide », « jump »,
    //   « double », « power ») in that order, `during`: the power in the air of the jump (or of the slide)
    //   before it; only orders the trajectory optimizer can play (tasAdviceOrderPlayable).
    static constexpr int kBitLo = 1, kBitHi = 4, kLotLo = 5, kLotHi = 20, kMaxShift = 120;
    bool noSlide = false, noDouble = false;
    std::vector<std::string> noPowers;  // ids
    int shiftLo = 0, shiftHi = 0;
    bool keep = false;
    std::vector<std::string> order;
    bool during = false;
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
/// 2.121: `inLevel` false: a power the level never gives (its words understood, never sent: « pas dans ce
/// niveau »), so that an advice never asks for a power the run cannot have.
struct TasAdvicePower {
    std::string id;
    std::vector<std::string> names;
    bool inLevel = true;
};

/// 2.121: whether the steps of an order (« slide », « jump », « double », « power ») can be played by the
/// trajectory optimizer, one after the other (`during`: the power during the step before it). False with the
/// reason (French, the dictionary translates it): a slide is on the ground, before the jump; one power key a
/// variation; the second press after the first.
bool tasAdviceOrderPlayable(const std::vector<std::string>& order, bool during, std::string* why = nullptr);

/// 2.121: a word the administrator taught the AI (« Apprendre ce mot »): the word folded (lowercase ASCII, the
/// accents dropped) and the notion it means (TasAdviceNotion::id, or « power:<id> »).
struct TasLearnedWord {
    std::string word, notion;
    bool operator==(const TasLearnedWord&) const = default;
};
/// The words learned and the counter of the words not understood (« À ajouter ? »), this computer only:
/// <user dir>/tas/advice_words.json. Bounded and validated on load (a word of 2 to 24 letters or digits, a
/// notion of the list, at most kMaxLearned and kMaxOrange of them): nothing of it trusted further.
struct TasAdviceWords {
    static constexpr size_t kMaxLearned = 64, kMaxOrange = 24, kMaxWord = 24;
    std::vector<TasLearnedWord> learned;
    std::vector<std::pair<std::string, int>> orange;  // folded word, times sent not understood (most first)
    /// `word` (as typed) learned as `notion`: false when it is not a word (too short, too long, other
    /// characters), already a word of the vocabulary, or the notion is not one that can be learned.
    bool learn(const std::string& word, const std::string& notion, std::string* why = nullptr);
    void forget(const std::string& word);
    /// The words of an advice sent that were not understood, counted (the rarest dropped beyond kMaxOrange).
    void countOrange(const std::vector<std::string>& words);
    Json toJson() const;
    static TasAdviceWords parse(const std::string& text);
};
fs::path tasAdviceWordsFile();
/// `s` folded as the parser folds it (« Glissé » → « glisse »).
std::string tasAdviceFold(const std::string& s);

/// 2.121: a notion of the vocabulary (« Mots compris »): its id, its category (an index of
/// tasAdviceCategories), its name (French: the dictionary translates it), the words that say it in French
/// and in English and an example in each (as written: the words of a language, never translated), whether
/// a word can be learned as it (« Apprendre ce mot »).
struct TasAdviceNotion {
    std::string id;
    int category = 0;
    std::string label, fr, en, exampleFr, exampleEn;
    bool learnable = false;
};
const std::vector<TasAdviceNotion>& tasAdviceNotions();
/// The categories' names (French: the dictionary translates them).
const std::vector<std::string>& tasAdviceCategories();
/// What a learned notion is called (« Glissade », « Pouvoir : Dash »…; French).
std::string tasAdviceNotionLabel(const std::string& notion, const std::vector<TasAdvicePower>& powers);

/// 2.121: up to `max` words the parser understands closest to `word` (« Voulais-tu dire… »), folded, the
/// closest first (never a word that only joins the others).
std::vector<std::string> tasAdviceSuggest(const std::string& word, const std::vector<TasAdvicePower>& powers, const std::vector<TasLearnedWord>& learned = {},
                                          size_t max = 3);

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
/// 2.121: `fixes`: the words read with a letter wrong, missing, extra or swapped (two for a word of 8 letters
/// or more; never under 4 letters, never between two meanings): as typed and the word understood
/// (« glisade » → « glissade »); `notes`: what is understood but cannot be done, said in orange and not sent
/// (French: « « Dash » : pas dans ce niveau », an order the optimizer cannot play, two words that contradict).
struct TasAdviceFix {
    std::string typed, word;
    bool operator==(const TasAdviceFix&) const = default;
};
struct TasAdviceParse {
    TasAdvice advice;
    std::vector<std::string> unknown;
    std::string unresolved;
    std::vector<TasAdviceFix> fixes;
    std::vector<std::string> notes;
};
/// `learned`: the words taught on this computer (TasAdviceWords); `asTyped`: words never corrected (the
/// administrator refused their correction: they stay as typed, orange when not understood).
TasAdviceParse tasParseAdvice(const std::string& text, const std::vector<TasAdvicePower>& powers, const std::vector<TasAdviceEnemy>& enemies = {},
                              const std::string& clicked = {}, const std::vector<TasLearnedWord>& learned = {}, const std::vector<std::string>& asTyped = {});

/// The labels of « Compris comme » (French: the dictionary translates them), in order; a click on
/// one changes it (tasAdviceCycle).
struct TasAdviceChip {
    enum class Kind { Jump, Hold1, Hold2, Slide, When, Power, Splice, Zone, Section, Budget, Unknown, Config, Target, Goal, NoTarget,
                      // 2.121: the negations, the same maneuver kept, an order, a word corrected, a note (orange)
                      NoSlide, NoDouble, NoPower, Keep, Order, Fix, Note };
    Kind kind = Kind::Jump;
    std::string label;
    int index = 0;          // a power, an unknown word
    bool warn = false;      // not understood: not sent
    bool editable = false;  // a click changes it
};
/// `sectionName`: « CP2 → CP3 »; `powerName`: a power's name from its id. 2.121: `fixes` (« « glisade » →
/// glissade », a click keeps the word as typed: the caller parses again) and `notes` (orange, a click takes
/// one away).
std::vector<TasAdviceChip> tasAdviceChips(const TasAdvice& a, const std::vector<std::string>& unknown, const std::string& sectionName,
                                          const std::vector<TasAdvicePower>& powers, const std::string& unresolved = {},
                                          const std::vector<TasAdviceFix>& fixes = {}, const std::vector<std::string>& notes = {});
/// 2.121: « Ordre : glissade → saut », « Ordre : Dash pendant le saut » (French: the dictionary translates its parts).
std::string tasAdviceOrderLabel(const TasAdvice& a, const std::vector<TasAdvicePower>& powers);
/// A click on a label: the next value (a power, a negation, an order or a word not understood: taken away).
void tasAdviceCycle(TasAdvice& a, std::vector<std::string>& unknown, const TasAdviceChip& chip);

}  // namespace cosmic
