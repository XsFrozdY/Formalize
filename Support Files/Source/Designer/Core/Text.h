// Text conversion helpers (UTF-8 <-> UTF-16) and small string utilities.
#pragma once
#include <string>
#include <vector>

namespace fz {

std::wstring Widen(const std::string& utf8);
std::string Narrow(const std::wstring& wide);
std::string Trim(const std::string& s);
std::vector<std::string> Split(const std::string& s, char sep);
bool StartsWith(const std::string& s, const std::string& prefix);
bool EndsWith(const std::string& s, const std::string& suffix);
std::string ToLower(std::string s);
std::string FormatNumber(double v, int maxDecimals = 3);
double ParseNumber(const std::string& s, double fallback);

} // namespace fz
