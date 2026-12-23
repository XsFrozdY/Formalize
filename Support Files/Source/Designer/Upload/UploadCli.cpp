// "Formalize Designer.exe" --upload <command> ...: sUIte's suivalidate and suisign tools, built in.
//
//   validate <input> [--policy <file>] [--out <rebuilt file>] [--log <audit.jsonl>] [--uploader <id>]
//       checks one upload (.fpf or pack .zip) and writes its rebuilt form; the audit line goes to the log
//       (default Support Files\Logs\upload_audit.jsonl). Exit 0 accepted, 1 rejected, 2 usage or internal error.
//   selftest                                   SHA-512 and Ed25519 test vectors
//   keygen <key file> <public file>            a new release signing key (refuses to overwrite)
//   manifest <release dir> [--policy-version <v>]   <dir>/manifest.json (SHA-512 per file)
//   sign <release dir> --key <key file>        <dir>/manifest.sig
//   verify <release dir> --pub <public file>   exit 0 only if signature, hashes and file set match
//   identity [--dir <folder>]                  this install's identity (made on first use)
//   request <file> --account <name> [--dir <folder>]   a signed upload request for <file>
//
// Never executes or opens anything from an upload; reads it once into memory with a size cap.
#include "UploadCli.h"

#include "cli.h"
#include "common.h"
#include "ed25519.h"
#include "identity.h"
#include "manifest.h"
#include "policy.h"
#include "selftest.h"
#include "sha512.h"
#include "validate.h"

#include "Core/Trace.h"

#include <windows.h>

#include <chrono>
#include <exception>
#include <filesystem>

namespace fz::upload {
namespace {

std::string Opt(const std::vector<std::string>& a, const char* name) {
    for (size_t i = 1; i + 1 < a.size(); ++i)
        if (a[i] == name) return a[i + 1];
    return "";
}

bool ReadText(const std::string& path, std::string& out, std::string& err) {
    Bytes b;
    if (!ReadFileLimited(path, 1 << 20, b, err)) return false;
    out.assign(b.begin(), b.end());
    return true;
}

int Usage(std::string& out) {
    out += "usage: --upload validate <input> [--policy <file>] [--out <file>] [--log <audit.jsonl>] [--uploader <id>]\n"
           "       --upload selftest | keygen <key> <public> | manifest <dir> [--policy-version <v>]\n"
           "       --upload sign <dir> --key <key> | verify <dir> --pub <public> | identity [--dir <folder>]\n"
           "       --upload request <file> --account <name> [--dir <folder>]\n";
    return 2;
}

int Validate(const std::vector<std::string>& args, std::string& out) {
    std::string input, policyPath = DefaultPolicyPath(), outPath, logPath = DefaultAuditLog(), uploader;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto next = [&](std::string& dst) { if (i + 1 >= args.size()) return false; dst = args[++i]; return true; };
        bool ok = true;
        if (a == "--policy") ok = next(policyPath);
        else if (a == "--out") ok = next(outPath);
        else if (a == "--log") ok = next(logPath);
        else if (a == "--uploader") ok = next(uploader);
        else if (!a.empty() && a[0] == '-') ok = false;
        else if (input.empty()) input = a;
        else ok = false;
        if (!ok) return Usage(out);
    }
    if (input.empty()) return Usage(out);
    Policy policy;
    std::string err;
    if (!LoadPolicy(policyPath, policy, err)) { out += "validate: " + err + "\n"; return 2; }
    auto t0 = std::chrono::steady_clock::now();
    Bytes data;
    bool tooBig = false;
    ValidationResult v;
    if (!ReadFileLimited(input, policy.limits.maxUploadBytes, data, err, &tooBig)) {
        if (!tooBig) { out += "validate: " + err + "\n"; return 2; }
        v.detectedType = "unread";
        v.report.Add("INPUT_TOO_LARGE", Severity::Policy, err);
    } else {
        v = ValidateUpload(data, policy);
    }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::string line;
    if (!AppendAudit(v, policy, BaseName(input), uploader, ms, logPath, line, err)) { out += "validate: " + err + "\n"; return 2; }
    out += line + "\n";
    for (const Finding& f : v.report.Findings()) out += "  " + f.code + " (" + SeverityName(f.severity) + "): " + f.detail + (f.where.empty() ? "" : " at " + f.where) + "\n";
    if (!v.Accepted()) return 1;
    if (!outPath.empty() && !WriteFileAtomic(outPath, v.canonical, err)) { out += "validate: " + err + "\n"; return 2; }
    return 0;
}

std::string ExeDir() {
    wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(nullptr, buf, 32768);
    if (n == 0 || n >= 32768) return "";
    return std::filesystem::path(buf).parent_path().u8string();
}

}  // namespace

std::string DefaultPolicyPath() { return ExeDir() + "\\Support Files\\Data\\upload_policy.json"; }
std::string DefaultAuditLog() { return ExeDir() + "\\Support Files\\Logs\\upload_audit.jsonl"; }

bool AppendAudit(const ValidationResult& v, const Policy& policy, const std::string& inputName, const std::string& uploader,
                 double ms, const std::string& logPath, std::string& line, std::string& err) {
    FZ_TRACE();
    std::string last = LastLine(logPath);
    std::string prev = last.empty() ? "" : Sha512Hex(Bytes(last.begin(), last.end()));
    line = AuditLine(v, policy, inputName, uploader, ms, prev);
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(logPath).parent_path(), ec);
    return AppendLine(logPath, line, err);
}

int RunUploadCli(const std::vector<std::string>& args, std::string& out) {
    FZ_TRACE();
    if (args.empty()) return Usage(out);
    const std::string& cmd = args[0];
    std::string err;
    try {
        if (cmd == "validate") return Validate(args, out);
        if (cmd == "selftest") {
            int fails = RunCryptoSelfTest(false);
            out += std::string(fails ? "SELFTEST FAILED" : "selftest passed") + " (" + std::to_string(fails) + " failures)\n";
            return fails ? 1 : 0;
        }
        if (cmd == "keygen" && args.size() == 3) {
            std::error_code ec;
            if (std::filesystem::exists(std::filesystem::u8path(args[1]), ec) || std::filesystem::exists(std::filesystem::u8path(args[2]), ec)) {
                out += "keygen: refusing to overwrite an existing key file\n";
                return 2;
            }
            SigningKey key;
            if (!GenerateSigningKey(key, err)) { out += "keygen: " + err + "\n"; return 2; }
            std::string secret = SigningKeyJson(key), pub = Hex(key.publicKey) + "\n";
            if (!WriteFileAtomic(args[1], Bytes(secret.begin(), secret.end()), err) || !WriteFileAtomic(args[2], Bytes(pub.begin(), pub.end()), err)) {
                out += "keygen: " + err + "\n";
                return 2;
            }
            out += "key id " + KeyId(key.publicKey) + "\n";
            return 0;
        }
        if (cmd == "manifest" && args.size() >= 2) {
            std::string json;
            if (!BuildManifest(args[1], Opt(args, "--policy-version"), json, err) || !WriteFileAtomic(args[1] + "/manifest.json", Bytes(json.begin(), json.end()), err)) {
                out += "manifest: " + err + "\n";
                return 2;
            }
            out += "wrote " + args[1] + "/manifest.json\n";
            return 0;
        }
        if (cmd == "sign" && args.size() >= 2 && !Opt(args, "--key").empty()) {
            std::string keyText, manifest;
            SigningKey key;
            if (!ReadText(Opt(args, "--key"), keyText, err) || !ParseSigningKey(keyText, key, err) || !ReadText(args[1] + "/manifest.json", manifest, err)) {
                out += "sign: " + err + "\n";
                return 2;
            }
            std::string sig = SignManifest(manifest, key);
            if (!WriteFileAtomic(args[1] + "/manifest.sig", Bytes(sig.begin(), sig.end()), err)) { out += "sign: " + err + "\n"; return 2; }
            out += "signed with key id " + KeyId(key.publicKey) + "\n";
            return 0;
        }
        if (cmd == "verify" && args.size() >= 2 && !Opt(args, "--pub").empty()) {
            std::string pubText;
            Bytes pub;
            if (!ReadText(Opt(args, "--pub"), pubText, err) || !ParsePublicKey(pubText, pub, err)) { out += "verify: " + err + "\n"; return 2; }
            Report r;
            bool ok = VerifyRelease(args[1], pub, r);
            for (const Finding& f : r.Findings()) out += f.code + ": " + f.detail + "\n";
            out += ok ? "release verified\n" : "RELEASE REJECTED\n";
            return ok ? 0 : 1;
        }
        if (cmd == "identity") {
            InstallIdentity id;
            if (!LoadOrCreateIdentity(Opt(args, "--dir"), id, err)) { out += "identity: " + err + "\n"; return 2; }
            out += "{\"install_id\":\"" + id.installId + "\",\"public_key\":\"" + Hex(id.publicKey) + "\",\"created\":\"" + id.created + "\"}\n";
            return 0;
        }
        if (cmd == "request" && args.size() >= 2 && !Opt(args, "--account").empty()) {
            InstallIdentity id;
            Bytes data;
            if (!LoadOrCreateIdentity(Opt(args, "--dir"), id, err) || !ReadFileLimited(args[1], 64u << 20, data, err)) { out += "request: " + err + "\n"; return 2; }
            UploadRequest req;
            req.account = Opt(args, "--account");
            req.fileSha512 = Sha512Hex(data);
            req.fileBytes = data.size();
            req.designerVersion = kToolVersion;
            std::string json;
            if (!SignUploadRequest(id, req, json, err)) { out += "request: " + err + "\n"; return 2; }
            out += json + "\n";
            return 0;
        }
    } catch (const std::exception& e) {
        out += cmd + ": internal error: " + e.what() + "\n";
        return 2;
    }
    return Usage(out);
}

}  // namespace fz::upload
