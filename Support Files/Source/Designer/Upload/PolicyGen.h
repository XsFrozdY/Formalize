// The upload policy generator: "Formalize Designer.exe" --make-policy [<out file>]
// (default Support Files\Data\upload_policy.json beside the program).
#pragma once

#include <string>

namespace fz::upload {

// The policy JSON, built from the Designer's own rows, catalogues, sandbox and presets.
// log gets what was learned from the presets and any problem.
bool BuildPolicy(std::string& out, std::string& log);

// Builds it and writes it to outPath; 0 on success.
// The addon's copy of the shared policy's Lua rules (Policy.lua), from upload_policy.json's text:
// its version, blocked names, blocked frame methods and blocked text, so the addon's sandbox
// judges code like the Designer and the store gate. Empty if the policy can't be read.
std::string AddonPolicyLua(const std::string& policyJson);
int MakePolicy(const std::wstring& outPath, std::string& log);

}  // namespace fz::upload
