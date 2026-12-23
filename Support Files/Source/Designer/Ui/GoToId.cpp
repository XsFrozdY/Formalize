#include "Ui/GoToId.h"
#include "Core/Trace.h"
#include "App.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Dialogs.h"
#include <cctype>
#include <sstream>

namespace fz::gotoid {

namespace {

std::string Trim(const std::string& s) {
    FZ_TRACE();
    size_t a = s.find_first_not_of(" \t\r\n()[]"), b = s.find_last_not_of(" \t\r\n()[]");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

std::string PathOf(const Node* n) {
    FZ_TRACE();
    std::string p;
    for (const Node* x = n; x; x = x->parent) p = x->name + (p.empty() ? "" : " > " + p);
    return p;
}

// Support Files\Addon\Formalize_Addon\FnIds.lua lines look like
//   ["Bindings.lua"] = { 799, 823, "iJKVhRAC", "B.Update", ... },
bool AddonFunction(const std::string& id, std::wstring& out) {
    FZ_TRACE();
    std::string text;
    if (!paths::ReadFile(paths::Support(L"Addon\\Formalize_Addon\\FnIds.lua"), text)) return false;
    std::istringstream in(text);
    std::string line, quoted = "\"" + id + "\"";
    while (std::getline(in, line)) {
        size_t at = line.find(quoted);
        if (at == std::string::npos) continue;
        size_t f1 = line.find("[\""), f2 = line.find("\"]");
        if (f1 == std::string::npos || f2 == std::string::npos) continue;
        std::string file = line.substr(f1 + 2, f2 - f1 - 2);
        // the two numbers just before the ID: first and last line
        std::string before = line.substr(0, at);
        std::vector<int> nums;
        for (size_t i = 0; i < before.size();) {
            if (std::isdigit((unsigned char)before[i])) {
                size_t j = i;
                while (j < before.size() && std::isdigit((unsigned char)before[j])) ++j;
                nums.push_back(std::stoi(before.substr(i, j - i)));
                i = j;
            } else ++i;
        }
        size_t n1 = line.find('"', at + quoted.size()), n2 = n1 == std::string::npos ? n1 : line.find('"', n1 + 1);
        std::string name = n2 == std::string::npos ? "?" : line.substr(n1 + 1, n2 - n1 - 1);
        out = L"Addon function " + Widen(name) + L"\nSupport Files\\Source\\Addon\\Formalize_Addon\\" + Widen(file);
        if (nums.size() >= 2)
            out += L", lines " + std::to_wstring(nums[nums.size() - 2]) + L" to " + std::to_wstring(nums.back());
        return true;
    }
    return false;
}

} // namespace

std::wstring Describe(const std::string& input, Node*& element) {
    FZ_TRACE();
    element = nullptr;
    std::string s = Trim(input);
    int part = 0;
    if (s.size() > 2 && std::isdigit((unsigned char)s[0]) && s[1] == '-') { part = s[0] - '0'; s = s.substr(2); }
    if (s.size() != 8) return L"An ID has 8 characters (letters and digits), for example k3Hq9ZpA or 1-M8h54H5k.";
    if (part == 0) {
        if (Node* n = app().doc.Find(s)) {
            element = n;
            return L"Design element: " + Widen(PathOf(n)) + L" (" + Widen(s) + L")";
        }
    }
    if (part == 0 || part == 1) {
        TraceFrame f{};
        if (trace::Lookup(s, f))
            return L"Designer function " + Widen(f.fn) + L"\nSupport Files\\Source\\Designer\\" + Widen(f.file) + L", line " + std::to_wstring(f.line);
    }
    if (part == 0 || part == 3) {
        std::wstring out;
        if (AddonFunction(s, out)) return out;
    }
    if (part == 2) return L"Part 2 is the Bridge, which Formalize doesn't have.";
    return L"Nothing has the ID " + Widen(s) + L" (no design element here, and no " +
           (part == 1 ? L"Designer" : part == 3 ? L"addon" : L"Designer or addon") + L" function).";
}

void Run(HWND owner) {
    FZ_TRACE();
    std::wstring in = dialogs::AskText(owner, L"Go to ID",
        L"A design element's ID, or a report code such as 1-M8h54H5k (Designer) or 3-8G5hA73f (addon):", L"");
    if (in.empty()) return;
    Node* n = nullptr;
    std::wstring what = Describe(Narrow(in), n);
    App& a = app();
    if (n) {
        a.Select(n);
        if (a.canvas) a.canvas->CenterOn(a.canvas->NodeBounds(n));
        a.SetStatus(what);
        return;
    }
    dialogs::Info(owner, L"Go to ID", what);
}

} // namespace fz::gotoid
