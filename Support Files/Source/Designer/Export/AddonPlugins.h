// Addon plugins (.fapi, checklist 0.5 / 1.14 / 4.21). WoW can't load a .fapi, so on Export the
// Designer unpacks each one from Plugins\Addon into .lua files inside the addon (Plugins\), each a
// call to the addon's plugin interface (Sandbox.lua: Formalize.Sandbox.Plugin), and lists them in
// the .toc. A .fapi is Lua text: one file, or several separated by lines "--@file <name>.lua".
// Every file gets the same blocked-name check as Custom Code first; one that fails isn't installed.
#pragma once
#include <string>
#include <vector>

namespace fz::exporter {

struct PluginFile { std::string name, code; };   // "Helper.lua", its Lua
// The files of one .fapi ("Stem" names the single-file case).
std::vector<PluginFile> UnpackFapi(const std::string& stem, const std::string& text);
// The addon file for one of them: the plugin interface call with the code as a long string.
std::string PluginLua(const std::string& plugin, const PluginFile& f);
// The .toc without Formalize's plugin lines (to tell an unchanged addon apart).
std::string TocWithoutPlugins(const std::string& toc);
// Puts every .fapi of Plugins\Addon into the addon folder `addonDir` and its .toc; removes plugin
// files that are no longer there. Returns what happened (one line per plugin); `changed` when
// anything was written.
std::wstring InstallAddonPlugins(const std::wstring& addonDir, bool& changed);

} // namespace fz::exporter
