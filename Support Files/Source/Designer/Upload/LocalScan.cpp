// The local scan (see LocalScan.h).
#include "LocalScan.h"

#include "luascan.h"
#include "validate.h"

#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"

#include <memory>

namespace fz::upload {
namespace {

std::vector<std::string> Reasons(const Report& r) {
    FZ_TRACE();
    std::vector<std::string> out;
    for (const Finding& f : r.Findings()) out.push_back(f.detail + (f.where.empty() ? "" : " (" + f.where + ")") + " [" + f.code + "]");
    return out;
}

}  // namespace

namespace {
std::vector<std::unique_ptr<Policy>> g_policies;   // kept: a caller may still hold an older one
std::string g_policyText;
bool g_tried = false;
}  // namespace

std::string LocalPolicyText() {
    FZ_TRACE();
    std::string shipped, live, err;
    paths::ReadFile(paths::Support(L"Data\\upload_policy.json"), shipped);
    Policy s, l;
    if (!ParsePolicy(shipped, s, err)) return "";
    if (paths::ReadFile(paths::Support(L"Settings\\store_policy.json"), live) && ParsePolicy(live, l, err) && l.version.rfind(s.version + "+", 0) == 0)
        return live;
    return shipped;
}

const Policy* LocalPolicy() {
    FZ_TRACE();
    if (!g_tried) {
        g_tried = true;
        std::string err;
        g_policyText = LocalPolicyText();
        auto p = std::make_unique<Policy>();
        if (!g_policyText.empty() && ParsePolicy(g_policyText, *p, err)) g_policies.push_back(std::move(p));
    }
    return g_policies.empty() ? nullptr : g_policies.back().get();
}

void ReloadLocalPolicy() {
    FZ_TRACE();
    g_tried = false;
    if (!g_policies.empty()) {
        // keep the old one alive; the new one goes on top
        std::string err;
        std::string text = LocalPolicyText();
        auto p = std::make_unique<Policy>();
        if (!text.empty() && ParsePolicy(text, *p, err)) { g_policies.push_back(std::move(p)); g_policyText = text; }
        g_tried = true;
    }
}

std::vector<std::string> ScanFile(const std::string& bytes) {
    FZ_TRACE();
    const Policy* p = LocalPolicy();
    if (!p) return {};
    ValidationResult v = ValidateUpload(Bytes(bytes.begin(), bytes.end()), *p);
    return Reasons(v.report);
}

std::vector<std::string> ScanCode(const std::string& code) {
    FZ_TRACE();
    const Policy* p = LocalPolicy();
    if (!p || code.empty()) return {};
    Report r;
    ScanLuaCode(code, p->code, r, "");
    return Reasons(r);
}

std::wstring WarningText(const std::vector<std::string>& reasons, const std::wstring& question) {
    FZ_TRACE();
    std::wstring t = L"The local check found " + std::to_wstring(reasons.size()) + (reasons.size() == 1 ? L" thing" : L" things") +
                     L" the store would refuse:\n\n";
    for (size_t i = 0; i < reasons.size() && i < 12; ++i) t += L"\u2022 " + Widen(reasons[i]) + L"\n";
    if (reasons.size() > 12) t += L"\u2022 \u2026and " + std::to_wstring(reasons.size() - 12) + L" more\n";
    t += L"\nThis is a convenience check on your PC, not a guarantee: the store checks every upload again.\n\n" + question;
    return t;
}

}  // namespace fz::upload
