#include "game/tas/TasAdvice.h"

#include "game/tas/TasMemoryFile.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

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

struct Tok {
    std::string raw, f;
    int clause = 0;
    bool used = false;
};

/// The words of `text`, each with its clause (a comma, a « et », a « puis »… start a new one).
std::vector<Tok> tokens(const std::string& text) {
    std::vector<Tok> out;
    int clause = 0;
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        // The typographic apostrophe (U+2019) separates like the plain one.
        if (c == 0xE2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0x80 && static_cast<unsigned char>(text[i + 2]) == 0x99) {
            i += 3;
            continue;
        }
        if (!isWordByte(c)) {
            if (c == ',' || c == ';' || c == '.' || c == '!' || c == '?' || c == ':') ++clause;
            ++i;
            continue;
        }
        size_t j = i;
        while (j < text.size() && isWordByte(static_cast<unsigned char>(text[j]))) {
            if (static_cast<unsigned char>(text[j]) == 0xE2 && j + 2 < text.size() && static_cast<unsigned char>(text[j + 1]) == 0x80) break;  // ’ « » …
            if (static_cast<unsigned char>(text[j]) == 0xC2) break;  // « » and the no-break space
            ++j;
        }
        if (j == i) {
            i += std::max<size_t>(1, static_cast<unsigned char>(text[i]) >= 0xE0 ? 3 : 2);
            continue;
        }
        Tok t;
        t.raw = text.substr(i, j - i);
        t.f = fold(t.raw);
        static const std::string kJoins = "_et_and_puis_then_mais_but_ensuite_";  // (never a text of the screen)
        if (kJoins.find("_" + t.f + "_") != std::string::npos) {
            ++clause;
            t.used = true;  // (a joint, understood)
        }
        t.clause = clause;
        out.push_back(std::move(t));
        i = j;
    }
    return out;
}

/// Words that only join the others (French and English): understood, they change nothing.
bool filler(const std::string& f) {
    // (the words that only join the others, « _ » between them: never a text of the screen)
    static const char* kFiller = "essaie_essaye_essayer_essaies_essayes_essayez_teste_tester_testes_testez_tente_tenter_tentes_fais_faire_fait_faites_mets_met_mettre_utilise_utiliser_try_tries_trying_test_do_use_put_avec_with_sur_on_onto_le_la_les_l_un_une_des_de_du_d_the_a_an_ici_here_cette_ce_cet_ces_this_that_these_there_dans_in_into_at_au_aux_to_of_for_pour_par_by_it_en_zone_cadre_frame_section_sections_partie_part_endroit_place_spot_passage_appui_appuis_press_presses_pressed_pressing_button_bouton_touche_touches_key_maintenu_maintenue_maintenir_maintiens_maintient_tenu_tenue_tenir_tiens_held_hold_holding_keep_fois_time_times_plus_more_tres_very_bien_encore_again_aussi_also_pas_not_je_tu_il_elle_vous_nous_i_you_we_please_stp_svp_s_qu_que_j_n_t_y_over_coup_peut_etre_maybe_si_if_comme_like_as_so_donc_apres_after_avant_before_quand_when_tout_toute_tous_all_chaque_each_every_its_son_sa_ses_her_his_nova_celui_celle_one_ou_or_puis_lui_ca_cela_it's_is_est_sont_are_appuie_appuyer_appuyant_pressant_dessus_geste_move_moves_mouvement";
    static const std::vector<std::string> words = [] {
        std::vector<std::string> out;
        std::string w;
        for (const char* c = kFiller;; ++c) {
            if (*c == '_' || *c == 0) {
                if (!w.empty()) out.push_back(w);
                w.clear();
                if (*c == 0) break;
            } else {
                w += *c;
            }
        }
        return out;
    }();
    return std::find(words.begin(), words.end(), f) != words.end();
}

struct Phrase {
    std::vector<std::string> words;
    int what = 0;
    int arg = 0;
};
enum What { kDouble = 1, kNone, kSingle, kShort, kLong, kFirst, kSecond, kSlide, kEarlier, kLater, kSplice, kPower, kNumber };

/// The vocabulary (folded words), the longest phrases first at each place.
std::vector<Phrase> vocabulary(const std::vector<TasAdvicePower>& powers) {
    // (the TAS's vocabulary, folded, « _ » between the words of a phrase: never a text of the screen) « words=what », what: D double
    // jump, N no jump, S a jump, C short, L long, 1 first, 2 second, G slide, E earlier, T later, R splice.
    static const char* kTable = "double_saut=D|double_sauts=D|double_jump=D|double_jumps=D|doubles_sauts=D|sans_saut=N|sans_sauter=N|pas_de_saut=N|no_jump=N|without_jump=N|without_jumping=N|without_a_jump=N|saut_simple=S|simple_saut=S|single_jump=S|saut=S|sauts=S|sauter=S|saute=S|jump=S|jumps=S|jumping=S|pas_longtemps=C|pas_trop_longtemps=C|pas_long=C|not_long=C|not_for_long=C|court=C|courte=C|courts=C|bref=C|breve=C|brievement=C|peu=C|short=C|shortly=C|briefly=C|brief=C|tap=C|longtemps=L|long=L|longue=L|longs=L|longer=L|longuement=L|premier=1|premiere=1|1er=1|1re=1|first=1|1st=1|deuxieme=2|second=2|seconde=2|2e=2|2eme=2|2nd=2|glissade=G|glissades=G|glisse=G|glisser=G|glissant=G|slide=G|sliding=G|slides=G|plus_tot=E|earlier=E|sooner=E|plus_tard=T|later=T|raccord=R|raccorder=R|raccorde=R|raccordes=R|splice=R|course_de_depart=R|start_run=R|starting_run=R";
    std::vector<Phrase> v;
    {
        Phrase cur;
        std::string w;
        for (const char* c = kTable;; ++c) {
            if (*c == '=') {
                if (!w.empty()) cur.words.push_back(w);
                w.clear();
                const char code = *++c;
                cur.what = code == 'D' ? kDouble : code == 'N' ? kNone : code == 'S' ? kSingle : code == 'C' ? kShort : code == 'L' ? kLong
                           : code == '1' ? kFirst : code == '2' ? kSecond : code == 'G' ? kSlide : code == 'E' ? kEarlier : code == 'T' ? kLater : kSplice;
                v.push_back(cur);
                cur = Phrase{};
                continue;
            }
            if (*c == 0) break;
            if (*c == '|') continue;
            if (*c == '_') {
                if (!w.empty()) cur.words.push_back(w);
                w.clear();
            } else {
                w += *c;
            }
        }
    }
    for (size_t k = 0; k < powers.size(); ++k)
        for (const std::string& name : powers[k].names) {
            Phrase p;
            p.what = kPower;
            p.arg = static_cast<int>(k);
            const std::string f = fold(name);
            std::string w;
            for (char c : f + " ") {
                if (c == ' ' || c == '-' || c == '\'') {
                    if (!w.empty()) p.words.push_back(w);
                    w.clear();
                } else {
                    w += c;
                }
            }
            if (p.words.empty()) continue;
            v.push_back(p);
            // Its first word alone when it names it well enough (« onde », « ruée », « bouclier »).
            if (p.words.size() > 1 && p.words[0].size() >= 4 && p.words[0] != "nova" && p.words[0] != "triple" && p.words[0] != "double") v.push_back({{p.words[0]}, kPower, p.arg});
        }
    std::stable_sort(v.begin(), v.end(), [](const Phrase& a, const Phrase& b) { return a.words.size() > b.words.size(); });
    return v;
}

bool isNumber(const std::string& f) { return !f.empty() && f.size() <= 3 && std::all_of(f.begin(), f.end(), [](char c) { return c >= '0' && c <= '9'; }); }

std::string holdLabel(const char* press, TasAdvice::Hold h, int exact) {
    char b[120];
    switch (h) {
        case TasAdvice::Hold::Long: std::snprintf(b, sizeof b, "%s : long (%d à %d images)", press, TasAdvice::kLongLo, TasAdvice::kLongHi); break;
        case TasAdvice::Hold::Short: std::snprintf(b, sizeof b, "%s : court (%d à %d images)", press, TasAdvice::kShortLo, TasAdvice::kShortHi); break;
        case TasAdvice::Hold::Exact:
            if (exact == 1) std::snprintf(b, sizeof b, "%s : 1 image", press);
            else std::snprintf(b, sizeof b, "%s : %d images", press, exact);
            break;
        default: std::snprintf(b, sizeof b, "%s : toutes les durées", press); break;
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

namespace {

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

/// A phrase of folded words matched at `i` (none of them used yet).
bool phraseAt(const std::vector<Tok>& t, size_t i, const std::vector<std::string>& words) {
    if (words.empty() || i + words.size() > t.size()) return false;
    for (size_t k = 0; k < words.size(); ++k)
        if (t[i + k].used || t[i + k].clause != t[i].clause || t[i + k].f != words[k]) return false;
    return true;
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

/// The first phrase of `phrases` at `i` (its length; 0: none), its words marked used.
size_t takePhrase(std::vector<Tok>& t, size_t i, const std::vector<std::vector<std::string>>& phrases) {
    for (const auto& p : phrases)
        if (phraseAt(t, i, p)) {
            for (size_t k = 0; k < p.size(); ++k) t[i + k].used = true;
            return p.size();
        }
    return 0;
}

}  // namespace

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
    // (the verbs and the words of a priority, folded, « | » between phrases: never a text of the screen)
    static const auto kSpare = phrasesOf("ne_tue_pas|ne_tuez_pas|ne_tues_pas|ne_le_tue_pas|ne_la_tue_pas|ne_les_tue_pas|ne_pas_tuer|ne_pas_le_tuer|ne_pas_la_tuer|epargne|epargner|epargnez|epargnes|don_t_kill|do_not_kill|dont_kill|never_kill|spare|spares");
    static const auto kAvoid = phrasesOf("evite|eviter|evitez|evites|esquive|esquiver|contourne|contourner|avoid|avoids|dodge|steer_clear_of");
    static const auto kKill = phrasesOf("tue|tuer|tuez|tues|elimine|eliminer|eliminez|abats|abattre|detruis|detruire|attaque|attaquer|kill|kills|eliminate|defeat|destroy|attack|take_out");
    static const auto kFaster = phrasesOf("plus_vite|plus_rapidement|plus_tot|vite|rapidement|faster|quicker|quickly|sooner|earlier|more_quickly");
    static const auto kFirst = phrasesOf("en_premier|en_premiere|d_abord|avant_les_autres|tout_d_abord|premier|premiere|first|first_of_all|before_the_others|before_anything_else");
    static const auto kLeft = phrasesOf("gauche|left|leftmost|le_plus_a_gauche|on_the_left");
    static const auto kRight = phrasesOf("droite|right|rightmost|le_plus_a_droite|on_the_right");
    static const auto kPronoun = phrasesOf("le|la|les|lui|l|it|him|her|them|celui_la|celle_la|that_one|this_one");
    static const auto kAround = phrasesOf("arene|arenes|arena|arenas|embuscade|embuscades|ambush|ennemi|ennemis|enemy|enemies|monstre|monstres|monster|monsters|elle|she|peut|pourrait|devrait|doit|can|could|should|must|aller|devoir|go|need|fin|end|vague|vagues|wave|waves|dans|in|au|at");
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

TasAdviceParse tasParseAdvice(const std::string& text, const std::vector<TasAdvicePower>& powers, const std::vector<TasAdviceEnemy>& enemies,
                              const std::string& clicked) {
    TasAdviceParse out;
    TasAdvice& a = out.advice;
    a.text = text.size() > TasAdvice::kMaxText ? text.substr(0, TasAdvice::kMaxText) : text;
    std::vector<Tok> t = tokens(a.text);
    // 2.106: « tue / ne tue pas / évite X »: the enemies of an arena given a priority (the jumps' words do not apply).
    if (parseTargets(t, enemies, clicked, a, out.unresolved)) {
        for (const Tok& x : t) {
            if (x.used || filler(x.f)) continue;
            if (std::find(out.unknown.begin(), out.unknown.end(), x.raw) == out.unknown.end() && out.unknown.size() < 12) out.unknown.push_back(x.raw);
        }
        return out;
    }
    const std::vector<Phrase> vocab = vocabulary(powers);
    // Per clause: a duration said (and a number of frames), a press named.
    struct Clause {
        TasAdvice::Hold hold = TasAdvice::Hold::Any;
        int exact = 0;
        int press = 0;  // 1, 2 (0: not said)
    };
    std::vector<Clause> clauses(t.empty() ? 1 : static_cast<size_t>(t.back().clause) + 1);
    bool firstSaid = false, secondSaid = false;
    TasAdvice::Jump jump = TasAdvice::Jump::Any;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i].used) continue;
        // « 12 images » / « 12 frames »: a hold said in frames (followed by « après »: a gap, not understood).
        if (isNumber(t[i].f) && i + 1 < t.size() && (t[i + 1].f == "images" || t[i + 1].f == "image" || t[i + 1].f == "frames" || t[i + 1].f == "frame")) {
            const bool gap = i + 2 < t.size() && (t[i + 2].f == "apres" || t[i + 2].f == "after" || t[i + 2].f == "later");
            if (!gap) {
                Clause& c = clauses[static_cast<size_t>(t[i].clause)];
                c.hold = TasAdvice::Hold::Exact;
                c.exact = std::clamp(std::atoi(t[i].f.c_str()), 1, 120);
                t[i].used = t[i + 1].used = true;
                ++i;
            }
            continue;
        }
        for (const Phrase& p : vocab) {
            if (i + p.words.size() > t.size()) continue;
            bool match = true;
            for (size_t k = 0; k < p.words.size() && match; ++k) match = !t[i + k].used && t[i + k].f == p.words[k];
            if (!match) continue;
            for (size_t k = 0; k < p.words.size(); ++k) t[i + k].used = true;
            Clause& c = clauses[static_cast<size_t>(t[i].clause)];
            switch (p.what) {
                case kDouble: jump = TasAdvice::Jump::Double; break;
                case kNone: jump = TasAdvice::Jump::None; break;
                case kSingle:
                    if (jump == TasAdvice::Jump::Any) jump = TasAdvice::Jump::Single;
                    break;
                case kShort: c.hold = TasAdvice::Hold::Short; break;
                case kLong:
                    if (c.hold != TasAdvice::Hold::Short) c.hold = TasAdvice::Hold::Long;
                    break;
                case kFirst: c.press = 1, firstSaid = true; break;
                case kSecond: c.press = 2, secondSaid = true; break;
                case kSlide: a.slide = true; break;
                case kEarlier: a.when = TasAdvice::When::Earlier; break;
                case kLater: a.when = TasAdvice::When::Later; break;
                case kSplice: a.kind = TasAdvice::Kind::Splice; break;
                case kPower: {
                    const std::string& id = powers[static_cast<size_t>(p.arg)].id;
                    if (std::find(a.powers.begin(), a.powers.end(), id) == a.powers.end() && a.powers.size() < 4) a.powers.push_back(id);
                    break;
                }
                default: break;
            }
            break;
        }
    }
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
    a.jump = jump;
    if (a.jump != TasAdvice::Jump::Double) a.hold2 = TasAdvice::Hold::Any, a.exact2 = 0;
    if (a.jump == TasAdvice::Jump::None) a.hold1 = TasAdvice::Hold::Any, a.exact1 = 0;
    // What is left: the joining words understood, the others not (as written).
    for (const Tok& x : t) {
        if (x.used || filler(x.f)) continue;
        if (std::find(out.unknown.begin(), out.unknown.end(), x.raw) == out.unknown.end() && out.unknown.size() < 12) out.unknown.push_back(x.raw);
    }
    return out;
}

std::vector<TasAdviceChip> tasAdviceChips(const TasAdvice& a, const std::vector<std::string>& unknown, const std::string& sectionName,
                                          const std::vector<TasAdvicePower>& powers, const std::string& unresolved) {
    using K = TasAdviceChip::Kind;
    std::vector<TasAdviceChip> out;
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
        out.push_back({K::Zone, "Zone : x " + groups(std::lround(a.x0)) + " → " + groups(std::lround(a.x1)), 0, false, false});
        if (!sectionName.empty()) out.push_back({K::Section, sectionName, 0, false, false});
        char b[96];
        std::snprintf(b, sizeof b, "1 cœur · %d min · priorité haute", a.minutes);
        out.push_back({K::Budget, b, 0, false, true});
        for (size_t k = 0; k < unknown.size(); ++k) out.push_back({K::Unknown, "« " + unknown[k] + " » : pas compris", static_cast<int>(k), true, true});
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
                                                             : "Saut : toutes les formes";
        out.push_back({K::Jump, jl, 0, false, true});
        if (a.jump == TasAdvice::Jump::Single || a.jump == TasAdvice::Jump::Double) out.push_back({K::Hold1, holdLabel("1er appui", a.hold1, a.exact1), 0, false, true});
        if (a.jump == TasAdvice::Jump::Double) out.push_back({K::Hold2, holdLabel("2e appui", a.hold2, a.exact2), 0, false, true});
        if (a.slide) out.push_back({K::Slide, "Avec glissade", 0, false, true});
        if (a.when != TasAdvice::When::Any) out.push_back({K::When, a.when == TasAdvice::When::Earlier ? "Saut plus tôt" : "Saut plus tard", 0, false, true});
        for (size_t k = 0; k < a.powers.size(); ++k) out.push_back({K::Power, "Pouvoir : " + powerName(a.powers[k], powers), static_cast<int>(k), false, true});
    }
    out.push_back({K::Zone, "Zone : x " + groups(std::lround(a.x0)) + " → " + groups(std::lround(a.x1)), 0, false, false});
    if (!sectionName.empty()) out.push_back({K::Section, sectionName, 0, false, false});
    char b[96];
    std::snprintf(b, sizeof b, "1 cœur · %d min · priorité haute", a.minutes);
    out.push_back({K::Budget, a.kind == TasAdvice::Kind::Splice ? std::string("Au tour suivant · priorité haute") : std::string(b), 0, false, a.kind != TasAdvice::Kind::Splice});
    for (size_t k = 0; k < unknown.size(); ++k) out.push_back({K::Unknown, "« " + unknown[k] + " » : pas compris", static_cast<int>(k), true, true});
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
            break;
        case K::Hold1: a.hold1 = nextHold(a.hold1); break;
        case K::Hold2: a.hold2 = nextHold(a.hold2); break;
        case K::Slide: a.slide = false; break;
        case K::When: a.when = a.when == TasAdvice::When::Earlier ? TasAdvice::When::Later : TasAdvice::When::Any; break;
        case K::Power:
            if (chip.index >= 0 && static_cast<size_t>(chip.index) < a.powers.size()) a.powers.erase(a.powers.begin() + chip.index);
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
        default: break;
    }
}

}  // namespace cosmic
