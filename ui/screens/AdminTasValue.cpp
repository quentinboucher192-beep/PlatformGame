#include "ui/screens/AdminTasValue.h"

#include <cstdio>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/tas/TasProgress.h"
#include "ui/screens/AdminTas.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::tasadmin {

std::string valueLineText(const TasValue& v) {
    if (v.samples <= 0) return {};
    const std::string n = countText(v.samples);
    if (v.trainedAt.empty()) return "Réseau : " + n + (v.samples > 1 ? " situations recueillies, pas encore entraîné" : " situation recueillie, pas encore entraîné");
    if (v.maeMs <= 0) return "Réseau : " + n + (v.samples > 1 ? " situations apprises" : " situation apprise");  // (its error not measured yet)
    // « ±0,18 s »: the mean error on the runs held out (the French decimal comma).
    char err[32];
    std::snprintf(err, sizeof err, "%.2f", static_cast<double>(v.maeMs) / 1000.0);
    std::string e = err;
    for (char& c : e)
        if (c == '.') c = ',';
    return "Réseau : " + n + (v.samples > 1 ? " situations apprises" : " situation apprise") + " · erreur ±" + e + " s";
}

Rect valueLine(UIContext& ui, const TasProgress& p, const Rect& r, const std::function<void(const std::string&, const Rect&, float, Color)>& text) {
    if (!p.value) return r;
    const std::string line = valueLineText(*p.value);
    const float h = ui.s(18);
    if (line.empty() || r.h < h * 4.0f) return r;
    text(line, {r.x, r.bottom() - h, r.w, h}, 11.0f, ui.theme().violet);
    return {r.x, r.y, r.w, r.h - h - ui.s(4)};
}

}  // namespace cosmic::tasadmin
