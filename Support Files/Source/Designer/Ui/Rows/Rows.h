// What the settings rows share. Every row is a file of its own beside this one: <Name>Row.cpp holds
// PropertiesPanel::<Name>Row, which draws the row at `y` in the area `a` and says how high it was.
#pragma once
#include "Ui/PropertiesPanel.h"
#include "Export/GameSupport.h"
#include "App.h"
#include "Ui/Theme.h"
#include "Ui/PopupMenu.h"
#include "Ui/ColorPicker.h"
#include "Ui/Dialogs.h"
#include "Ui/CanvasPanel.h"
#include "Data/Catalog.h"
#include "Doc/ShapeGen.h"
#include "Tools/ToolHelpers.h"
#include "Tools/Transform.h"
#include "Tools/Layouts.h"
#include "Anim/Keyframes.h"
#include "Anim/Logic.h"
#include "Anim/Trigger.h"
#include "Data/EffectParams.h"
#include "Data/Elements.h"
#include "Render/FxRender.h"
#include <cmath>
#include <map>
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Lua/LuaCheck.h"
#include "Platform/FileAssoc.h"
#include "Plugins/PluginHost.h"
#include <algorithm>
#include <shellapi.h>

namespace fz {

struct Spec { double lo = 0, hi = 100, step = 1, def = 0; std::wstring unit; };
Spec ParseNum(const char* s);
std::vector<std::pair<std::string, std::wstring>> ParseChoices(const std::string& s);
std::wstring ChoiceLabel(const std::string& spec, const std::string& v);
constexpr double kPad = 12;

} // namespace fz
