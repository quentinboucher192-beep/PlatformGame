#include "engine/core/ReportExtras.h"
#include "CosmicVersion.h"

#include <miniz.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <deque>
#include <mutex>

#include "engine/core/DiagState.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Reports.h"
#include "engine/core/StackTrace.h"
#include "engine/core/SystemStats.h"
#include "engine/core/Tasks.h"

#ifndef COSMIC_BUILD_COMMIT
#define COSMIC_BUILD_COMMIT "inconnu"
#endif

namespace cosmic::reports {

namespace {

std::mutex g_mutex;
std::deque<Json> g_memory;  // the history of this session
constexpr size_t kMemoryKept = 16;

std::string jstr(const Json& j, const char* k) {
    if (!j.is_object() || !j.contains(k)) return {};
    const Json& v = j[k];
    if (v.is_string()) return v.get<std::string>();
    if (v.is_null()) return {};
    return v.dump();
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }

}  // namespace

Json buildInfo() {
    Json b = {{"version", std::string(COSMIC_VERSION_STRING)}, {"commit", std::string(COSMIC_BUILD_COMMIT)}};
#if defined(_MSC_VER)
    b["compiler"] = "MSVC " + std::to_string(_MSC_VER);
#elif defined(__clang__)
    b["compiler"] = std::string("Clang ") + __clang_version__;
#elif defined(__GNUC__)
    b["compiler"] = "GCC " + std::to_string(__GNUC__) + "." + std::to_string(__GNUC_MINOR__);
#endif
#if defined(NDEBUG)
    b["config"] = "Release";
#else
    b["config"] = "Debug";
#endif
    // The program's own module: what finds its symbols again (the PDB of this very build, its build-id).
    const auto mods = stack::modules();
    if (!mods.empty()) {
        const stack::Module& exe = mods.front();
        b["executable"] = exe.name;
        if (!exe.pdbGuid.empty()) b["pdb"] = {{"name", exe.pdbName}, {"guid", exe.pdbGuid}, {"age", exe.pdbAge}};
        if (exe.timeDateStamp) {
            char t[16];
            std::snprintf(t, sizeof t, "%08X", exe.timeDateStamp);
            b["timestamp"] = t;
        }
        if (!exe.buildId.empty()) b["build_id"] = exe.buildId;
    }
    b["symbols"] = stack::symbolsReady();
    return b;
}

Json noteMemory(const char* when) {
    Json m = sysinfo::toJson(sysinfo::memory());
    m["when"] = when ? when : "";
    m["at"] = nowIso();
    std::lock_guard lock(g_mutex);
    g_memory.push_back(m);
    while (g_memory.size() > kMemoryKept) g_memory.erase(g_memory.begin() + 1);  // the launch is always kept
    return m;
}

Json memoryHistory() {
    std::lock_guard lock(g_mutex);
    Json a = Json::array();
    for (const Json& m : g_memory) a.push_back(m);
    return a;
}

void addDebugInfo(Json& report) {
    report["build"] = buildInfo();
    Json now = noteMemory("rapport");
    now.erase("when");
    report["memory"] = now;
    report["memory_history"] = memoryHistory();
    if (!report.contains("context") || !report["context"].is_object()) report["context"] = Json::object();
    const Json ctx = diag::contextJson();
    for (auto it = ctx.begin(); it != ctx.end(); ++it) report["context"][it.key()] = it.value();
    report["log"] = diag::logJson();
    report["inputs"] = diag::inputsJson();
    Json failed = Json::array();
    for (const task::Failure& f : task::failures()) failed.push_back(task::toJson(f));
    if (!failed.empty()) report["worker_exceptions"] = failed;
    Json mods = Json::array();
    for (const stack::Module& m : stack::modules()) mods.push_back(stack::toJson(m));
    report["modules"] = mods;
    if (const std::string c = sysinfo::cpuName(); !c.empty() && report.contains("system")) report["system"]["cpu"] = c;
}

// ------------------------------------------------------------------ the secrets

bool secretKey(const std::string& key) {
    std::string k;
    for (char c : key) k += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    static const char* kWords[] = {"token", "password", "passwd", "secret", "cookie", "authorization", "api_key", "apikey", "credential", "private_key"};
    for (const char* w : kWords)
        if (k.find(w) != std::string::npos) return true;
    return false;
}

std::string stripSecrets(const std::string& in) {
    std::string s = in;
    // "token=…", "password: …", "Authorization: Bearer …", "secret=…": the value up to a space, a quote, a separator.
    static const char* kKeys[] = {"access_token", "refresh_token", "token", "password", "passwd", "secret", "authorization", "bearer", "api_key",
                                  "apikey", "cookie", "session_id", "sessionid"};
    std::string lower;
    for (char c : s) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const char* key : kKeys) {
        const size_t klen = std::char_traits<char>::length(key);
        size_t at = 0;
        while ((at = lower.find(key, at)) != std::string::npos) {
            size_t v = at + klen;
            // Its separator ("=", ":", "\":", a space after Bearer), then its value.
            size_t p = v;
            while (p < s.size() && (s[p] == '"' || s[p] == '\'' || s[p] == ' ')) ++p;
            const bool sep = p < s.size() && (s[p] == '=' || s[p] == ':');
            const bool bearer = std::string(key) == "bearer" && v < s.size() && s[v] == ' ';
            if (!sep && !bearer) {
                at = v;
                continue;
            }
            if (sep) ++p;
            while (p < s.size() && (s[p] == ' ' || s[p] == '"' || s[p] == '\'')) ++p;
            if (std::string(key) == "authorization") {  // "Authorization: Bearer xyz": the scheme kept, its value removed
                size_t w = p;
                while (w < s.size() && std::isalpha(static_cast<unsigned char>(s[w]))) ++w;
                if (w < s.size() && s[w] == ' ') p = w + 1;
            }
            size_t e = p;
            while (e < s.size() && s[e] != ' ' && s[e] != '"' && s[e] != '\'' && s[e] != '&' && s[e] != ',' && s[e] != ';' && s[e] != '}' &&
                   s[e] != '\n')
                ++e;
            if (e > p && s.compare(p, e - p, "[retiré]") != 0) {
                s.replace(p, e - p, "[retiré]");
                lower.replace(p, e - p, "[retiré]");
            }
            at = p + 1;
        }
    }
    // E-mail addresses.
    for (size_t a = s.find('@'); a != std::string::npos; a = s.find('@', a + 1)) {
        size_t b = a, e = a + 1;
        auto local = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '_' || c == '-' || c == '+'; };
        while (b > 0 && local(s[b - 1])) --b;
        while (e < s.size() && (std::isalnum(static_cast<unsigned char>(s[e])) || s[e] == '.' || s[e] == '-')) ++e;
        const std::string domain = s.substr(a + 1, e - a - 1);
        if (b < a && domain.find('.') != std::string::npos && domain.front() != '.' && domain.back() != '.') {
            s.replace(b, e - b, "[courriel]");
            a = b;
        }
    }
    // IPv4 addresses (four numbers up to 255; not a version « 2.131.0.4 » kept in a field named so: scrubJson).
    for (size_t i = 0; i < s.size(); ++i) {
        if (!isDigit(s[i]) || (i > 0 && (isDigit(s[i - 1]) || s[i - 1] == '.'))) continue;
        size_t p = i;
        int parts = 0;
        bool ok = true;
        while (parts < 4) {
            size_t q = p;
            int v = 0;
            while (q < s.size() && isDigit(s[q]) && q - p < 3) v = v * 10 + (s[q++] - '0');
            if (q == p || v > 255 || (q < s.size() && isDigit(s[q]))) {
                ok = false;
                break;
            }
            ++parts;
            p = q;
            if (parts < 4) {
                if (p >= s.size() || s[p] != '.') {
                    ok = false;
                    break;
                }
                ++p;
            }
        }
        if (ok && parts == 4 && !(p < s.size() && s[p] == '.')) {
            const std::string ip = s.substr(i, p - i);
            if (ip != "127.0.0.1" && ip != "0.0.0.0") {
                s.replace(i, p - i, "[adresse IP]");
                i += std::char_traits<char>::length("[adresse IP]") - 1;
            }
        }
    }
    return s;
}

// ------------------------------------------------------------------ the readable report

namespace {

// The readable report is written in the language of the game, like the Rapports screen that
// copies or exports it (the JSON beside it stays as recorded, in French): every line goes through
// i18n::tr, the parts inserted into a line (summary, crumbs, thread roles…) being translated too.
void section(std::string& md, const std::string& title) { md += "\n## " + i18n::tr(title) + "\n\n"; }

void frames(std::string& md, const Json& stack) {
    if (!stack.is_array() || stack.empty()) {
        md += i18n::tr("(aucune)") + "\n";
        return;
    }
    int i = 0;
    for (const Json& f : stack) {
        const std::string line = f.is_string() ? f.get<std::string>() : jstr(f, "text").empty() ? jstr(f, "name") : jstr(f, "text");
        md += std::to_string(i++) + ". `" + line + "`\n";
    }
}

void table(std::string& md, const Json& obj) {
    if (!obj.is_object() || obj.empty()) {
        md += i18n::tr("(rien)") + "\n";
        return;
    }
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (it.value().is_object()) {
            md += "- **" + it.key() + "**\n";
            for (auto in = it.value().begin(); in != it.value().end(); ++in)
                md += "  - " + in.key() + ": " + (in.value().is_string() ? i18n::tr(in.value().get<std::string>()) : in.value().dump()) + "\n";
        } else {
            md += "- " + it.key() + ": " + (it.value().is_string() ? i18n::tr(it.value().get<std::string>()) : it.value().dump()) + "\n";
        }
    }
}

}  // namespace

std::string toMarkdown(const Json& r) {
    std::string md;
    md += i18n::tr("# Rapport " + jstr(r, "type") + " — " + jstr(r, "summary")) + "\n\n";
    md += i18n::tr("- Écrit le : " + jstr(r, "created")) + "\n";
    md += i18n::tr("- Version du jeu : " + jstr(r, "game_version")) + "\n";
    if (r.contains("build")) md += i18n::tr("- Compilation : " + r["build"].dump()) + "\n";
    if (r.contains("trigger")) md += i18n::tr("- Déclencheur : " + jstr(r, "trigger")) + "\n";
    if (r.contains("crash")) {
        section(md, "Plantage");
        table(md, r["crash"]);
    }
    if (r.contains("blocked_s")) {
        section(md, "Blocage");
        md += i18n::tr("- Bloqué : " + jstr(r, "blocked_s") + " s (seuil " + jstr(r, "threshold_s") + " s), " +
                       (r.value("resolved", false) ? "le jeu a repris" : "pas encore repris")) +
              "\n";
    }
    if (r.contains("main_thread")) {
        section(md, "Pile du fil principal (au moment du blocage)");
        if (!jstr(r["main_thread"], "error").empty()) md += i18n::tr("Non lue : " + jstr(r["main_thread"], "error")) + "\n";
        frames(md, r["main_thread"].value("stack", Json::array()));
        if (r["main_thread"].contains("registers")) {
            md += "\n" + i18n::tr("Registres :") + "\n";
            table(md, r["main_thread"]["registers"]);
        }
    }
    if (r.contains("stack")) {
        section(md, r.contains("crash") ? "Pile du plantage" : "Actions en cours (PERF_SCOPE)");
        frames(md, r["stack"]);
    }
    if (r.contains("scopes") && r["scopes"].is_array() && !r["scopes"].empty()) {
        section(md, "Actions en cours (PERF_SCOPE)");
        for (const Json& s : r["scopes"]) md += "- " + (s.is_string() ? s.get<std::string>() : s.dump()) + "\n";
    }
    if (r.contains("registers")) {
        section(md, "Registres");
        table(md, r["registers"]);
    }
    if (r.contains("worker_exceptions")) {
        section(md, "Erreurs dans des tâches de fond");
        for (const Json& w : r["worker_exceptions"]) {
            md += i18n::tr("### " + jstr(w, "task") + " — " + jstr(w, "type") + " : " + jstr(w, "what") + " (fil " + jstr(w, "thread") + ")") + "\n\n";
            frames(md, w.value("stack", Json::array()));
        }
    }
    if (r.contains("threads")) {
        section(md, "Autres fils");
        for (const Json& t : r["threads"]) {
            md += i18n::tr("### Fil " + jstr(t, "id") + " " + jstr(t, "role")) + "\n\n";
            frames(md, t.value("stack", Json::array()));
        }
    }
    if (r.contains("memory")) {
        section(md, "Mémoire");
        table(md, r["memory"]);
    }
    if (r.contains("memory_history")) {
        section(md, "Historique de la mémoire");
        for (const Json& m : r["memory_history"])
            md += "- " + jstr(m, "at") + " (" + i18n::tr(jstr(m, "when")) + "): " + (m.contains("process") ? m["process"].dump() : std::string()) + "\n";
    }
    if (r.contains("system")) {
        section(md, "Ordinateur");
        table(md, r["system"]);
    }
    if (r.contains("context")) {
        section(md, "Contexte");
        table(md, r["context"]);
    }
    if (r.contains("breadcrumbs")) {
        section(md, "Fil des événements");
        for (const Json& c : r["breadcrumbs"]) md += i18n::tr("- " + jstr(c, "at_s") + " s : " + jstr(c, "text")) + "\n";
    }
    if (r.contains("log")) {
        section(md, "Dernières lignes du journal");
        md += "```\n";
        for (const Json& l : r["log"]) md += (l.is_string() ? l.get<std::string>() : jstr(l, "text")) + "\n";
        md += "```\n";
    }
    if (r.contains("inputs") && !r["inputs"].empty()) {
        section(md, "Dernières entrées (pas · joueur · octets)");
        md += "```\n";
        for (const Json& in : r["inputs"])
            md += in.is_string() ? in.get<std::string>() + "\n" : jstr(in, "frame") + " " + jstr(in, "player") + " " + jstr(in, "bytes") + "\n";
        md += "```\n";
    }
    if (r.contains("modules")) {
        section(md, "Modules chargés");
        for (const Json& m : r["modules"]) {
            md += i18n::tr("- " + jstr(m, "name") + " @ " + jstr(m, "base") + " (" + jstr(m, "size") + " octets)");
            if (!jstr(m, "version").empty()) md += " v" + jstr(m, "version");
            if (!jstr(m, "timestamp").empty()) md += " · " + i18n::tr("Horodatage") + " " + jstr(m, "timestamp");
            if (!jstr(m, "pdb_guid").empty()) md += " · " + i18n::tr("PDB " + jstr(m, "pdb") + " " + jstr(m, "pdb_guid") + " âge " + jstr(m, "pdb_age"));
            if (!jstr(m, "build_id").empty()) md += " build-id " + jstr(m, "build_id");
            md += "\n";
        }
    }
    if (r.contains("dump")) {
        section(md, "Minidump");
        md += (r.value("dump", false) ? i18n::tr("Écrit (" + jstr(r, "dump_flags") + ", " + jstr(r, "dump_bytes") + " octets) : le fichier .dmp du même nom.")
                                       : i18n::tr("Aucun.")) +
              "\n";
        if (!jstr(r, "dump_error").empty()) md += i18n::tr("Erreur : " + jstr(r, "dump_error")) + "\n";
    }
    md += "\n" +
          i18n::tr("## Retrouver les fonctions\n\n"
                   "- Windows : ouvrir le .dmp dans Visual Studio ou WinDbg avec CosmicPlatformer.pdb de la même version (son GUID et son âge "
                   "ci-dessus) ; une adresse « CosmicPlatformer.exe+0x… » se lit `ln CosmicPlatformer+0x…` dans WinDbg.\n"
                   "- Linux : `addr2line -f -C -e CosmicPlatformer 0x…` pour chaque « CosmicPlatformer+0x… » (le build-id ci-dessus désigne le "
                   "binaire exact).") +
          "\n";
    return md;
}

std::string clipboardText(const Json& report) { return toMarkdown(report) + "\n## JSON\n\n```json\n" + report.dump(1) + "\n```\n"; }

std::optional<fs::path> exportZip(const fs::path& file) {
    auto text = FileUtil::readText(file);
    if (!text) return std::nullopt;
    Json j = Json::parse(*text, nullptr, false);
    if (j.is_discarded()) return std::nullopt;
    fs::path zip = file;
    zip.replace_extension(".zip");
    const std::string stem = Paths::toUtf8(file.stem());
    const std::string md = toMarkdown(j);
    mz_zip_archive a{};
    const std::string zipPath = Paths::toUtf8(zip);
    if (!mz_zip_writer_init_heap(&a, 0, 0)) return std::nullopt;
    bool ok = mz_zip_writer_add_mem(&a, (stem + ".json").c_str(), text->data(), text->size(), MZ_BEST_COMPRESSION) &&
              mz_zip_writer_add_mem(&a, (stem + ".md").c_str(), md.data(), md.size(), MZ_BEST_COMPRESSION);
    fs::path dmp = file;
    dmp.replace_extension(".dmp");
    std::error_code ec;
    if (ok && fs::exists(dmp, ec)) {
        if (auto bytes = FileUtil::readBinary(dmp)) ok = mz_zip_writer_add_mem(&a, (stem + ".dmp").c_str(), bytes->data(), bytes->size(), MZ_BEST_SPEED);
    }
    void* buf = nullptr;
    size_t size = 0;
    ok = ok && mz_zip_writer_finalize_heap_archive(&a, &buf, &size);
    std::string data;
    if (ok && buf) data.assign(static_cast<const char*>(buf), size);
    if (buf) mz_free(buf);  // handed over by finalize: freed here
    mz_zip_writer_end(&a);
    if (!ok || !FileUtil::writeTextAtomic(zip, data)) return std::nullopt;
    return zip;
}

}  // namespace cosmic::reports
