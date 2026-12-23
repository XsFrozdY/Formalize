// Text templates with {id} tokens (checklist 1.8): in Code mode a token shows as
// [Label] ("[Player Name]"), in Preview mode as its sample ("Aileena Falanaar").
#pragma once
#include <string>
#include <vector>

namespace fz {

std::string ExpandText(const std::string& tpl, bool code, const std::string& nameFormat = "setting", int member = 0);
// (member: which one of a group its frame is shown for in Preview, 0 = the first)
std::vector<std::string> TokensIn(const std::string& tpl);
// Unknown tokens are reported once each (checklist 0.7, "something that doesn't exist").
std::vector<std::string> UnknownTokens(const std::string& tpl);

} // namespace fz
