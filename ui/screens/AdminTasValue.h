#pragma once
// ADMINISTRATION › TAS, the IA tab: the line of the TAS's network (docs/TAS.md « Le réseau de neurones »), from the
// training's progress file (TasProgress::value): « Réseau : 412 000 situations apprises · erreur ±0,18 s ».

#include <functional>
#include <string>

#include "engine/core/Math.h"

namespace cosmic {

class UIContext;
struct TasProgress;
struct TasValue;

namespace tasadmin {

/// The line's words (empty: nothing to say).
std::string valueLineText(const TasValue& v);
/// The line at the bottom of `r` when the training has a network, drawn by `text` (the screen's measured, fitted
/// text); `r` returned without the line's height (unchanged without a network, or when `r` is too small for it).
Rect valueLine(UIContext& ui, const TasProgress& p, const Rect& r, const std::function<void(const std::string&, const Rect&, float, Color)>& text);

}  // namespace tasadmin
}  // namespace cosmic
