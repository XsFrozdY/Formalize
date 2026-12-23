// What the exporter's own files share: each group is a file of its own beside this one.
#pragma once
#include "Export/Layout/Model.h"
#include "Export/GameSupport.h"
#include "Core/Trace.h"
#include "Core/Paths.h"

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace sx {

// Catalogue.cpp: The catalogues the exporter checks bar and text sources against.
std::wstring Listed(const std::wstring& id);
std::wstring SourceLabel(const std::wstring& id);
std::wstring PreviewText(const std::wstring& tmpl, std::vector<std::wstring>& unknown);
// Words.cpp: Small text helpers.
std::wstring Lower(std::wstring s);
std::wstring Trim(const std::wstring& s);
std::vector<std::wstring> Split(const std::wstring& s, wchar_t sep);
double ToNumber(const std::wstring& s, double fallback);
bool IsColor(const std::wstring& s);
std::wstring IdFrom(const std::wstring& name, const wchar_t* fallback);
std::wstring Unique(const std::wstring& base, std::set<std::wstring>& used);
bool Has(const std::wstring& lowerText, std::initializer_list<const wchar_t*> parts);
bool EndsWith(const std::wstring& s, const std::wstring& tail);
std::wstring Percent(double alpha);
// Units.cpp: Units: which one a frame follows, which exist.
std::wstring UnitForType(const std::wstring& type, std::wstring& group);
bool KnownUnit(const std::wstring& u);
// Guess.cpp: Old files without properties: what a Component is, by its name.
bool GuessFromName(const std::wstring& name, const std::wstring& unit, bool actionLayer, Role& role, std::wstring& value);
// RoleNames.cpp: The roles by name.
const std::set<std::wstring>& ExtraRoles();
Role RoleFrom(const std::wstring& r);
const wchar_t* RoleLabel(Role r);
// Skins.cpp: Blizzard's windows and frames: which a design skins or stands in for.
bool IsWindowType(const std::wstring& type);
std::vector<std::wstring> ReplacedFrames(const OutParent& p);
// ButtonActions.cpp: What a button can do.
const std::set<std::wstring>& ButtonActions();
std::wstring ButtonActionFromName(const std::wstring& name);
// Look.cpp: What a Component looks like: opacity, path lines, colours by value.
bool IsPathLine(const Shape& s, const TreeItem& layer);
double Opacity(const TreeItem& it);
uint32_t Rgb(double r, double g, double b);
std::vector<std::pair<std::wstring, uint32_t>> PowerVariants();
std::vector<std::pair<std::wstring, uint32_t>> HealthVariants();
std::vector<std::pair<std::wstring, uint32_t>> DamageVariants();   // a debuff bar's colour by the kind of damage (Data/DamageTypes.h)
bool TemplateSource(const std::wstring& source);
// StyleKit.cpp: The style kit: the parts a design lends to built-in windows.
const std::set<std::wstring>& StyleParts();
bool StretchablePart(const std::wstring& part);
bool ParseMargins(const std::wstring& text, int margin[4]);
std::wstring ShapeColor(const OutLayer& l, bool stroke);
void BuildStyleKit(Design& d);
// Controls.cpp: Designed controls (toggles, sliders, tabs, ...).
ControlInfo ReadControl(const TreeItem& li, const std::wstring& label, std::vector<std::wstring>& warn, std::vector<std::wstring>& errors);
std::wstring ControlSummary(const ControlInfo& c);
// CodeCheck.cpp: Custom code: what it may not use.
// Hidden.cpp: Elements hidden in the Designer: the question before an export.

}  // namespace sx
