// .fpf (Formalize Project File) checks and canonical rebuild for uploads (checklist 1.12, from sUIte's
// suidoc.cpp, which did the same for the binary .suiDoc).
//
// The file is read with the strict upload JSON reader (duplicate keys and deep nesting are refused), every
// key is checked against the format (unknown keys are refused, not kept), every property against the policy
// (allowlists, ranges, text rules, custom code scan), and the tree against the level rules and limits.
//
// The upload pipeline only ever publishes the REBUILT file: the Designer's own reader and writer make it again
// from their model with nothing unknown kept, so padding, hidden keys or odd encodings can't survive. When the
// rebuild fails or changes the tree, the upload stops (checklist: "the upload stops if that fails").
#pragma once

#include "common.h"
#include "policy.h"

namespace fz::upload {

// Checks the bytes; on success canonical holds the rebuilt file (UTF-8 JSON).
bool ValidateFpf(const Bytes& bytes, const Policy& policy, Bytes& canonical, Report& report);

// The text rules every user string follows (control and direction characters, WoW escapes, length).
bool CheckTextRules(const std::string& s, uint64_t maxChars, const Policy& p, Report& r, const std::string& where);

}  // namespace fz::upload
