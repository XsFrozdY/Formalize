// The upload checks on the command line: "Formalize Designer.exe" --upload <command> ... (see UploadCli.cpp).
#pragma once

#include "policy.h"
#include "validate.h"

#include <string>
#include <vector>

namespace fz::upload {

// args[0] is the command. The report goes into out; returns the exit code.
int RunUploadCli(const std::vector<std::string>& args, std::string& out);

// Support Files\Data\upload_policy.json and Support Files\Logs\upload_audit.jsonl beside the program.
std::string DefaultPolicyPath();
std::string DefaultAuditLog();

// Adds one audit line for v to the log (chained to the line before it) and returns it in line.
bool AppendAudit(const ValidationResult& v, const Policy& policy, const std::string& inputName, const std::string& uploader,
                 double ms, const std::string& logPath, std::string& line, std::string& err);

}  // namespace fz::upload
