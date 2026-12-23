// Program settings, recent files and remembered folders, kept in
// Support Files\Settings\settings.json so they travel with the folder (0.4).
#pragma once
#include "Core/Json.h"
#include <string>
#include <vector>

namespace fz::settings {

void Load();
void Save();                                   // written through a temp file
Json& Root();

std::string Str(const std::string& key, const std::string& def = "");
double Num(const std::string& key, double def = 0);
bool Bool(const std::string& key, bool def = false);
void Set(const std::string& key, Json v);      // saves on the next Save()

std::vector<std::wstring> RecentFiles();       // newest first, at most 5
void AddRecentFile(const std::wstring& path);

} // namespace fz::settings
