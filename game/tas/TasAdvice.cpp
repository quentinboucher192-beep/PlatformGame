#include "game/tas/TasAdvice.h"

#include "game/tas/TasMemoryFile.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>

namespace cosmic {

namespace {

const char* jumpId(TasAdvice::Jump j) {
    switch (j) {
        case TasAdvice::Jump::None: return "none";
        case TasAdvice::Jump::Single: return "single";
        case TasAdvice::Jump::Double: return "double";
        default: return "any";
    }
}
const char* holdId(TasAdvice::Hold h) {
    switch (h) {
        case TasAdvice::Hold::Long: return "long";
        case TasAdvice::Hold::Short: return "short";
        case TasAdvice::Hold::Exact: return "exact";
        default: return "any";
    }
}
const char* whenId(TasAdvice::When w) { return w == TasAdvice::When::Earlier ? "earlier" : w == TasAdvice::When::Later ? "later" : "any"; }

/// « 4 560 » (French digit groups: the translation writes them the English way).
std::string groups(int64_t n) {
    const bool neg = n < 0;
    std::string d = std::to_string(neg ? -n : n), out;
    for (size_t i = 0; i < d.size(); ++i) {
        if (i > 0 && (d.size() - i) % 3 == 0) out += ' ';
        out += d[i];
    }
    return neg ? "−" + out : out;
}

/// A word folded to plain lowercase ASCII (the accents of French dropped): « Deuxième » → « deuxieme ».
std::string fold(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
            ++i;
            continue;
        }
        // Two-byte UTF-8 letters of French (Latin-1 supplement, Œ œ).
        if (i + 1 < s.size() && (c == 0xC3 || c == 0xC5)) {
            const unsigned char d = static_cast<unsigned char>(s[i + 1]);
            const unsigned cp = ((c & 0x1Fu) << 6) | (d & 0x3Fu);
            const char* m = nullptr;
            switch (cp) {
                case 0xC0: case 0xC2: case 0xC4: case 0xE0: case 0xE2: case 0xE4: m = "a"; break;
                case 0xC7: case 0xE7: m = "c"; break;
                case 0xC8: case 0xC9: case 0xCA: case 0xCB: case 0xE8: case 0xE9: case 0xEA: case 0xEB: m = "e"; break;
                case 0xCE: case 0xCF: case 0xEE: case 0xEF: m = "i"; break;
                case 0xD4: case 0xD6: case 0xF4: case 0xF6: m = "o"; break;
                case 0xD9: case 0xDB: case 0xDC: case 0xF9: case 0xFB: case 0xFC: m = "u"; break;
                case 0x152: case 0x153: m = "oe"; break;
                case 0xC6: case 0xE6: m = "ae"; break;
                default: break;
            }
            if (m) {
                out += m;
                i += 2;
                continue;
            }
        }
        // Any other character: kept as it is (a word of another script is simply not understood).
        size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        out.append(s, i, std::min(n, s.size() - i));
        i += n;
    }
    return out;
}

bool isWordByte(unsigned char c) { return c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
bool isDigit(char c) { return c >= '0' && c <= '9'; }

struct Tok {
    std::string raw, f;
    int clause = 0;
    bool used = false;
    bool brk = false;   // a punctuation mark before it (a new clause)
    bool then = false;  // a joint that orders: « puis », « then », « ensuite »
    int fix = -1;       // the correction it got (TasAdviceParse::fixes), -1: none
};

/// The words of `text` (as typed, folded), each marked when a punctuation mark comes before it. A decimal mark
/// between two digits stays in its number (« 0,1 s », « 0.25 s »).
std::vector<Tok> lexWords(const std::string& text) {
    std::vector<Tok> out;
    bool brk = false;
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        // The typographic apostrophe (U+2019) separates like the plain one.
        if (c == 0xE2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0x80 && static_cast<unsigned char>(text[i + 2]) == 0x99) {
            i += 3;
            continue;
        }
        if (!isWordByte(c)) {
            if (c == ',' || c == ';' || c == '.' || c == '!' || c == '?' || c == ':') brk = true;
            ++i;
            continue;
        }
        size_t j = i;
        while (j < text.size()) {
            const unsigned char d = static_cast<unsigned char>(text[j]);
            if (d == 0xE2 && j + 2 < text.size() && static_cast<unsigned char>(text[j + 1]) == 0x80) break;  // ’ « » …
            if (d == 0xC2) break;  // « » and the no-break space
            if (isWordByte(d)) {
                ++j;
                continue;
            }
            if ((d == ',' || d == '.') && j > i && isDigit(text[j - 1]) && j + 1 < text.size() && isDigit(text[j + 1])) {
                ++j;
                continue;
            }
            break;
        }
        if (j == i) {
            i += std::max<size_t>(1, c >= 0xE0 ? 3 : 2);
            continue;
        }
        Tok t;
        t.raw = text.substr(i, j - i);
        t.f = fold(t.raw);
        t.brk = brk;
        brk = false;
        out.push_back(std::move(t));
        i = j;
    }
    return out;
}

/// Words of a table written « a_b_c » (never a text of the screen).
std::vector<std::string> wordsOf(const char* table) {
    std::vector<std::string> out;
    std::string w;
    for (const char* c = table;; ++c) {
        if (*c == '_' || *c == 0) {
            if (!w.empty()) out.push_back(w);
            w.clear();
            if (*c == 0) break;
        } else {
            w += *c;
        }
    }
    return out;
}

/// The joints (a new clause: « et », « puis »…) and those that order (« puis », « then », « ensuite »).
bool isJoin(const std::string& f) {
    static const std::vector<std::string> w = wordsOf("et_and_puis_then_mais_but_ensuite");  // (never a text of the screen)
    return std::find(w.begin(), w.end(), f) != w.end();
}
bool isThen(const std::string& f) { return f == "puis" || f == "then" || f == "ensuite"; }

/// The clause of each word: a punctuation mark or a joint starts a new one (the joints understood).
void assignClauses(std::vector<Tok>& t) {
    int clause = 0;
    for (Tok& x : t) {
        if (x.brk) ++clause;
        if (isJoin(x.f)) {
            ++clause;
            x.used = true;
            x.then = isThen(x.f);
        }
        x.clause = clause;
    }
}

/// Words that only join the others (French and English): understood, they change nothing.
const std::vector<std::string>& fillerWords() {
    // (the words that only join the others, « _ » between them: never a text of the screen)
    static const char* kFiller = "essaie_essaye_essayer_essaies_essayes_essayez_teste_tester_testes_testez_tente_tenter_tentes_fais_faire_fait_faites_mets_met_mettre_utilise_utiliser_try_tries_trying_test_do_use_put_avec_with_sur_on_onto_le_la_les_l_un_une_des_de_du_d_the_a_an_ici_here_cette_ce_cet_ces_this_that_these_there_dans_in_into_at_au_aux_to_of_for_pour_par_by_it_en_zone_cadre_frame_section_sections_partie_part_endroit_place_spot_passage_appui_appuis_press_presses_pressed_pressing_button_bouton_touche_touches_key_maintenu_maintenue_maintenir_maintiens_maintient_tenu_tenue_tenir_tiens_held_hold_holding_keep_fois_time_times_plus_more_tres_very_bien_encore_again_aussi_also_pas_not_je_tu_il_elle_vous_nous_i_you_we_please_stp_svp_s_qu_que_j_n_t_y_over_coup_peut_etre_maybe_si_if_comme_like_as_so_donc_apres_after_avant_before_quand_when_tout_toute_tous_all_chaque_each_every_its_son_sa_ses_her_his_nova_celui_celle_one_ou_or_puis_lui_ca_cela_it's_is_est_sont_are_appuie_appuyer_appuyant_pressant_dessus_geste_move_moves_mouvement"
                                  "_tenez_tenant_garde_gardez_pendant_durant_during_while_ne_abord_using_used_juste_just";
    static const std::vector<std::string> words = wordsOf(kFiller);
    return words;
}
bool filler(const std::string& f) {
    const auto& w = fillerWords();
    return std::find(w.begin(), w.end(), f) != w.end();
}

/// Phrases of a table « a b|c|d e » (never a text of the screen), the longest first.
std::vector<std::vector<std::string>> phrasesOf(const char* table) {
    std::vector<std::vector<std::string>> out;
    std::string cur;
    auto flush = [&] {
        std::vector<std::string> p;
        std::string w;
        for (char c : cur + " ") {
            if (c == ' ' || c == '_') {
                if (!w.empty()) p.push_back(w);
                w.clear();
            } else {
                w += c;
            }
        }
        if (!p.empty()) out.push_back(p);
        cur.clear();
    };
    for (const char* c = table; *c; ++c) {
        if (*c == '|') flush();
        else cur += *c;
    }
    flush();
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
    return out;
}

/// A phrase of folded words matched at `i` (none of them used yet).
bool phraseAt(const std::vector<Tok>& t, size_t i, const std::vector<std::string>& words) {
    if (words.empty() || i + words.size() > t.size()) return false;
    for (size_t k = 0; k < words.size(); ++k)
        if (t[i + k].used || t[i + k].clause != t[i].clause || t[i + k].f != words[k]) return false;
    return true;
}

/// The first phrase of `phrases` at `i` (its length; 0: none), its words marked used.
size_t takePhrase(std::vector<Tok>& t, size_t i, const std::vector<std::vector<std::string>>& phrases) {
    for (const auto& p : phrases)
        if (phraseAt(t, i, p)) {
            for (size_t k = 0; k < p.size(); ++k) t[i + k].used = true;
            return p.size();
        }
    return 0;
}

/// 2.106: the verbs and the words of a priority in an arena (folded, « | » between phrases: never a text of the screen).
struct TargetWords {
    std::vector<std::vector<std::string>> spare, avoid, kill, faster, first, left, right, pronoun, around;
};
const TargetWords& targetWords() {
    static const TargetWords w = [] {
        TargetWords t;
        t.spare = phrasesOf("ne_tue_pas|ne_tuez_pas|ne_tues_pas|ne_le_tue_pas|ne_la_tue_pas|ne_les_tue_pas|ne_pas_tuer|ne_pas_le_tuer|ne_pas_la_tuer|epargne|epargner|epargnez|epargnes|don_t_kill|do_not_kill|dont_kill|never_kill|spare|spares");
        t.avoid = phrasesOf("evite|eviter|evitez|evites|esquive|esquiver|contourne|contourner|avoid|avoids|dodge|steer_clear_of");
        t.kill = phrasesOf("tue|tuer|tuez|tues|elimine|eliminer|eliminez|abats|abattre|detruis|detruire|attaque|attaquer|kill|kills|eliminate|defeat|destroy|attack|take_out");
        t.faster = phrasesOf("plus_vite|plus_rapidement|plus_tot|vite|rapidement|faster|quicker|quickly|sooner|earlier|more_quickly");
        t.first = phrasesOf("en_premier|en_premiere|d_abord|avant_les_autres|tout_d_abord|premier|premiere|first|first_of_all|before_the_others|before_anything_else");
        t.left = phrasesOf("gauche|left|leftmost|le_plus_a_gauche|on_the_left");
        t.right = phrasesOf("droite|right|rightmost|le_plus_a_droite|on_the_right");
        t.pronoun = phrasesOf("le|la|les|lui|l|it|him|her|them|celui_la|celle_la|that_one|this_one");
        t.around = phrasesOf("arene|arenes|arena|arenas|embuscade|embuscades|ambush|ennemi|ennemis|enemy|enemies|monstre|monstres|monster|monsters|elle|she|peut|pourrait|devrait|doit|can|could|should|must|aller|devoir|go|need|fin|end|vague|vagues|wave|waves|dans|in|au|at");
        return t;
    }();
    return w;
}

// ------------------------------------------------------------------ 2.121: the vocabulary

/// The vocabulary of the jumps (« Mots compris »), French and English, as written: its words folded to be matched,
/// shown as they are in the dictionary. A line a notion and a language: « codes|lang|phrase, phrase… ». Codes: S a jump,
/// D a double jump, N no jump, C a short press, L a long press, 1 the first press, 2 the second, 3 the third (never
/// playable), Z the last, G a slide, E earlier, T later, P a bit (1 to 4 frames), B a lot (5 to 20), R the splice, K the
/// best run's own maneuver; ! a negation, > an order (then, before), < after, ~ during. A phrase with « … » is only shown.
/// (\x01 and « _ » for the spaces: the words of both languages, shown as written — never a text the dictionary translates,
/// never taken for French words by tools/i18n/extract.py.)
const char* const kVocabTable = "\x01"
    "S|fr|saut,_sauts,_sauter,_sauté,_saut_simple,_simple_saut\n"
    "S|en|jump,_jumps,_jumping,_hop,_single_jump\n"
    "D|fr|double_saut,_doubles_sauts,_double,_2e_saut,_deuxième_saut,_second_saut,_saut_en_l'air\n"
    "D|en|double_jump,_double_jumps,_dj,_air_jump,_second_jump\n"
    "N|fr|sans_saut,_sans_sauter,_pas_de_saut\n"
    "N|en|no_jump,_without_jump,_without_jumping,_without_a_jump\n"
    "C|fr|pas_longtemps,_pas_trop_longtemps,_pas_long,_court,_courte,_courts,_bref,_brève,_brièvement,_peu,_léger,_légère,_petit_appui\n"
    "C|en|not_long,_not_for_long,_short,_shortly,_briefly,_brief,_tap,_taps,_light\n"
    "SC|fr|petit_saut,_petits_sauts\n"
    "SC|en|short_hop,_small_jump,_little_jump\n"
    "L|fr|longtemps,_long,_longue,_longs,_longuement,_à_fond,_max,_maximum\n"
    "L|en|long,_longer,_full,_max,_maximum\n"
    "SL|fr|grand_saut,_grands_sauts\n"
    "SL|en|full_hop,_full_jump,_big_jump,_high_jump\n"
    "1|fr|premier,_première,_1er,_1re\n"
    "1|en|first,_1st\n"
    "2|fr|deuxième,_second,_seconde,_2e,_2ème\n"
    "2|en|second,_2nd\n"
    "3|fr|troisième,_3e,_3ème\n"
    "3|en|third,_3rd\n"
    "Z|fr|dernier,_dernière\n"
    "Z|en|last\n"
    "G|fr|glissade,_glissades,_glisse,_glisser,_glissant,_glissé\n"
    "G|en|slide,_slides,_sliding,_slid\n"
    "E|fr|plus_tôt,_tôt,_en_avance\n"
    "E|en|earlier,_sooner,_early\n"
    "T|fr|plus_tard,_tard,_en_retard,_au_dernier_moment,_au_bord,_coyote\n"
    "T|en|later,_late,_at_the_last_moment,_at_the_last_second,_at_the_edge,_on_the_edge,_coyote\n"
    "P|fr|un_peu,_un_petit_peu,_légèrement\n"
    "P|en|a_bit,_a_little,_a_little_bit,_slightly\n"
    "B|fr|beaucoup,_bien,_nettement\n"
    "B|en|much,_a_lot,_way,_far\n"
    "R|fr|raccord,_raccorder,_raccorde,_raccordés,_course_de_départ\n"
    "R|en|splice,_start_run,_starting_run\n"
    "K|fr|garde_le_même_saut,_garder_le_même_saut,_gardez_le_même_saut,_le_même_saut,_même_saut,_même_manœuvre\n"
    "K|en|keep_the_same_jump,_the_same_jump,_same_jump,_same_maneuver,_same_move\n"
    "!|fr|pas_de,_pas_d',_sans,_jamais_de,_jamais_d',_jamais,_aucun,_aucune,_n'utilise_pas,_n'utilisez_pas,_ne_pas_utiliser,_sans_utiliser,_ne_…_pas\n"
    "!|en|no,_without,_never,_not,_don't,_do_not,_don't_use,_do_not_use,_never_use,_without_using\n"
    ">|fr|puis,_ensuite,_avant,_avant_de,_avant_d'\n"
    ">|en|then,_before\n"
    "<|fr|après\n"
    "<|en|after\n"
    "~|fr|pendant,_durant\n"
    "~|en|during,_while\n";

/// The words of a phrase as written, folded (« n'utilise pas » → n, utilise, pas); none for a phrase only shown.
std::vector<std::string> foldedWords(const std::string& phrase) {
    std::vector<std::string> out;
    if (phrase.find("\xE2\x80\xA6") != std::string::npos) return out;  // « ne … pas »: only shown
    std::string w;
    for (char c : fold(phrase) + " ") {
        if (c == ' ' || c == '-' || c == '\'') {
            if (!w.empty()) out.push_back(w);
            w.clear();
        } else {
            w += c;
        }
    }
    return out;
}

struct VocabEntry {
    std::string codes, lang;
    std::vector<std::string> shown;               // the phrases as written
    std::vector<std::vector<std::string>> words;  // ...folded (empty: only shown)
};
const std::vector<VocabEntry>& vocabEntries() {
    static const std::vector<VocabEntry> v = [] {
        std::vector<VocabEntry> out;
        const char* p = kVocabTable;
        if (*p == '\x01') ++p;
        std::string line;
        for (;; ++p) {
            if (*p == '\n' || *p == 0) {
                const size_t a = line.find('|'), b = a == std::string::npos ? a : line.find('|', a + 1);
                if (b != std::string::npos) {
                    VocabEntry e;
                    e.codes = line.substr(0, a);
                    e.lang = line.substr(a + 1, b - a - 1);
                    std::string rest = line.substr(b + 1) + ",";
                    std::replace(rest.begin(), rest.end(), '_', ' ');
                    std::string cur;
                    for (char c : rest) {
                        if (c == ',') {
                            const size_t s = cur.find_first_not_of(' '), t = cur.find_last_not_of(' ');
                            if (s != std::string::npos) {
                                e.shown.push_back(cur.substr(s, t - s + 1));
                                e.words.push_back(foldedWords(e.shown.back()));
                            }
                            cur.clear();
                        } else {
                            cur += c;
                        }
                    }
                    out.push_back(std::move(e));
                }
                line.clear();
                if (*p == 0) break;
            } else {
                line += *p;
            }
        }
        return out;
    }();
    return v;
}

/// A folded word as the dictionary writes it (« tot » → « tôt »), else as it is.
std::string shownWord(const std::string& folded) {
    static const std::map<std::string, std::string> m = [] {
        std::map<std::string, std::string> out;
        for (const VocabEntry& e : vocabEntries())
            for (size_t k = 0; k < e.shown.size(); ++k) {
                out.emplace(fold(e.shown[k]), e.shown[k]);
                // each word of a phrase too (« tôt » of « plus tôt »)
                std::string w;
                for (char c : e.shown[k] + " ") {
                    if (c == ' ' || c == '\'') {
                        if (!w.empty() && w != "\xE2\x80\xA6") out.emplace(fold(w), w);
                        w.clear();
                    } else {
                        w += c;
                    }
                }
            }
        return out;
    }();
    auto it = m.find(folded);
    return it == m.end() ? folded : it->second;
}

/// The codes' sets (characters: never a text of the screen): ! > < ~ the words that negate and order, P B the amounts, G D S
/// the steps a negation or an order names.
constexpr char kMarkerCodes[] = {'!', '>', '<', '~', 0}, kSpecialCodes[] = {'!', '>', '<', '~', 'P', 'B', 0}, kAmountCodes[] = {'P', 'B', 0},
               kStepCodes[] = {'G', 'D', 'S', 0};
bool hasCode(const std::string& codes, const char* set) { return codes.find_first_of(set) != std::string::npos; }

struct Phrase {
    std::vector<std::string> words;
    std::string codes;  // the vocabulary's codes (empty: a power)
    int power = -1;     // a power's index in the list given
};

/// The vocabulary (folded words) and the powers' names, the longest phrases first.
std::vector<Phrase> vocabulary(const std::vector<TasAdvicePower>& powers) {
    std::vector<Phrase> v;
    std::set<std::string> seen;
    for (const VocabEntry& e : vocabEntries())
        for (const auto& w : e.words) {
            if (w.empty()) continue;
            std::string key = e.codes + ":";
            for (const std::string& x : w) key += x + " ";
            if (seen.insert(key).second) v.push_back({w, e.codes, -1});
        }
    for (size_t k = 0; k < powers.size(); ++k)
        for (const std::string& name : powers[k].names) {
            Phrase p;
            p.power = static_cast<int>(k);
            p.words = foldedWords(name);
            if (p.words.empty()) continue;
            v.push_back(p);
            // Its first word alone when it names it well enough (« onde », « ruée », « bouclier »).
            if (p.words.size() > 1 && p.words[0].size() >= 4 && p.words[0] != "nova" && p.words[0] != "triple" && p.words[0] != "double")
                v.push_back({{p.words[0]}, {}, p.power});
        }
    std::stable_sort(v.begin(), v.end(), [](const Phrase& a, const Phrase& b) { return a.words.size() > b.words.size(); });
    return v;
}

// ------------------------------------------------------------------ 2.121: numbers, durations

/// The numbers in words (« _ » between them, never a text of the screen): « dix-sept » is read as « dix » + « sept ».
const std::map<std::string, int>& numberWords() {
    static const std::map<std::string, int> m = [] {
        std::map<std::string, int> out;
        for (const std::string& w : wordsOf("un=1_une=1_deux=2_trois=3_quatre=4_cinq=5_six=6_sept=7_huit=8_neuf=9_dix=10_onze=11_douze=12_treize=13_quatorze=14_quinze=15_seize=16_vingt=20_"
                                            "one=1_two=2_three=3_four=4_five=5_six=6_seven=7_eight=8_nine=9_ten=10_eleven=11_twelve=12_thirteen=13_fourteen=14_fifteen=15_sixteen=16_"
                                            "seventeen=17_eighteen=18_nineteen=19_twenty=20")) {
            const size_t e = w.find('=');
            out.emplace(w.substr(0, e), std::atoi(w.c_str() + e + 1));
        }
        return out;
    }();
    return m;
}

/// A unit of time: 1 frames, 2 milliseconds, 3 seconds (0: none).
int unitOf(const std::string& f) {
    static const auto frames = wordsOf("images_image_frames_frame_f_img_imgs"), ms = wordsOf("ms_msec_millisecondes_milliseconde_milliseconds_millisecond"),
                      s = wordsOf("s_sec_secs_seconde_secondes_second_seconds");  // (never a text of the screen)
    auto in = [&](const std::vector<std::string>& w) { return std::find(w.begin(), w.end(), f) != w.end(); };
    return in(frames) ? 1 : in(ms) ? 2 : in(s) ? 3 : 0;
}

/// A number at t[i]: digits (« 12 », « 0,1 »), a number written with its unit (« 12f », « 100ms », « 0,1s »), a number in
/// words (« douze », « dix-sept », « twelve »): its value, the words it takes, its unit when written with it.
struct Num {
    double v = 0.0;
    size_t n = 0;
    int unit = 0;
};
Num numberAt(const std::vector<Tok>& t, size_t i) {
    if (i >= t.size() || t[i].used) return {};
    const std::string& f = t[i].f;
    size_t k = 0;
    bool mark = false;
    while (k < f.size() && (isDigit(f[k]) || (!mark && (f[k] == ',' || f[k] == '.') && k > 0 && k + 1 < f.size() && isDigit(f[k + 1])))) {
        if (!isDigit(f[k])) mark = true;
        ++k;
    }
    if (k > 0) {
        if (k > 8) return {};
        std::string d = f.substr(0, k);
        std::replace(d.begin(), d.end(), ',', '.');
        const double v = std::strtod(d.c_str(), nullptr);
        if (k == f.size()) return {v, 1, 0};
        if (const int u = unitOf(f.substr(k))) return {v, 1, u};
        return {};  // « 2e », « 1er »: an ordinal, not a number
    }
    const auto& words = numberWords();
    if (f == "dix" && i + 1 < t.size() && !t[i + 1].used && t[i + 1].clause == t[i].clause) {
        const std::string& g = t[i + 1].f;
        if (g == "sept" || g == "huit" || g == "neuf") return {10.0 + words.at(g), 2, 0};
    }
    if (auto it = words.find(f); it != words.end()) return {static_cast<double>(it->second), 1, 0};
    return {};
}

/// A duration at t[i] (a number and its unit), in frames at 120 Hz, rounded, bounded like « N images » (1 to 120).
struct Dur {
    size_t n = 0;
    int frames = 0;
};
Dur durationAt(const std::vector<Tok>& t, size_t i) {
    const Num num = numberAt(t, i);
    if (num.n == 0) return {};
    size_t after = i + num.n;
    int unit = num.unit;
    if (!unit && after < t.size() && !t[after].used && t[after].clause == t[i].clause) {
        unit = unitOf(t[after].f);
        if (unit) ++after;
    }
    if (!unit) return {};
    const double fr = unit == 1 ? num.v : unit == 2 ? num.v * 120.0 / 1000.0 : num.v * 120.0;
    if (!(fr > 0.0) || fr > 1.0e6) return {};
    return {after - i, static_cast<int>(std::clamp<long>(std::lround(fr), 1L, 120L))};
}

// ------------------------------------------------------------------ 2.121: the words known, typos, word forms

/// What a known word means (a typo is corrected only towards one meaning).
enum class Sense { Code, Word, Power, Enemy, Learned, Target, Unit, Number, Filler, Plain, Join, Marker };
struct Lexicon {
    std::unordered_map<std::string, std::pair<Sense, std::string>> words;
    void add(const std::string& w, Sense s, const std::string& what) {
        if (!w.empty()) words.emplace(w, std::make_pair(s, what));
    }
    const std::pair<Sense, std::string>* find(const std::string& w) const {
        auto it = words.find(w);
        return it == words.end() ? nullptr : &it->second;
    }
};
/// A typo or a word form may become a word of these senses (never a word that only joins the others).
bool candidate(Sense s) { return s == Sense::Code || s == Sense::Word || s == Sense::Power || s == Sense::Enemy || s == Sense::Learned || s == Sense::Target || s == Sense::Unit; }
std::string meaningOf(const std::pair<Sense, std::string>& s) {
    static const char* const kNames[] = {"code", "word", "power", "enemy", "learned", "target", "unit", "number", "filler", "plain", "join", "marker"};
    return s.first == Sense::Filler || s.first == Sense::Join ? std::string(kNames[static_cast<int>(s.first)]) : std::string(kNames[static_cast<int>(s.first)]) + ":" + s.second;
}

/// The words known whatever the level (the vocabulary, the arenas' words, the joints, the fillers, numbers and units, and
/// some common words never corrected into the vocabulary: « sauf » is no « saut », « cours » no « court »).
const Lexicon& staticLexicon() {
    static const Lexicon lex = [] {
        Lexicon l;
        for (const VocabEntry& e : vocabEntries())
            for (const auto& w : e.words)
                if (w.size() == 1) {
                    const bool marker = hasCode(e.codes, kMarkerCodes);
                    l.add(w[0], marker ? Sense::Marker : Sense::Code, e.codes);
                }
        for (const VocabEntry& e : vocabEntries())
            for (const auto& w : e.words)
                for (const std::string& x : w) l.add(x, Sense::Word, x);
        const TargetWords& tw = targetWords();
        for (const auto* list : {&tw.spare, &tw.avoid, &tw.kill, &tw.faster, &tw.first, &tw.left, &tw.right, &tw.pronoun, &tw.around})
            for (const auto& p : *list)
                for (const std::string& x : p) l.add(x, Sense::Target, x);
        for (const std::string& x : wordsOf("et_and_puis_then_mais_but_ensuite")) l.add(x, Sense::Join, x);
        for (const std::string& x : fillerWords()) l.add(x, Sense::Filler, x);
        // (common words never corrected, « _ » between them: never a text of the screen)
        for (const std::string& x : wordsOf("sauf_cours_courir_courez_coure_courant_plate_plates_laser_vers_sous_haut_bas_mur_murs_sol_wall_ground_trop_mieux_moins_sens_main_mains"))
            l.add(x, Sense::Plain, x);
        for (const auto& [w, n] : numberWords()) l.add(w, Sense::Number, std::to_string(n));
        for (const std::string& x : wordsOf("images_image_frames_frame_img_imgs_msec_millisecondes_milliseconde_milliseconds_millisecond_sec_secs_secondes_seconds"))
            l.add(x, Sense::Unit, x);
        return l;
    }();
    return lex;
}

/// The words a learned notion stands for (folded; none: not a notion that can be learned).
std::vector<std::string> canonical(const std::string& notion, const std::vector<TasAdvicePower>& powers);

Lexicon lexicon(const std::vector<TasAdvicePower>& powers, const std::vector<TasAdviceEnemy>& enemies, const std::vector<TasLearnedWord>& learned) {
    Lexicon l = staticLexicon();
    for (const TasAdvicePower& p : powers)
        for (const std::string& name : p.names)
            for (const std::string& w : foldedWords(name)) l.add(w, Sense::Power, p.id);
    for (const TasAdviceEnemy& e : enemies)
        for (const std::string& w : e.words) l.add(w, Sense::Enemy, w);
    for (const TasLearnedWord& w : learned)
        if (!canonical(w.notion, powers).empty()) l.add(w.word, Sense::Learned, w.notion);
    return l;
}

/// The optimal string alignment distance (a letter wrong, missing, extra, or two swapped), `cap` + 1 beyond it.
int osa(const std::string& a, const std::string& b, int cap) {
    const size_t n = a.size(), m = b.size();
    if (static_cast<int>(n > m ? n - m : m - n) > cap) return cap + 1;
    std::vector<std::vector<int>> d(n + 1, std::vector<int>(m + 1, 0));
    for (size_t i = 0; i <= n; ++i) d[i][0] = static_cast<int>(i);
    for (size_t j = 0; j <= m; ++j) d[0][j] = static_cast<int>(j);
    for (size_t i = 1; i <= n; ++i) {
        int rowMin = cap + 1;
        for (size_t j = 1; j <= m; ++j) {
            const int cost = a[i - 1] == b[j - 1] ? 0 : 1;
            d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + cost});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
            rowMin = std::min(rowMin, d[i][j]);
        }
        if (rowMin > cap) return cap + 1;
    }
    return std::min(d[n][m], cap + 1);
}

bool plainLetters(const std::string& f) {
    return !f.empty() && std::all_of(f.begin(), f.end(), [](char c) { return c >= 'a' && c <= 'z'; });
}

/// A word with a letter wrong, missing, extra or swapped (two for a known word of 8 letters or more; never under 4
/// letters): the known word, when every word at that distance means the same (« glisade » → « glissade »).
std::optional<std::string> correction(const std::string& f, const Lexicon& lex) {
    if (f.size() < 4 || f.size() > TasAdviceWords::kMaxWord || !plainLetters(f)) return std::nullopt;
    int best = 3;
    std::vector<const std::string*> at;
    for (const auto& [w, sense] : lex.words) {
        if (w.size() < 4) continue;
        const int maxd = w.size() >= 8 ? 2 : 1;
        const int d = osa(f, w, maxd);
        if (d > maxd || d > best) continue;
        if (d < best) best = d, at.clear();
        at.push_back(&w);
    }
    if (at.empty()) return std::nullopt;
    std::string meaning;
    const std::string* pick = nullptr;
    for (const std::string* w : at) {
        const auto* s = lex.find(*w);
        if (!candidate(s->first)) return std::nullopt;  // (as close to a word that only joins the others: never guessed)
        const std::string m = meaningOf(*s);
        if (meaning.empty()) meaning = m;
        else if (m != meaning) return std::nullopt;  // two meanings: never guessed
        if (!pick || *w < *pick) pick = w;
    }
    return *pick;
}

/// A form of a known word (« sautez », « sautant », « glissez », « glissées », « jumped », « dashing », « tapped »): that
/// word. Each ending gives back only what it may come from (a French verb its stem, its stem + e or + er; « s » its
/// stem alone: « lats » is no « late »).
std::optional<std::string> wordForm(const std::string& f, const Lexicon& lex) {
    // (the endings of French and English forms, the longest first, and what each one may come from: 0 the stem, 1 the
    // stem or + e, 2 the stem, + e or + er, 3 the stem or its last consonant once (« tapped »); never a text of the screen)
    static const std::vector<std::pair<std::string, int>> kEndings = [] {
        std::vector<std::pair<std::string, int>> out;
        for (const std::string& w : wordsOf("issons=2_issez=2_erons=2_aient=2_erez=2_ions=2_ing=3_iez=2_ant=2_ent=2_ons=2_ait=2_ais=2_ees=1_ed=3_ez=2_er=0_es=1_ee=1_ly=0_e=0_s=0")) {
            const size_t e = w.find('=');
            out.push_back({w.substr(0, e), w[e + 1] - '0'});
        }
        return out;
    }();
    if (f.size() < 4 || !plainLetters(f)) return std::nullopt;
    for (const auto& [e, from] : kEndings) {
        if (f.size() < e.size() + 3 || f.compare(f.size() - e.size(), e.size(), e) != 0) continue;
        const std::string stem = f.substr(0, f.size() - e.size());
        std::vector<std::string> cands = {stem};
        if (from == 1 || from == 2 || from == 3) cands.push_back(stem + 'e');
        if (from == 2) cands.push_back(stem + 'e' + 'r');
        if (from == 3 && stem.size() >= 4 && stem[stem.size() - 1] == stem[stem.size() - 2]) cands.push_back(stem.substr(0, stem.size() - 1));  // « tapped » → tap
        for (const std::string& c : cands)
            if (const auto* s = lex.find(c); s && candidate(s->first)) return c;
    }
    return std::nullopt;
}

/// The words of `t` read as the parser understands them: a learned word becomes its notion's words, a form its word,
/// a typo its word (said in `fixes`, unless it is among `asTyped`).
std::vector<Tok> normalise(const std::vector<Tok>& in, const Lexicon& lex, const std::vector<TasAdvicePower>& powers, const std::vector<std::string>& asTyped,
                           std::vector<TasAdviceFix>& fixes) {
    std::vector<Tok> out;
    for (const Tok& x0 : in) {
        Tok x = x0;
        const auto* s = lex.find(x.f);
        if (s && s->first == Sense::Learned) {
            bool first = true;
            for (const std::string& w : canonical(s->second, powers)) {
                Tok y = x;
                y.f = w;
                y.brk = first && x.brk;
                first = false;
                out.push_back(std::move(y));
            }
            continue;
        }
        if (s || std::any_of(x.f.begin(), x.f.end(), isDigit)) {
            out.push_back(std::move(x));
            continue;
        }
        if (auto form = wordForm(x.f, lex)) {
            x.f = *form;
            out.push_back(std::move(x));
            continue;
        }
        const bool keepTyped = std::find(asTyped.begin(), asTyped.end(), x.f) != asTyped.end() || std::find(asTyped.begin(), asTyped.end(), x.raw) != asTyped.end();
        if (!keepTyped)
            if (auto fix = correction(x.f, lex)) {
                const TasAdviceFix fx{x.raw, shownWord(*fix)};
                auto it = std::find(fixes.begin(), fixes.end(), fx);
                if (it == fixes.end() && fixes.size() < 12) it = fixes.insert(fixes.end(), fx);
                if (it != fixes.end()) x.fix = static_cast<int>(it - fixes.begin());
                x.f = *fix;
            }
        out.push_back(std::move(x));
    }
    return out;
}

std::string holdLabel(const char* press, TasAdvice::Hold h, int exact, bool keep = false) {
    char b[120];
    switch (h) {
        case TasAdvice::Hold::Long: std::snprintf(b, sizeof b, "%s : long (%d à %d images)", press, TasAdvice::kLongLo, TasAdvice::kLongHi); break;
        case TasAdvice::Hold::Short: std::snprintf(b, sizeof b, "%s : court (%d à %d images)", press, TasAdvice::kShortLo, TasAdvice::kShortHi); break;
        case TasAdvice::Hold::Exact:
            if (exact == 1) std::snprintf(b, sizeof b, "%s : 1 image", press);
            else std::snprintf(b, sizeof b, "%s : %d images", press, exact);
            break;
        default:
            // 2.121: « garde le même saut »: the best run's own hold there
            if (keep) std::snprintf(b, sizeof b, "%s : comme la meilleure course", press);
            else std::snprintf(b, sizeof b, "%s : toutes les durées", press);
            break;
    }
    return b;
}

std::string powerName(const std::string& id, const std::vector<TasAdvicePower>& powers) {
    for (const TasAdvicePower& p : powers)
        if (p.id == id && !p.names.empty()) return p.names.front();
    return id;
}

}  // namespace

std::pair<int, int> TasAdvice::holdRange(Hold h, int exact) {
    switch (h) {
        case Hold::Long: return {kLongLo, kLongHi};
        case Hold::Short: return {kShortLo, kShortHi};
        case Hold::Exact: return {std::clamp(exact, 1, 120), std::clamp(exact, 1, 120)};
        default: return {0, 0};
    }
}

Json TasAdvice::toJson() const {
    const char* k = kind == Kind::Splice   ? "splice"
                    : kind == Kind::Config ? "config"
                    : kind == Kind::Forget ? "forget"
                    : kind == Kind::Apply  ? "apply"
                    : kind == Kind::Target ? "target"
                    : kind == Kind::Retry  ? "retry"
                    : kind == Kind::Focus   ? "focus"
                    : kind == Kind::Threads ? "threads"
                                            : "trajectory";
    Json j = {{"id", id},
              {"kind", k},
              {"rect", Json::array({std::lround(x0), std::lround(y0), std::lround(x1), std::lround(y1)})},
              {"section", section},
              {"jump", jumpId(jump)},
              {"hold1", holdId(hold1)},
              {"hold2", holdId(hold2)},
              {"slide", slide},
              {"when", whenId(when)},
              {"powers", powers},
              {"minutes", minutes},
              {"text", text}};
    if (config != 0) j["config"] = tasHex(config);
    if (hold1 == Hold::Exact) j["exact1"] = exact1;
    if (hold2 == Hold::Exact) j["exact2"] = exact2;
    if (!targets.empty()) {
        Json t = Json::array();
        for (const TasAdviceTarget& x : targets) t.push_back({{"id", x.id}, {"goal", tasTargetGoalId(x.goal)}, {"name", x.name}, {"side", x.side}});
        j["targets"] = t;
    }
    if (kind == Kind::Threads) j["threads"] = threads;
    if (kind == Kind::Retry) {
        j["level"] = level;
        j["category"] = category;
        j["startFrame"] = startFrame;
    }
    // 2.121: the nuances (only when said: an older tool reads the rest as before).
    if (noSlide) j["noSlide"] = true;
    if (noDouble) j["noDouble"] = true;
    if (!noPowers.empty()) j["noPowers"] = noPowers;
    if (when != When::Any && shiftHi > 0) j["shift"] = Json::array({shiftLo, shiftHi});
    if (keep) j["keep"] = true;
    if (!order.empty()) {
        j["order"] = order;
        if (during) j["during"] = true;
    }
    return j;
}

std::optional<TasAdvice> TasAdvice::fromJson(const Json& j) {
    if (!j.is_object()) return std::nullopt;
    TasAdvice a;
    a.id = jget<int>(j, "id", 0);
    if (a.id <= 0 || a.id > 1000000) return std::nullopt;
    const std::string kind = jstr(j, "kind");
    if (kind == "splice") a.kind = Kind::Splice;
    else if (kind == "config") a.kind = Kind::Config;
    else if (kind == "forget") a.kind = Kind::Forget;
    else if (kind == "target") a.kind = Kind::Target;
    else if (kind == "retry") a.kind = Kind::Retry;
    else if (kind == "focus") a.kind = Kind::Focus;
    else if (kind == "threads") a.kind = Kind::Threads;
    else if (kind != "trajectory") return std::nullopt;  // (« apply » is the tool's own)
    if (a.kind == Kind::Threads) {
        // 2.109: a command (no frame, no words): the essayeurs wanted.
        a.threads = jget<int>(j, "threads", 0);
        if (a.threads < 1 || a.threads > kMaxThreads) return std::nullopt;
        return a;
    }
    if ((a.kind == Kind::Config || a.kind == Kind::Forget || a.kind == Kind::Retry) && !tasHexParse(jstr(j, "config"), a.config)) return std::nullopt;
    auto plainId = [](const std::string& id, size_t max) {
        return !id.empty() && id.size() <= max &&
               std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
    };
    if (a.kind == Kind::Target) {
        // 2.106: the enemies (their spawn object, a goal among four, a short name, a side), 1 to kMaxTargets.
        const Json t = jfield(j, "targets", Json::array());
        if (!t.is_array() || t.empty() || t.size() > static_cast<size_t>(kMaxTargets)) return std::nullopt;
        for (const Json& x : t) {
            if (!x.is_object()) return std::nullopt;
            TasAdviceTarget g;
            g.id = jstr(x, "id");
            if (!plainId(g.id, 32) || !tasTargetGoalFromId(jstr(x, "goal"), g.goal)) return std::nullopt;
            g.name = jstr(x, "name");
            if (g.name.size() > 48) {
                size_t n = 48;  // (never half a character)
                while (n > 0 && (static_cast<unsigned char>(g.name[n]) & 0xC0) == 0x80) --n;
                g.name.resize(n);
            }
            g.side = std::clamp(jget<int>(x, "side", 0), -1, 1);
            a.targets.push_back(std::move(g));
        }
    }
    if (a.kind == Kind::Retry) {
        a.level = jstr(j, "level");
        a.category = jstr(j, "category");
        a.startFrame = jget<int>(j, "startFrame", -1);
        if (!plainId(a.level, 64) || !plainId(a.category, 32) || a.startFrame < 0 || a.startFrame > 10000000) return std::nullopt;
    }
    const Json r = jfield(j, "rect", Json::array());
    if (!r.is_array() || r.size() != 4) return std::nullopt;
    float v[4];
    for (size_t k = 0; k < 4; ++k) {
        if (!r[k].is_number()) return std::nullopt;
        v[k] = static_cast<float>(std::clamp(r[k].get<double>(), -1.0e6, 1.0e6));
    }
    a.x0 = v[0], a.y0 = v[1], a.x1 = v[2], a.y1 = v[3];
    if (a.x1 < a.x0 || a.y1 < a.y0) return std::nullopt;
    a.section = std::clamp(jget<int>(j, "section", 0), 0, 32);
    if (a.kind == Kind::Focus && a.section <= 0) return std::nullopt;
    const std::string jump = jstr(j, "jump", "any");
    if (jump == "none") a.jump = Jump::None;
    else if (jump == "single") a.jump = Jump::Single;
    else if (jump == "double") a.jump = Jump::Double;
    else if (jump != "any") return std::nullopt;
    auto hold = [&](const char* k, Hold& h) {
        const std::string s = jstr(j, k, "any");
        if (s == "long") h = Hold::Long;
        else if (s == "short") h = Hold::Short;
        else if (s == "exact") h = Hold::Exact;
        else if (s != "any") return false;
        return true;
    };
    if (!hold("hold1", a.hold1) || !hold("hold2", a.hold2)) return std::nullopt;
    a.exact1 = std::clamp(jget<int>(j, "exact1", 0), 0, 120);
    a.exact2 = std::clamp(jget<int>(j, "exact2", 0), 0, 120);
    if ((a.hold1 == Hold::Exact && a.exact1 <= 0) || (a.hold2 == Hold::Exact && a.exact2 <= 0)) return std::nullopt;
    a.slide = jget<bool>(j, "slide", false);
    const std::string when = jstr(j, "when", "any");
    if (when == "earlier") a.when = When::Earlier;
    else if (when == "later") a.when = When::Later;
    else if (when != "any") return std::nullopt;
    if (const Json p = jfield(j, "powers", Json::array()); p.is_array())
        for (const Json& x : p) {
            if (!x.is_string() || a.powers.size() >= 4) return std::nullopt;
            const std::string id = x.get<std::string>();
            if (id.empty() || id.size() > 32 || !std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }))
                return std::nullopt;
            a.powers.push_back(id);
        }
    // 2.121: the negations, a shift, the same maneuver, an order (each bounded: an unknown step, a power id that is no id,
    // a shift inside out or an order the optimizer cannot play refuse the advice).
    a.noSlide = jget<bool>(j, "noSlide", false);
    a.noDouble = jget<bool>(j, "noDouble", false);
    if (const Json p = jfield(j, "noPowers", Json::array()); p.is_array())
        for (const Json& x : p) {
            if (!x.is_string() || a.noPowers.size() >= 4) return std::nullopt;
            const std::string id = x.get<std::string>();
            if (id.empty() || id.size() > 32 || !std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }))
                return std::nullopt;
            a.noPowers.push_back(id);
        }
    if (const Json s = jfield(j, "shift"); !s.is_null()) {
        if (!s.is_array() || s.size() != 2 || !s[0].is_number_integer() || !s[1].is_number_integer()) return std::nullopt;
        const int64_t lo = s[0].get<int64_t>(), hi = s[1].get<int64_t>();
        if (lo < 1 || hi < lo || hi > kMaxShift) return std::nullopt;
        if (a.when != When::Any) a.shiftLo = static_cast<int>(lo), a.shiftHi = static_cast<int>(hi);
    }
    a.keep = jget<bool>(j, "keep", false);
    if (const Json o = jfield(j, "order"); !o.is_null()) {
        if (!o.is_array() || o.size() > 4) return std::nullopt;
        for (const Json& x : o) {
            if (!x.is_string()) return std::nullopt;
            a.order.push_back(x.get<std::string>());
        }
        a.during = jget<bool>(j, "during", false);
        if (!tasAdviceOrderPlayable(a.order, a.during)) return std::nullopt;
    }
    a.minutes = std::clamp(jget<int>(j, "minutes", kDefaultMinutes), 1, kMaxMinutes);
    a.text = jstr(j, "text");
    if (a.text.size() > kMaxText) {
        size_t n = kMaxText;
        while (n > 0 && (static_cast<unsigned char>(a.text[n]) & 0xC0) == 0x80) --n;
        a.text.resize(n);
    }
    return a;
}

Json tasAdviceFileJson(const std::vector<TasAdvice>& advice) {
    Json a = Json::array();
    for (const TasAdvice& x : advice) a.push_back(x.toJson());
    return {{"format", kTasAdviceFormat}, {"advice", a}};
}

std::vector<TasAdvice> tasAdviceFileParse(const std::string& text) {
    std::vector<TasAdvice> out;
    const Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || jstr(j, "format") != kTasAdviceFormat) return out;
    if (const Json a = jfield(j, "advice", Json::array()); a.is_array())
        for (size_t advice = 0, commands = 0; const Json& x : a) {
            if (advice >= static_cast<size_t>(TasAdvice::kMaxAdvice) && commands >= 4) break;
            if (auto v = TasAdvice::fromJson(x)) {
                // (a command — the essayeurs — never counts among the advice)
                size_t& n = v->kind == TasAdvice::Kind::Threads ? commands : advice;
                if (n >= (v->kind == TasAdvice::Kind::Threads ? 4u : static_cast<size_t>(TasAdvice::kMaxAdvice))) continue;
                bool dup = false;
                for (const TasAdvice& o : out) dup = dup || o.id == v->id;
                if (!dup) out.push_back(std::move(*v)), ++n;
            }
        }
    return out;
}

fs::path tasAdviceFileFor(const fs::path& progressFile) {
    fs::path p = progressFile;
    return p.replace_extension(".advice.json");
}

// ------------------------------------------------------------------ 2.106: the enemies of an arena

const char* tasTargetGoalId(TasAdviceTarget::Goal g) {
    switch (g) {
        case TasAdviceTarget::Goal::Faster: return "faster";
        case TasAdviceTarget::Goal::Spare: return "spare";
        case TasAdviceTarget::Goal::Avoid: return "avoid";
        default: return "first";
    }
}

bool tasTargetGoalFromId(const std::string& s, TasAdviceTarget::Goal& out) {
    if (s == "first") out = TasAdviceTarget::Goal::First;
    else if (s == "faster") out = TasAdviceTarget::Goal::Faster;
    else if (s == "spare") out = TasAdviceTarget::Goal::Spare;
    else if (s == "avoid") out = TasAdviceTarget::Goal::Avoid;
    else return false;
    return true;
}

std::string tasTargetLabel(const TasAdviceTarget& t) {
    const std::string name = t.name.empty() ? std::string("ennemi") : t.name;
    if (t.side < 0) return name + " de gauche (" + t.id + ")";
    if (t.side > 0) return name + " de droite (" + t.id + ")";
    return name + " (" + t.id + ")";
}

std::string tasTargetGoalLabel(TasAdviceTarget::Goal g) {
    switch (g) {
        case TasAdviceTarget::Goal::Faster: return "Tuer plus vite";
        case TasAdviceTarget::Goal::Spare: return "Ne pas tuer (le dernier dans une arène)";
        case TasAdviceTarget::Goal::Avoid: return "L'éviter (le dernier dans une arène)";
        default: return "Tuer en premier";
    }
}

std::vector<std::string> tasEnemyWords(const std::string& kind, const std::string& nameFr, const std::string& nameEn, bool flying, bool boss) {
    std::vector<std::string> out;
    auto add = [&](const std::string& w) {
        if (w.size() >= 3 && std::find(out.begin(), out.end(), w) == out.end()) out.push_back(w);
    };
    // The TAS's nicknames of some kinds (folded, « _ » between them: never a text of the screen).
    struct Nick {
        const char* kind;
        const char* words;
    };
    static const Nick kNicks[] = {
        {"stalker", "chien_chiens_dog_dogs_loup_loups_wolf_wolves_traqueur_traqueurs_stalker_stalkers"},
        {"sentinel", "sentinelle_sentinelles_sentinel_sentinels_drone_drones"},
        {"glowmite", "glowmite_glowmites_scarabee_scarabees_beetle_beetles_mite_mites"},
        {"golem", "golem_golems"},
    };
    for (const Nick& n : kNicks)
        if (kind == n.kind)
            for (const std::string& w : wordsOf(n.words)) add(w);
    // Its names: every word of four letters or more (« drone », « sentinelle », « golem »…), its id.
    for (const std::string& name : {nameFr, nameEn}) {
        std::string w;
        for (char c : fold(name) + " ") {
            if (c == ' ' || c == '-' || c == '\'') {
                if (w.size() >= 4) add(w);
                w.clear();
            } else {
                w += c;
            }
        }
    }
    add(fold(kind));
    if (flying)
        for (const std::string& w : wordsOf("volant_volants_volante_volantes_flyer_flyers_flier_fliers_flying")) add(w);
    if (boss) add("boss");
    return out;
}

std::string tasEnemyShortName(const std::string& kind, const std::string& nameFr) {
    // (the short names of the nicknamed kinds, French: the dictionary translates them)
    if (kind == "stalker") return "traqueur";
    if (kind == "sentinel") return "sentinelle";
    if (kind == "glowmite") return "glowmite";
    if (kind == "golem") return "golem";
    return nameFr.empty() ? kind : nameFr;
}

namespace {

/// « tue / ne tue pas / évite X … », clause by clause: the targets of a Target advice (true when a verb was
/// found). The words used are marked; `unresolved`: a verb whose enemy could not be told.
bool parseTargets(std::vector<Tok>& t, const std::vector<TasAdviceEnemy>& enemies, const std::string& clicked, TasAdvice& a, std::string& unresolved) {
    using Goal = TasAdviceTarget::Goal;
    const TargetWords& tw = targetWords();
    const auto &kSpare = tw.spare, &kAvoid = tw.avoid, &kKill = tw.kill, &kFaster = tw.faster, &kFirst = tw.first, &kLeft = tw.left, &kRight = tw.right,
               &kPronoun = tw.pronoun, &kAround = tw.around;
    bool any = false;
    const int clauses = t.empty() ? 0 : t.back().clause + 1;
    for (int c = 0; c < clauses; ++c) {
        bool verb = false;
        Goal goal = Goal::First;
        bool spare = false, avoid = false, faster = false, first = false, pronoun = false;
        int side = 0;
        std::vector<const TasAdviceEnemy*> named;
        for (size_t i = 0; i < t.size(); ++i) {
            if (t[i].clause != c || t[i].used) continue;
            if (takePhrase(t, i, kSpare)) spare = verb = true;
            else if (takePhrase(t, i, kAvoid)) avoid = verb = true;
            else if (takePhrase(t, i, kKill)) verb = true;
        }
        if (!verb) continue;
        any = true;
        for (size_t i = 0; i < t.size(); ++i) {
            if (t[i].clause != c || t[i].used) continue;
            if (takePhrase(t, i, kFaster)) faster = true;
            else if (takePhrase(t, i, kFirst)) first = true;
            else if (takePhrase(t, i, kLeft)) side = -1;
            else if (takePhrase(t, i, kRight)) side = 1;
            else {
                // An enemy named by a word of its own (two words first: « drone sentinelle »).
                bool hit = false;
                for (const TasAdviceEnemy& e : enemies)
                    for (const std::string& w : e.words)
                        if (!t[i].used && t[i].f == w) {
                            if (std::find(named.begin(), named.end(), &e) == named.end()) named.push_back(&e);
                            hit = true;
                        }
                if (hit) {
                    t[i].used = true;
                    // (the other enemies named by the same word stay candidates: « volant » names both sentinels)
                    for (size_t k = i + 1; k < t.size() && t[k].clause == c && !t[k].used; ++k) {
                        bool more = false;
                        for (const TasAdviceEnemy* e : named)
                            for (const std::string& w : e->words) more = more || t[k].f == w;
                        if (!more) break;
                        t[k].used = true;
                    }
                } else if (takePhrase(t, i, kPronoun)) {
                    pronoun = true;
                } else if (takePhrase(t, i, kAround)) {
                }
            }
        }
        (void)pronoun;
        goal = spare ? Goal::Spare : avoid ? Goal::Avoid : faster ? Goal::Faster : Goal::First;
        (void)first;
        // Which enemy: those named (among several of a kind, the side said; else those in the frame), else the
        // one clicked, else the only one in the frame.
        std::vector<const TasAdviceEnemy*> cands = named;
        if (cands.empty()) {
            for (const TasAdviceEnemy& e : enemies)
                if (!clicked.empty() && e.id == clicked) cands.push_back(&e);
            if (cands.empty())
                for (const TasAdviceEnemy& e : enemies)
                    if (e.inFrame) cands.push_back(&e);
            if (cands.empty() && enemies.size() == 1) cands.push_back(&enemies.front());
        }
        if (cands.empty()) {
            if (unresolved.empty()) unresolved = "none";
            continue;
        }
        const TasAdviceEnemy* pick = nullptr;
        if (cands.size() == 1) {
            pick = cands.front();
        } else if (side != 0) {
            pick = cands.front();
            for (const TasAdviceEnemy* e : cands)
                if ((side < 0 && e->x < pick->x) || (side > 0 && e->x > pick->x)) pick = e;
        } else {
            std::vector<const TasAdviceEnemy*> inside;
            for (const TasAdviceEnemy* e : cands)
                if (e->inFrame) inside.push_back(e);
            if (inside.size() == 1) pick = inside.front();
        }
        if (!pick) {
            if (unresolved.empty() || unresolved == "none") unresolved = "several";
            continue;
        }
        // The side shown only when several of its kind could be meant.
        int sameKind = 0;
        for (const TasAdviceEnemy& e : enemies) sameKind += e.kind == pick->kind ? 1 : 0;
        bool seen = false;
        for (TasAdviceTarget& x : a.targets)
            if (x.id == pick->id) x.goal = goal, seen = true;
        if (!seen && a.targets.size() < static_cast<size_t>(TasAdvice::kMaxTargets))
            a.targets.push_back({pick->id, goal, pick->name, sameKind > 1 ? (side != 0 ? side : 0) : 0});
        if (sameKind > 1 && side == 0 && !a.targets.empty() && a.targets.back().id == pick->id) {
            // (several of its kind, none said: its side told from where it is among them)
            float lo = pick->x, hi = pick->x;
            for (const TasAdviceEnemy& e : enemies)
                if (e.kind == pick->kind) lo = std::min(lo, e.x), hi = std::max(hi, e.x);
            a.targets.back().side = pick->x <= lo ? -1 : pick->x >= hi ? 1 : 0;
        }
    }
    if (any) a.kind = TasAdvice::Kind::Target;
    return any;
}

}  // namespace

bool tasAdviceOrderPlayable(const std::vector<std::string>& order, bool during, std::string* why) {
    auto fail = [&](const char* w) {
        if (why) *why = w;
        return false;
    };
    if (order.size() < 2 || order.size() > 4) return fail("trop d'étapes");
    auto pos = [&](const char* s) {
        const auto it = std::find(order.begin(), order.end(), s);
        return it == order.end() ? -1 : static_cast<int>(it - order.begin());
    };
    for (size_t k = 0; k < order.size(); ++k) {
        const std::string& s = order[k];
        if (s != "slide" && s != "jump" && s != "double" && s != "power") return fail("étape inconnue");
        if (std::find(order.begin() + static_cast<std::ptrdiff_t>(k) + 1, order.end(), s) != order.end()) return fail("une étape deux fois");
    }
    const int slide = pos("slide"), jump = pos("jump"), dbl = pos("double"), power = pos("power");
    // A slide is Down pressed on the ground: before the jump, never in the air after it.
    if (slide >= 0 && ((jump >= 0 && slide > jump) || (dbl >= 0 && slide > dbl))) return fail("la glissade se fait au sol, avant le saut");
    if (jump >= 0 && dbl >= 0 && dbl < jump) return fail("le 2e appui suit le 1er");
    // « pendant »: the power while the step before it lasts (a jump, a second press, a slide).
    if (during && power <= 0) return fail("« pendant » ne va qu'avec un pouvoir");
    return true;
}

namespace {

/// The words a learned notion stands for (folded; none: not a notion that can be learned).
std::vector<std::string> canonical(const std::string& notion, const std::vector<TasAdvicePower>& powers) {
    if (notion.rfind("power:", 0) == 0) {
        const std::string id = notion.substr(6);
        for (const TasAdvicePower& p : powers)
            if (p.id == id && !p.names.empty()) return foldedWords(p.names.front());
        return {};
    }
    for (const TasAdviceNotion& n : tasAdviceNotions())
        if (n.id == notion && n.learnable) {
            // (the notion's own words: the first French phrase of its code, else its example word)
            static const std::map<std::string, std::string> kCanon = [] {
                std::map<std::string, std::string> m;
                // (folded, « _ » between the words: never a text of the screen)
                for (const std::string& w : wordsOf("jump=saut_double=double.saut_none=sans.saut_keep=meme.saut_long=longtemps_short=court_first=premier_second=deuxieme_"
                                                    "last=dernier_earlier=plus.tot_later=plus.tard_bit=un.peu_lot=beaucoup_slide=glissade_negation=sans_sequence=puis_afterwards=apres_"
                                                    "during=pendant_splice=raccord_kill=tue_spare=epargne_avoid=evite")) {
                    const size_t e = w.find('=');
                    std::string v = w.substr(e + 1);
                    std::replace(v.begin(), v.end(), '.', ' ');
                    m.emplace(w.substr(0, e), v);
                }
                return m;
            }();
            auto it = kCanon.find(notion);
            if (it == kCanon.end()) return {};
            std::vector<std::string> out;
            std::string w;
            for (char c : it->second + " ") {
                if (c == ' ') {
                    if (!w.empty()) out.push_back(w);
                    w.clear();
                } else {
                    w += c;
                }
            }
            return out;
        }
    return {};
}

/// The order's steps named in French (the dictionary translates them).
std::string stepName(const std::string& s, const TasAdvice& a, const std::vector<TasAdvicePower>& powers);

}  // namespace

TasAdviceParse tasParseAdvice(const std::string& text, const std::vector<TasAdvicePower>& powers, const std::vector<TasAdviceEnemy>& enemies,
                              const std::string& clicked, const std::vector<TasLearnedWord>& learned, const std::vector<std::string>& asTyped) {
    TasAdviceParse out;
    TasAdvice& a = out.advice;
    a.text = text.size() > TasAdvice::kMaxText ? text.substr(0, TasAdvice::kMaxText) : text;
    std::vector<std::string> typed;
    for (const std::string& w : asTyped) typed.push_back(fold(w));
    const Lexicon lex = lexicon(powers, enemies, learned);
    std::vector<TasAdviceFix> fixes;
    std::vector<Tok> t = normalise(lexWords(a.text), lex, powers, typed, fixes);
    assignClauses(t);
    auto note = [&](const std::string& n) {
        if (std::find(out.notes.begin(), out.notes.end(), n) == out.notes.end() && out.notes.size() < 8) out.notes.push_back(n);
    };
    // What is left: the joining words understood, the others not (as written); a correction kept only for a word understood.
    auto finish = [&] {
        for (const Tok& x : t) {
            if (x.fix >= 0 && x.used && std::find(out.fixes.begin(), out.fixes.end(), fixes[static_cast<size_t>(x.fix)]) == out.fixes.end())
                out.fixes.push_back(fixes[static_cast<size_t>(x.fix)]);
            if (x.used || filler(x.f)) continue;
            if (std::find(out.unknown.begin(), out.unknown.end(), x.raw) == out.unknown.end() && out.unknown.size() < 12) out.unknown.push_back(x.raw);
        }
    };
    // 2.106: « tue / ne tue pas / évite X »: the enemies of an arena given a priority (the jumps' words do not apply).
    if (parseTargets(t, enemies, clicked, a, out.unresolved)) {
        finish();
        return out;
    }
    const std::vector<Phrase> vocab = vocabulary(powers);
    // Per clause: a duration said (and a number of frames), a press named (1, 2; 9: the last).
    struct Clause {
        TasAdvice::Hold hold = TasAdvice::Hold::Any;
        int exact = 0;
        int press = 0;
    };
    std::vector<Clause> clauses(t.empty() ? 1 : static_cast<size_t>(t.back().clause) + 1);
    // 2.121: the steps said (an order is between two of them) and the words that order them.
    struct Step {
        char kind = 'S';  // G a slide, S a jump, D a double jump, 1 the first press, 2 the second, P a power
        std::string power;
        size_t tok = 0;
        int clause = 0;
    };
    struct Mark {
        char type = '>';  // > then / before, < after, ~ during
        size_t tok = 0;
        int clause = 0;
        bool join = false;  // « puis », « then »: between two clauses
    };
    std::vector<Step> steps;
    std::vector<Mark> marks;
    for (size_t i = 0; i < t.size(); ++i)
        if (t[i].then) marks.push_back({'>', i, t[i].clause, true});
    bool firstSaid = false, secondSaid = false, thirdSaid = false;
    TasAdvice::Jump jump = TasAdvice::Jump::Any;

    auto matches = [&](size_t i, const Phrase& p) {
        if (i + p.words.size() > t.size()) return false;
        for (size_t k = 0; k < p.words.size(); ++k)
            if (t[i + k].used || t[i + k].clause != t[i].clause || t[i + k].f != p.words[k]) return false;
        return true;
    };
    auto find = [&](size_t i, auto&& want) -> const Phrase* {
        if (i >= t.size()) return nullptr;
        for (const Phrase& p : vocab)
            if (want(p) && matches(i, p)) return &p;
        return nullptr;
    };
    auto use = [&](size_t from, size_t to) {  // [from, to)
        for (size_t k = from; k < to && k < t.size(); ++k) t[k].used = true;
    };
    auto special = [](const Phrase& p) { return p.power < 0 && hasCode(p.codes, kSpecialCodes); };
    auto isWhen = [](const Phrase& p) { return p.power < 0 && (p.codes == "E" || p.codes == "T"); };
    auto isAmount = [](const Phrase& p) { return p.power < 0 && (p.codes == "P" || p.codes == "B"); };
    auto isNeg = [](const Phrase& p) { return p.power < 0 && p.codes == "!"; };
    auto isOrder = [](const Phrase& p) { return p.power < 0 && (p.codes == ">" || p.codes == "<" || p.codes == "~"); };
    auto isStep = [&](const Phrase& p) { return p.power >= 0 || (!special(p) && hasCode(p.codes, kStepCodes)); };
    auto isPlain = [&](const Phrase& p) { return !special(p); };
    auto sameClause = [&](size_t i, size_t j) { return j < t.size() && t[j].clause == t[i].clause; };
    auto articles = [&](size_t i, size_t j) {
        // (the articles between a negation and its step: « sans le dash », « without the wave »)
        static const std::vector<std::string> kArticles = wordsOf("le_la_les_l_de_d_du_des_un_une_the_a_an_any_ton_ta_tes_your");
        for (int k = 0; k < 2 && sameClause(i, j) && !t[j].used && std::find(kArticles.begin(), kArticles.end(), t[j].f) != kArticles.end(); ++k) ++j;
        return j;
    };
    // « plus tôt de 3 images », « earlier by 2 frames »: the shift said after the word.
    auto shiftAfter = [&](size_t i, size_t j) {
        if (!sameClause(i, j) || t[j].used || (t[j].f != "de" && t[j].f != "d" && t[j].f != "by")) return;
        const Dur d = durationAt(t, j + 1);
        if (d.n == 0 || !sameClause(i, j + 1)) return;
        a.shiftLo = a.shiftHi = std::clamp(d.frames, 1, TasAdvice::kMaxShift);
        use(j, j + 1 + d.n);
    };
    auto setWhen = [&](const Phrase& w, int lo, int hi) {
        a.when = w.codes == "E" ? TasAdvice::When::Earlier : TasAdvice::When::Later;
        a.shiftLo = std::clamp(lo, 0, TasAdvice::kMaxShift);
        a.shiftHi = std::clamp(hi, a.shiftLo, TasAdvice::kMaxShift);
    };
    auto negate = [&](const Phrase& s) {
        if (s.power >= 0) {
            const TasAdvicePower& pw = powers[static_cast<size_t>(s.power)];
            if (pw.inLevel && std::find(a.noPowers.begin(), a.noPowers.end(), pw.id) == a.noPowers.end() && a.noPowers.size() < 4) a.noPowers.push_back(pw.id);
        } else if (s.codes.find('G') != std::string::npos) {
            a.noSlide = true;
        } else if (s.codes.find('D') != std::string::npos) {
            a.noDouble = true;
        } else {
            jump = TasAdvice::Jump::None;  // « ne saute pas », « never jump »
        }
    };

    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i].used) continue;
        Clause& c = clauses[static_cast<size_t>(t[i].clause)];
        // 1. A duration (« 12 images », « 12f », « 100 ms », « 0,1 s », « douze images »): a hold; before « plus tôt / plus
        //    tard », a shift; before « après » / « after », a gap (not understood).
        if (const Dur d = durationAt(t, i); d.n > 0 && sameClause(i, i + d.n - 1)) {
            const size_t after = i + d.n;
            if (sameClause(i, after) && !t[after].used && (t[after].f == "apres" || t[after].f == "after")) continue;
            if (const Phrase* w = sameClause(i, after) ? find(after, isWhen) : nullptr) {
                setWhen(*w, d.frames, d.frames);
                use(i, after + w->words.size());
                continue;
            }
            c.hold = TasAdvice::Hold::Exact;
            c.exact = std::clamp(d.frames, 1, 120);
            use(i, after);
            continue;
        }
        // 2. « un peu / beaucoup » before « plus tôt / plus tard »: 1 to 4 frames, 5 to 20.
        if (const Phrase* m = find(i, isAmount)) {
            const size_t at = i + m->words.size();
            if (const Phrase* w = sameClause(i, at) ? find(at, isWhen) : nullptr) {
                if (m->codes == "P") setWhen(*w, TasAdvice::kBitLo, TasAdvice::kBitHi);
                else setWhen(*w, TasAdvice::kLotLo, TasAdvice::kLotHi);
                use(i, at + w->words.size());
                continue;
            }
        }
        // 3. A negation before a step: « pas de glissade », « sans dash », « jamais de double saut », « no slide », « without the wave ».
        if (const Phrase* n = find(i, isNeg)) {
            const size_t j = articles(i, i + n->words.size());
            if (const Phrase* s = sameClause(i, j) ? find(j, isStep) : nullptr) {
                negate(*s);
                use(i, j + s->words.size());
                continue;
            }
        }
        // « ne glisse pas », « ne fais jamais de glissade », « n'utilise pas le dash ».
        if (t[i].f == "ne" || t[i].f == "n") {
            size_t pas = t.size();
            for (size_t k = i + 1; k <= i + 4 && sameClause(i, k); ++k)
                if (!t[k].used && (t[k].f == "pas" || t[k].f == "jamais")) {
                    pas = k;
                    break;
                }
            if (pas < t.size()) {
                const Phrase* s = nullptr;
                size_t at = 0;
                for (size_t j = i + 1; j < pas && !s; ++j)
                    if (const Phrase* q = find(j, isStep); q && j + q->words.size() <= pas) s = q, at = j;
                if (!s) {
                    const size_t j = articles(i, pas + 1);
                    if (const Phrase* q = sameClause(i, j) ? find(j, isStep) : nullptr) s = q, at = j;
                }
                if (s) {
                    negate(*s);
                    use(i, std::max(pas + 1, at + s->words.size()));
                    continue;
                }
            }
        }
        // 4. A word that orders two steps: « avant », « après », « pendant », « before », « after », « during ».
        if (const Phrase* o = find(i, isOrder)) {
            marks.push_back({o->codes[0], i, t[i].clause, false});
            use(i, i + o->words.size());
            continue;
        }
        // 5. The vocabulary, the powers.
        const Phrase* p = find(i, isPlain);
        if (!p) continue;
        use(i, i + p->words.size());
        for (char code : p->codes) {
            switch (code) {
                case 'D':
                    jump = TasAdvice::Jump::Double;
                    steps.push_back({'D', {}, i, t[i].clause});
                    break;
                case 'N': jump = TasAdvice::Jump::None; break;
                case 'S':
                    if (jump == TasAdvice::Jump::Any) jump = TasAdvice::Jump::Single;
                    steps.push_back({'S', {}, i, t[i].clause});
                    break;
                case 'C': c.hold = TasAdvice::Hold::Short; break;
                case 'L':
                    if (c.hold != TasAdvice::Hold::Short) c.hold = TasAdvice::Hold::Long;
                    break;
                case '1':
                    c.press = 1, firstSaid = true;
                    steps.push_back({'1', {}, i, t[i].clause});
                    break;
                case '2':
                    c.press = 2, secondSaid = true;
                    steps.push_back({'2', {}, i, t[i].clause});
                    break;
                case '3': thirdSaid = true; break;
                case 'Z': c.press = 9; break;
                case 'G':
                    a.slide = true;
                    steps.push_back({'G', {}, i, t[i].clause});
                    break;
                case 'E':
                case 'T':
                    if ((code == 'E') != (a.when == TasAdvice::When::Earlier)) a.shiftLo = a.shiftHi = 0;
                    a.when = code == 'E' ? TasAdvice::When::Earlier : TasAdvice::When::Later;
                    shiftAfter(i, i + p->words.size());
                    break;
                case 'R': a.kind = TasAdvice::Kind::Splice; break;
                case 'K': a.keep = true; break;
                default: break;
            }
        }
        if (p->power >= 0) {
            const TasAdvicePower& pw = powers[static_cast<size_t>(p->power)];
            if (!pw.inLevel) {
                note("« " + (pw.names.empty() ? pw.id : pw.names.front()) + " » : pas dans ce niveau");
            } else {
                if (std::find(a.powers.begin(), a.powers.end(), pw.id) == a.powers.end() && a.powers.size() < 4) a.powers.push_back(pw.id);
                steps.push_back({'P', pw.id, i, t[i].clause});
            }
        }
    }
    // The last press: the second of a double jump, else the first; a third: never played (two presses at most).
    for (Clause& c : clauses)
        if (c.press == 9) c.press = jump == TasAdvice::Jump::Double ? 2 : 1, (c.press == 2 ? secondSaid : firstSaid) = true;
    if (thirdSaid) note("3e appui : deux appuis au plus");
    // The holds: to the press their clause names, else to the first one not said yet.
    std::vector<const Clause*> pending;
    bool set1 = false, set2 = false;
    for (const Clause& c : clauses) {
        if (c.hold == TasAdvice::Hold::Any) continue;
        if (c.press == 1 && !set1) a.hold1 = c.hold, a.exact1 = c.exact, set1 = true;
        else if (c.press == 2 && !set2) a.hold2 = c.hold, a.exact2 = c.exact, set2 = true;
        else pending.push_back(&c);
    }
    for (const Clause* c : pending) {
        if (!set1) a.hold1 = c->hold, a.exact1 = c->exact, set1 = true;
        else if (!set2) a.hold2 = c->hold, a.exact2 = c->exact, set2 = true;
    }
    // The jump: as said; else a second press said makes it double, a first one (or a hold) a jump.
    if (jump == TasAdvice::Jump::Any && (secondSaid || set2)) jump = TasAdvice::Jump::Double;
    if (jump == TasAdvice::Jump::Any && (firstSaid || set1)) jump = TasAdvice::Jump::Single;
    // 2.121: what contradicts itself is not sent (said in orange).
    if (a.slide && a.noSlide) {
        note("Glissade et sans glissade : contradictoires");
        a.slide = a.noSlide = false;
    }
    if (jump == TasAdvice::Jump::Double && a.noDouble) {
        note("Double saut et jamais de double saut : contradictoires");
        jump = TasAdvice::Jump::Any;
        a.noDouble = false;
    }
    for (size_t k = 0; k < a.noPowers.size();) {
        auto it = std::find(a.powers.begin(), a.powers.end(), a.noPowers[k]);
        if (it == a.powers.end()) {
            ++k;
            continue;
        }
        std::string name = a.noPowers[k];
        for (const TasAdvicePower& p : powers)
            if (p.id == name && !p.names.empty()) name = p.names.front();
        note("« " + name + " » demandé et refusé : contradictoires");
        a.powers.erase(it);
        a.noPowers.erase(a.noPowers.begin() + static_cast<std::ptrdiff_t>(k));
    }
    a.jump = jump;
    if (a.jump != TasAdvice::Jump::Double) a.hold2 = TasAdvice::Hold::Any, a.exact2 = 0;
    if (a.jump == TasAdvice::Jump::None) a.hold1 = TasAdvice::Hold::Any, a.exact1 = 0;
    if (a.when == TasAdvice::When::Any) a.shiftLo = a.shiftHi = 0;

    // 2.121: an order (« glissade puis double saut », « dash pendant le saut », « dash après le saut »): the step before a
    // word that orders and the step after it (in the same clause, or the clause a « puis » starts). The first of a pair is
    // where its step ends (a double jump: its second press), the second where its step starts (its first press).
    struct Pair {
        std::string a, b, pa, pb;
    };
    std::vector<Pair> pairs;
    bool during = false;
    std::string bad;
    auto endName = [](const Step& s) { return s.kind == 'G' ? "slide" : s.kind == 'D' || s.kind == '2' ? "double" : s.kind == 'P' ? "power" : "jump"; };
    auto startName = [](const Step& s) { return s.kind == 'G' ? "slide" : s.kind == '2' ? "double" : s.kind == 'P' ? "power" : "jump"; };
    for (const Mark& m : marks) {
        const Step* before = nullptr;
        const Step* after = nullptr;
        for (const Step& s : steps) {
            if (s.tok < m.tok && (m.join || s.clause == m.clause)) before = &s;
            if (s.tok > m.tok && !after && s.clause == m.clause) after = &s;
        }
        if (!before || !after) continue;
        if (m.type == '>') {
            pairs.push_back({endName(*before), startName(*after), before->power, after->power});
        } else if (m.type == '<') {
            pairs.push_back({endName(*after), startName(*before), after->power, before->power});
        } else if (before->kind != 'P') {
            bad = "« pendant » ne va qu'avec un pouvoir";
        } else {
            pairs.push_back({startName(*after), "power", after->power, before->power});
            during = true;
        }
    }
    std::vector<std::string> order;
    std::string orderPower;
    for (const Pair& p : pairs) {
        for (const std::string* id : {&p.pa, &p.pb})
            if (!id->empty()) {
                if (!orderPower.empty() && orderPower != *id) bad = "un seul pouvoir par essai";
                orderPower = *id;
            }
        if (p.a == p.b) continue;
        const auto ia = std::find(order.begin(), order.end(), p.a), ib = std::find(order.begin(), order.end(), p.b);
        if (order.empty()) order = {p.a, p.b};
        else if (order.back() == p.a && ib == order.end()) order.push_back(p.b);
        else if (order.front() == p.b && ia == order.end()) order.insert(order.begin(), p.a);
        else if (!(ia != order.end() && ib != order.end() && ia < ib)) bad = "ordre contradictoire";
    }
    if (!order.empty() || !bad.empty()) {
        std::string why = bad;
        for (const std::string& s : order) {
            const bool missing = (s == "slide" && !a.slide) || (s == "jump" && a.jump == TasAdvice::Jump::None) || (s == "double" && a.jump != TasAdvice::Jump::Double) ||
                                 (s == "power" && a.powers.empty());
            if (missing && why.empty()) why = "une de ses étapes n'est pas envoyée";
        }
        if (why.empty() && !tasAdviceOrderPlayable(order, during, &why) && why.empty()) why = "ordre contradictoire";
        if (!why.empty()) {
            note("Ordre impossible : " + why);
        } else {
            a.order = order;
            a.during = during;
        }
    }
    finish();
    return out;
}

namespace {

std::string stepName(const std::string& s, const TasAdvice& a, const std::vector<TasAdvicePower>& powers) {
    if (s == "slide") return "glissade";
    if (s == "double") return "2e appui";
    if (s == "power") return a.powers.empty() ? std::string("pouvoir") : powerName(a.powers.front(), powers);
    return a.jump == TasAdvice::Jump::Double ? "double saut" : "saut";
}

/// « Saut 3 images plus tôt », « Saut 1 à 4 images plus tard » (a slide's, without a jump).
std::string whenLabel(const TasAdvice& a) {
    const bool earlier = a.when == TasAdvice::When::Earlier;
    const bool slide = a.jump == TasAdvice::Jump::None && a.slide;
    char b[96];
    if (a.shiftHi <= 0) return slide ? (earlier ? "Glissade plus tôt" : "Glissade plus tard") : (earlier ? "Saut plus tôt" : "Saut plus tard");
    if (a.shiftLo == a.shiftHi) {
        if (a.shiftLo == 1) return slide ? (earlier ? "Glissade 1 image plus tôt" : "Glissade 1 image plus tard") : (earlier ? "Saut 1 image plus tôt" : "Saut 1 image plus tard");
        if (slide) std::snprintf(b, sizeof b, earlier ? "Glissade %d images plus tôt" : "Glissade %d images plus tard", a.shiftLo);
        else std::snprintf(b, sizeof b, earlier ? "Saut %d images plus tôt" : "Saut %d images plus tard", a.shiftLo);
        return b;
    }
    if (slide) std::snprintf(b, sizeof b, earlier ? "Glissade %d à %d images plus tôt" : "Glissade %d à %d images plus tard", a.shiftLo, a.shiftHi);
    else std::snprintf(b, sizeof b, earlier ? "Saut %d à %d images plus tôt" : "Saut %d à %d images plus tard", a.shiftLo, a.shiftHi);
    return b;
}

/// The order without the steps no longer there (a label clicked away).
void pruneOrder(TasAdvice& a) {
    std::vector<std::string> o;
    for (const std::string& s : a.order) {
        const bool gone = (s == "slide" && !a.slide) || (s == "jump" && a.jump == TasAdvice::Jump::None) || (s == "double" && a.jump != TasAdvice::Jump::Double) ||
                          (s == "power" && a.powers.empty());
        if (!gone) o.push_back(s);
    }
    if (o.size() < 2 || !tasAdviceOrderPlayable(o, a.during)) o.clear();
    a.order = o;
    if (a.order.empty()) a.during = false;
}

}  // namespace

std::string tasAdviceOrderLabel(const TasAdvice& a, const std::vector<TasAdvicePower>& powers) {
    if (a.order.empty()) return {};
    if (a.during && a.order.size() >= 2) {
        // « Ordre : Dash pendant le saut »
        const auto p = std::find(a.order.begin(), a.order.end(), "power");
        if (p != a.order.begin() && p != a.order.end()) {
            const std::string& in = *(p - 1);
            const char* where = in == "slide" ? "pendant la glissade" : in == "double" ? "pendant le 2e appui" : a.jump == TasAdvice::Jump::Double ? "pendant le double saut" : "pendant le saut";
            return "Ordre : " + stepName("power", a, powers) + " " + where;
        }
    }
    std::string out = "Ordre : ";
    for (size_t k = 0; k < a.order.size(); ++k) out += (k ? " → " : "") + stepName(a.order[k], a, powers);
    return out;
}

std::vector<TasAdviceChip> tasAdviceChips(const TasAdvice& a, const std::vector<std::string>& unknown, const std::string& sectionName,
                                          const std::vector<TasAdvicePower>& powers, const std::string& unresolved, const std::vector<TasAdviceFix>& fixes,
                                          const std::vector<std::string>& notes) {
    using K = TasAdviceChip::Kind;
    std::vector<TasAdviceChip> out;
    // 2.121: the words corrected (a click keeps the word as typed), what cannot be done (orange, a click takes it away).
    auto words = [&] {
        for (size_t k = 0; k < fixes.size(); ++k) out.push_back({K::Fix, "« " + fixes[k].typed + " » → " + fixes[k].word, static_cast<int>(k), false, true});
        for (size_t k = 0; k < notes.size(); ++k) out.push_back({K::Note, notes[k], static_cast<int>(k), true, true});
    };
    if (a.kind == TasAdvice::Kind::Retry) {
        out.push_back({K::Config, "Réessayer la configuration améliorée", 0, false, false});
        return out;
    }
    if (a.kind == TasAdvice::Kind::Focus) {
        out.push_back({K::Config, "Concentrer les essayeurs ici", 0, false, false});
        if (!sectionName.empty()) out.push_back({K::Section, sectionName, 0, false, false});
        out.push_back({K::Budget, "Au tour suivant · priorité haute", 0, false, false});
        return out;
    }
    if (a.kind == TasAdvice::Kind::Target) {
        // 2.106: each enemy and its priority (a click on the priority changes it), then where and how long.
        for (size_t k = 0; k < a.targets.size(); ++k) {
            out.push_back({K::Target, "Priorité : " + tasTargetLabel(a.targets[k]), static_cast<int>(k), false, false});
            out.push_back({K::Goal, tasTargetGoalLabel(a.targets[k].goal), static_cast<int>(k), false, true});
        }
        if (unresolved == "several")
            out.push_back({K::NoTarget, "Plusieurs ennemis possibles : précise gauche ou droite", 0, true, false});
        else if (!unresolved.empty() || a.targets.empty())
            out.push_back({K::NoTarget, "Quel ennemi ? Encadre-le, clique dessus ou nomme-le (chien, volant…)", 0, true, false});
        words();
        for (size_t k = 0; k < unknown.size(); ++k) out.push_back({K::Unknown, "« " + unknown[k] + " » : pas compris", static_cast<int>(k), true, true});
        out.push_back({K::Zone, "Zone : x " + groups(std::lround(a.x0)) + " → " + groups(std::lround(a.x1)), 0, false, false});
        if (!sectionName.empty()) out.push_back({K::Section, sectionName, 0, false, false});
        char b[96];
        std::snprintf(b, sizeof b, "1 cœur · %d min · priorité haute", a.minutes);
        out.push_back({K::Budget, b, 0, false, true});
        return out;
    }
    if (a.kind == TasAdvice::Kind::Config || a.kind == TasAdvice::Kind::Forget || a.kind == TasAdvice::Kind::Apply) {
        // 2.104: a configuration of the memory (« On peut aller plus vite ici », « Oublier… », an improvement applied).
        if (a.kind == TasAdvice::Kind::Forget) {
            out.push_back({K::Config, "Oublier cette configuration", 0, false, false});
            return out;
        }
        if (a.kind == TasAdvice::Kind::Apply) {
            out.push_back({K::Config, "Appliquer la configuration améliorée", 0, false, false});
        } else {
            out.push_back({K::Config, "Re-chercher cette configuration plus largement", 0, false, false});
            out.push_back({K::Config, "Tenues ±50 % · appui ±12 images · glissade · pouvoirs", 0, false, false});
        }
        char b[96];
        std::snprintf(b, sizeof b, "1 cœur · %d min · priorité haute", a.minutes);
        out.push_back({K::Budget, b, 0, false, false});
        return out;
    }
    if (a.kind == TasAdvice::Kind::Splice) {
        out.push_back({K::Splice, "Raccord : reprendre les images de la course de départ", 0, false, false});
    } else {
        const char* jl = a.jump == TasAdvice::Jump::Double   ? "Double saut"
                         : a.jump == TasAdvice::Jump::Single ? "Saut simple"
                         : a.jump == TasAdvice::Jump::None   ? "Sans saut"
                         : a.keep                            ? "Saut : comme la meilleure course"
                                                             : "Saut : toutes les formes";
        out.push_back({K::Jump, jl, 0, false, true});
        if (a.jump == TasAdvice::Jump::Single || a.jump == TasAdvice::Jump::Double)
            out.push_back({K::Hold1, holdLabel("1er appui", a.hold1, a.exact1, a.keep), 0, false, true});
        if (a.jump == TasAdvice::Jump::Double) out.push_back({K::Hold2, holdLabel("2e appui", a.hold2, a.exact2, a.keep), 0, false, true});
        if (a.keep) out.push_back({K::Keep, "Même saut que la meilleure course", 0, false, true});
        if (a.slide) out.push_back({K::Slide, "Avec glissade", 0, false, true});
        if (a.noSlide) out.push_back({K::NoSlide, "Sans glissade", 0, false, true});
        if (a.noDouble) out.push_back({K::NoDouble, "Jamais de double saut", 0, false, true});
        if (a.when != TasAdvice::When::Any) out.push_back({K::When, whenLabel(a), 0, false, true});
        for (size_t k = 0; k < a.powers.size(); ++k) out.push_back({K::Power, "Pouvoir : " + powerName(a.powers[k], powers), static_cast<int>(k), false, true});
        for (size_t k = 0; k < a.noPowers.size(); ++k) out.push_back({K::NoPower, "Sans pouvoir : " + powerName(a.noPowers[k], powers), static_cast<int>(k), false, true});
        if (!a.order.empty()) out.push_back({K::Order, tasAdviceOrderLabel(a, powers), 0, false, true});
    }
    // (2.121: what was corrected, what cannot be done and what was not understood before where and how long: the first
    // to stay when the bubble has little room)
    words();
    for (size_t k = 0; k < unknown.size(); ++k) out.push_back({K::Unknown, "« " + unknown[k] + " » : pas compris", static_cast<int>(k), true, true});
    out.push_back({K::Zone, "Zone : x " + groups(std::lround(a.x0)) + " → " + groups(std::lround(a.x1)), 0, false, false});
    if (!sectionName.empty()) out.push_back({K::Section, sectionName, 0, false, false});
    char b[96];
    std::snprintf(b, sizeof b, "1 cœur · %d min · priorité haute", a.minutes);
    out.push_back({K::Budget, a.kind == TasAdvice::Kind::Splice ? std::string("Au tour suivant · priorité haute") : std::string(b), 0, false, a.kind != TasAdvice::Kind::Splice});
    return out;
}

void tasAdviceCycle(TasAdvice& a, std::vector<std::string>& unknown, const TasAdviceChip& chip) {
    using K = TasAdviceChip::Kind;
    auto nextHold = [](TasAdvice::Hold h) {
        return h == TasAdvice::Hold::Any ? TasAdvice::Hold::Long : h == TasAdvice::Hold::Long ? TasAdvice::Hold::Short : TasAdvice::Hold::Any;
    };
    switch (chip.kind) {
        case K::Jump:
            a.jump = a.jump == TasAdvice::Jump::Any      ? TasAdvice::Jump::Single
                     : a.jump == TasAdvice::Jump::Single ? TasAdvice::Jump::Double
                     : a.jump == TasAdvice::Jump::Double ? TasAdvice::Jump::None
                                                         : TasAdvice::Jump::Any;
            if (a.jump != TasAdvice::Jump::Double) a.hold2 = TasAdvice::Hold::Any;
            if (a.jump == TasAdvice::Jump::None || a.jump == TasAdvice::Jump::Any) a.hold1 = TasAdvice::Hold::Any;
            if (a.jump == TasAdvice::Jump::Double) a.noDouble = false;
            break;
        case K::Hold1: a.hold1 = nextHold(a.hold1); break;
        case K::Hold2: a.hold2 = nextHold(a.hold2); break;
        case K::Slide: a.slide = false; break;
        case K::When:
            // (2.121: a shift said kept from earlier to later, dropped with « plus tôt / plus tard »)
            a.when = a.when == TasAdvice::When::Earlier ? TasAdvice::When::Later : TasAdvice::When::Any;
            if (a.when == TasAdvice::When::Any) a.shiftLo = a.shiftHi = 0;
            break;
        case K::Power:
            if (chip.index >= 0 && static_cast<size_t>(chip.index) < a.powers.size()) a.powers.erase(a.powers.begin() + chip.index);
            break;
        case K::NoSlide: a.noSlide = false; break;
        case K::NoDouble: a.noDouble = false; break;
        case K::NoPower:
            if (chip.index >= 0 && static_cast<size_t>(chip.index) < a.noPowers.size()) a.noPowers.erase(a.noPowers.begin() + chip.index);
            break;
        case K::Keep: a.keep = false; break;
        case K::Order:
            a.order.clear();
            a.during = false;
            break;
        case K::Budget: a.minutes = a.minutes < 10 ? 10 : a.minutes < 20 ? 20 : 5; break;
        case K::Goal:
            // 2.106: first → faster → spare → avoid → first.
            if (chip.index >= 0 && static_cast<size_t>(chip.index) < a.targets.size()) {
                TasAdviceTarget::Goal& g = a.targets[static_cast<size_t>(chip.index)].goal;
                g = g == TasAdviceTarget::Goal::First    ? TasAdviceTarget::Goal::Faster
                    : g == TasAdviceTarget::Goal::Faster ? TasAdviceTarget::Goal::Spare
                    : g == TasAdviceTarget::Goal::Spare  ? TasAdviceTarget::Goal::Avoid
                                                         : TasAdviceTarget::Goal::First;
            }
            break;
        case K::Unknown:
            if (chip.index >= 0 && static_cast<size_t>(chip.index) < unknown.size()) unknown.erase(unknown.begin() + chip.index);
            break;
        default: break;  // (Fix, Note: the caller's — a word kept as typed is parsed again, a note taken away)
    }
    pruneOrder(a);
}

// ------------------------------------------------------------------ 2.121: « Mots compris », the words learned

namespace {

struct NotionDef {
    const char* id;
    int category;
    const char* label;  // (French: the dictionary translates it)
    char code;          // the vocabulary's code whose words say it (0: none)
    bool learnable;
};
const NotionDef kNotionDefs[] = {
    {"jump", 0, "Saut", 'S', true},
    {"double", 0, "Double saut", 'D', true},
    {"none", 0, "Sans saut", 'N', true},
    {"keep", 0, "Même saut que la meilleure course", 'K', true},
    {"long", 1, "Appui long (30 à 44 images)", 'L', true},
    {"short", 1, "Appui court (1 à 8 images)", 'C', true},
    {"frames", 1, "Durée exacte (images, ms, secondes)", 0, false},
    {"first", 2, "Premier appui", '1', true},
    {"second", 2, "Deuxième appui", '2', true},
    {"last", 2, "Dernier appui", 'Z', true},
    {"third", 2, "Troisième appui (jamais joué : deux appuis au plus)", '3', false},
    {"earlier", 3, "Plus tôt", 'E', true},
    {"later", 3, "Plus tard", 'T', true},
    {"bit", 3, "Un peu (1 à 4 images)", 'P', true},
    {"lot", 3, "Beaucoup (5 à 20 images)", 'B', true},
    {"shift", 3, "Tant d'images plus tôt ou plus tard", 0, false},
    {"slide", 4, "Glissade", 'G', true},
    {"power", 5, "Pouvoir du niveau (par son nom)", 0, false},
    {"negation", 6, "Ne pas faire", '!', true},
    {"sequence", 7, "Puis, avant", '>', true},
    {"afterwards", 7, "Après", '<', true},
    {"during", 7, "Pendant", '~', true},
    {"splice", 8, "Raccord de la course de départ", 'R', true},
    {"kill", 9, "Tuer en premier, plus vite", 0, true},
    {"spare", 9, "Ne pas tuer", 0, true},
    {"avoid", 9, "Éviter", 0, true},
    {"side", 9, "De gauche, de droite, son nom", 0, false},
};

/// The words of the notions without codes and the examples, as written in each language: « id|French|English|example
/// French|example English ». (\x01 and « _ » for the spaces: the words of both languages, shown as written — never a
/// text the dictionary translates.)
const char* const kNotionWords = "\x01"
    "jump|||essaie_un_saut_ici|try_a_jump_here\n"
    "double|||double_saut,_court_sur_le_deuxième|double_jump,_short_on_the_second\n"
    "none|||sans_saut,_glissade_plus_tôt|no_jump,_slide_earlier\n"
    "keep|||garde_le_même_saut,_3_images_plus_tôt|keep_the_same_jump,_2_frames_later\n"
    "long|||saut_maintenu_longtemps|full_hop\n"
    "short|||petit_saut|jump_held_short\n"
    "frames|12_images,_12f,_100_ms,_0,1_s,_douze_images|12_frames,_12f,_100_ms,_0.1_s,_twelve_frames|saut_tenu_12_images|jump_held_100_ms\n"
    "first|||longtemps_sur_le_premier|long_on_the_first\n"
    "second|||pas_longtemps_sur_le_deuxième|short_on_the_second\n"
    "last|||double_saut,_court_sur_le_dernier|double_jump,_short_on_the_last\n"
    "third|||3e_appui|third_press\n"
    "earlier|||saute_en_avance|jump_earlier\n"
    "later|||saute_au_dernier_moment|jump_at_the_edge\n"
    "bit|||un_peu_plus_tôt|slightly_later\n"
    "lot|||beaucoup_plus_tard|much_earlier\n"
    "shift|3_images_plus_tôt,_trois_images_plus_tard,_100_ms_plus_tôt,_plus_tôt_de_3_images|3_frames_earlier,_0.1_s_later,_earlier_by_3_frames|saut_3_images_plus_tôt|jump_2_frames_later\n"
    "slide|||glissade_puis_saut|slide_then_jump\n"
    "power|||dash_pendant_le_saut|jump_with_the_dash\n"
    "negation|||pas_de_glissade,_jamais_de_double_saut,_sans_dash|no_slide,_never_double_jump,_without_the_dash\n"
    "sequence|||glissade_puis_double_saut|slide_before_the_double_jump\n"
    "afterwards|||dash_après_le_saut|dash_after_the_jump\n"
    "during|||dash_pendant_le_saut|dash_during_the_jump\n"
    "splice|||raccorde_la_course_de_départ|splice_the_start_run\n"
    "kill|tue,_tuer,_élimine,_détruis,_attaque,_en_premier,_d'abord,_plus_vite|kill,_eliminate,_defeat,_destroy,_attack,_first,_faster|tue_le_chien_en_premier|kill_the_left_flyer_first\n"
    "spare|ne_tue_pas,_épargne|don't_kill,_spare|ne_tue_pas_le_golem|spare_the_golem\n"
    "avoid|évite,_esquive,_contourne|avoid,_dodge,_steer_clear_of|évite_le_volant_de_droite|avoid_the_golem\n"
    "side|de_gauche,_de_droite,_chien,_volant,_sentinelle,_golem|left,_right,_dog,_flyer,_sentinel,_golem|tue_le_volant_de_gauche|kill_the_right_flyer\n";

std::vector<std::string> splitBar(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line + "|") {
        if (c == '|') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    return out;
}

bool wordOk(const std::string& w) {
    return w.size() >= 2 && w.size() <= TasAdviceWords::kMaxWord && std::all_of(w.begin(), w.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}
bool powerIdOk(const std::string& id) {
    return !id.empty() && id.size() <= 32 && std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}
bool notionOk(const std::string& n) {
    if (n.rfind("power:", 0) == 0) return powerIdOk(n.substr(6));
    for (const NotionDef& d : kNotionDefs)
        if (n == d.id) return d.learnable;
    return false;
}

}  // namespace

const std::vector<std::string>& tasAdviceCategories() {
    static const std::vector<std::string> c = {"Le saut",          "La durée d'un appui", "Quel appui",   "Le moment de l'appui", "La glissade",
                                               "Les pouvoirs",     "Ne pas faire",        "L'ordre",      "Le raccord",           "Les ennemis d'une arène"};
    return c;
}

const std::vector<TasAdviceNotion>& tasAdviceNotions() {
    static const std::vector<TasAdviceNotion> v = [] {
        std::map<std::string, std::vector<std::string>> extra;
        {
            const char* p = kNotionWords;
            if (*p == '\x01') ++p;
            std::string line;
            for (;; ++p) {
                if (*p == '\n' || *p == 0) {
                    std::string spaced = line;
                    std::replace(spaced.begin(), spaced.end(), '_', ' ');
                    const auto f = splitBar(spaced);
                    if (f.size() >= 5) extra[f[0]] = f;
                    line.clear();
                    if (*p == 0) break;
                } else {
                    line += *p;
                }
            }
        }
        std::vector<TasAdviceNotion> out;
        for (const NotionDef& d : kNotionDefs) {
            TasAdviceNotion n;
            n.id = d.id;
            n.category = d.category;
            n.label = d.label;
            n.learnable = d.learnable;
            // Its words: those of the vocabulary under its code, in each language (a phrase once).
            for (const VocabEntry& e : vocabEntries()) {
                if (!d.code || e.codes.find(d.code) == std::string::npos) continue;
                std::string& list = e.lang == "fr" ? n.fr : n.en;
                for (const std::string& s : e.shown) {
                    const std::string probe = ", " + list + ",";
                    if (probe.find(", " + s + ",") != std::string::npos) continue;
                    list += (list.empty() ? "" : ", ") + s;
                }
            }
            if (auto it = extra.find(d.id); it != extra.end()) {
                const auto& f = it->second;
                if (!f[1].empty()) n.fr += (n.fr.empty() ? "" : ", ") + f[1];
                if (!f[2].empty()) n.en += (n.en.empty() ? "" : ", ") + f[2];
                n.exampleFr = f[3];
                n.exampleEn = f[4];
            }
            out.push_back(std::move(n));
        }
        return out;
    }();
    return v;
}

std::string tasAdviceNotionLabel(const std::string& notion, const std::vector<TasAdvicePower>& powers) {
    if (notion.rfind("power:", 0) == 0) return "Pouvoir : " + powerName(notion.substr(6), powers);
    for (const TasAdviceNotion& n : tasAdviceNotions())
        if (n.id == notion) return n.label;
    return notion;
}

std::string tasAdviceFold(const std::string& s) { return fold(s); }

fs::path tasAdviceWordsFile() { return Paths::userDir() / "tas" / "advice_words.json"; }

bool TasAdviceWords::learn(const std::string& word, const std::string& notion, std::string* why) {
    auto fail = [&](const char* w) {
        if (why) *why = w;
        return false;
    };
    const std::string w = fold(word);
    if (!wordOk(w)) return fail("Un mot de 2 à 24 lettres ou chiffres, sans espace ni accent étranger.");
    if (staticLexicon().find(w)) return fail("Ce mot est déjà compris par l'IA.");
    if (!notionOk(notion)) return fail("Cette notion ne s'apprend pas.");
    for (TasLearnedWord& x : learned)
        if (x.word == w) {
            x.notion = notion;
            orange.erase(std::remove_if(orange.begin(), orange.end(), [&](const auto& o) { return o.first == w; }), orange.end());
            return true;
        }
    if (learned.size() >= kMaxLearned) return fail("Trop de mots appris (64 au plus) : retires-en un dans « Mots compris ».");
    learned.push_back({w, notion});
    orange.erase(std::remove_if(orange.begin(), orange.end(), [&](const auto& o) { return o.first == w; }), orange.end());
    return true;
}

void TasAdviceWords::forget(const std::string& word) {
    if (word.empty()) return;
    const std::string w = fold(word);
    learned.erase(std::remove_if(learned.begin(), learned.end(), [&](const TasLearnedWord& x) { return x.word == w; }), learned.end());
}

void TasAdviceWords::countOrange(const std::vector<std::string>& words) {
    std::vector<std::string> seen;
    for (const std::string& raw : words) {
        const std::string w = fold(raw);
        if (!wordOk(w) || std::find(seen.begin(), seen.end(), w) != seen.end()) continue;
        seen.push_back(w);
        bool isLearned = false;
        for (const TasLearnedWord& x : learned) isLearned = isLearned || x.word == w;
        if (isLearned) continue;
        auto it = std::find_if(orange.begin(), orange.end(), [&](const auto& o) { return o.first == w; });
        if (it != orange.end()) it->second = std::min(it->second + 1, 1000000);
        else orange.insert(orange.begin(), {w, 1});  // (the newest first among equals: the oldest of them dropped)
    }
    std::stable_sort(orange.begin(), orange.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (orange.size() > kMaxOrange) orange.resize(kMaxOrange);
}

Json TasAdviceWords::toJson() const {
    Json l = Json::array(), o = Json::array();
    for (const TasLearnedWord& w : learned) l.push_back({{"word", w.word}, {"means", w.notion}});
    for (const auto& [w, n] : orange) o.push_back({{"word", w}, {"count", n}});
    return {{"format", "cosmic.tas.advice_words"}, {"learned", l}, {"unclear", o}};
}

TasAdviceWords TasAdviceWords::parse(const std::string& text) {
    TasAdviceWords out;
    if (text.size() > 256 * 1024) return out;
    const Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || jstr(j, "format") != "cosmic.tas.advice_words") return out;
    if (const Json l = jfield(j, "learned", Json::array()); l.is_array())
        for (const Json& x : l) {
            if (out.learned.size() >= kMaxLearned) break;
            if (x.is_object()) out.learn(jstr(x, "word"), jstr(x, "means"));
        }
    if (const Json o = jfield(j, "unclear", Json::array()); o.is_array())
        for (const Json& x : o) {
            if (out.orange.size() >= kMaxOrange) break;
            if (!x.is_object()) continue;
            const std::string w = fold(jstr(x, "word"));
            const int n = std::clamp(jget<int>(x, "count", 0), 0, 1000000);
            bool dup = false;
            for (const auto& [ow, on] : out.orange) dup = dup || ow == w;
            for (const TasLearnedWord& lw : out.learned) dup = dup || lw.word == w;
            if (wordOk(w) && n > 0 && !dup) out.orange.push_back({w, n});
        }
    std::stable_sort(out.orange.begin(), out.orange.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return out;
}

std::vector<std::string> tasAdviceSuggest(const std::string& word, const std::vector<TasAdvicePower>& powers, const std::vector<TasLearnedWord>& learned, size_t max) {
    const std::string f = fold(word);
    std::vector<std::string> out;
    if (f.size() < 2 || max == 0) return out;
    // The candidates: every phrase of the vocabulary (a word of a phrase stands for it), the powers' names, the words learned.
    struct Cand {
        int d;
        std::string shown, meaning;
    };
    std::vector<Cand> cands;
    const int cap = f.size() <= 4 ? 2 : 3;
    auto consider = [&](const std::vector<std::string>& words, const std::string& shown, const std::string& meaning) {
        int best = cap + 1;
        std::string joined;
        for (const std::string& w : words) joined += w;
        best = std::min(best, osa(f, joined, cap));
        for (const std::string& w : words)
            if (w.size() >= 3) best = std::min(best, osa(f, w, cap) + (words.size() > 1 ? 1 : 0));
        if (best <= cap && best < static_cast<int>(f.size())) cands.push_back({best, shown, meaning});
    };
    for (const VocabEntry& e : vocabEntries()) {
        if (hasCode(e.codes, kAmountCodes)) continue;  // (« un peu » alone means nothing)
        for (size_t k = 0; k < e.shown.size(); ++k)
            if (!e.words[k].empty()) consider(e.words[k], e.shown[k], e.codes);
    }
    for (const TasAdvicePower& p : powers)
        if (p.inLevel)
            for (const std::string& n : p.names) consider(foldedWords(n), n, "power:" + p.id);
    for (const TasLearnedWord& w : learned) consider({w.word}, w.word, w.notion);
    auto lenGap = [&](const Cand& c) { return std::abs(static_cast<int>(fold(c.shown).size()) - static_cast<int>(f.size())); };
    std::stable_sort(cands.begin(), cands.end(), [&](const Cand& a, const Cand& b) { return a.d != b.d ? a.d < b.d : lenGap(a) < lenGap(b); });
    // The closest of each meaning first, then the others.
    std::vector<std::string> meanings;
    for (int pass = 0; pass < 2 && out.size() < max; ++pass)
        for (const Cand& c : cands) {
            if (out.size() >= max) break;
            if (std::find(out.begin(), out.end(), c.shown) != out.end() || fold(c.shown) == f) continue;
            const bool seenMeaning = std::find(meanings.begin(), meanings.end(), c.meaning) != meanings.end();
            if (pass == 0 && seenMeaning) continue;
            meanings.push_back(c.meaning);
            out.push_back(c.shown);
        }
    return out;
}

}  // namespace cosmic
