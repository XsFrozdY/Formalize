// Designer plugins (.fdpi in Plugins\Designer, checklist 1.14): a DLL with a
// stable C interface (FormalizePlugin.h). Loaded at start; a plugin that fails
// is switched off and reported instead of crashing the Designer.
#pragma once
#include <string>
#include <vector>

namespace fz::plugins {

struct Info {
    std::wstring file;          // full path
    std::wstring name;
    std::wstring description;
    std::wstring error;         // why it was switched off
    bool enabled = true;
    void* module = nullptr;
};

void LoadAll();
void UnloadAll();
std::vector<Info>& List();
void SetEnabled(const std::wstring& file, bool on);   // remembered in settings; takes effect at once

// Events sent to every loaded plugin (guarded).
void SendEvent(const char* name, const char* data);

} // namespace fz::plugins
