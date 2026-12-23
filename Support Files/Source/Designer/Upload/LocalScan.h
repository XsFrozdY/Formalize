// The local scan (checklist 0.10, Layer 3): the store's own checks, run on this PC as a warning
// before sharing, opening a downloaded preset or exporting custom code to the game. A convenience
// check, not a guarantee: anyone can rebuild the Designer without it; the store's gate is what holds.
#pragma once

#include "policy.h"

#include <string>
#include <vector>

namespace fz::upload {

// Support Files\Data\upload_policy.json, read once; nullptr when it is missing or damaged.
const Policy* LocalPolicy();
// The policy's text (for the addon's Policy.lua): the store's live policy (Settings\store_policy.json,
// fetched and checked by the store client) when it builds on the shipped one, else the shipped one.
std::string LocalPolicyText();
// After the store client saved a newer live policy: the next LocalPolicy() reads it.
void ReloadLocalPolicy();

// A whole project file: why the store would refuse it (empty = nothing found, or no policy).
std::vector<std::string> ScanFile(const std::string& bytes);

// One piece of custom code (Check design and Export): why the store would refuse it.
std::vector<std::string> ScanCode(const std::string& code);

// The warning shown with the reasons, labelled as the convenience check it is.
std::wstring WarningText(const std::vector<std::string>& reasons, const std::wstring& question);

}  // namespace fz::upload
