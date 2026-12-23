// Package folder -> stored zip (see Package.h).
#include "Store/Package.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/UploadRules.h"
#include "Upload/zip.h"
#include <filesystem>

namespace fz::store {

upload::Bytes ZipPackage(const std::wstring& dir) {
    FZ_TRACE();
    std::vector<std::pair<std::string, upload::Bytes>> files;
    auto add = [&](const std::wstring& name) {
        std::string b;
        if (!paths::ReadFile(paths::Join(dir, name), b)) return false;
        // Addition.md: Action Text wording and status icons are supplied by the Designer, never uploaded
        if (EndsWith(ToLower(Narrow(name)), ".fpf")) rules::StripFile(b);
        files.push_back({ Narrow(name), upload::Bytes(b.begin(), b.end()) });
        return true;
    };
    if (!add(L"design.fpf")) return {};
    add(L"thumbnail.png");
    add(L"info.txt");
    int extra = 0, plugins = 0;
    std::error_code ec;
    for (auto& e : std::filesystem::directory_iterator(dir, ec)) {
        std::wstring n = e.path().filename().wstring();
        const std::string ext = ToLower(Narrow(e.path().extension().wstring()));
        if (!e.is_regular_file() || n == L"design.fpf") continue;
        if (ext == ".fpf") { if (++extra <= 8) add(n); }
        // plugins: addon (.fapi, Lua: scanned like Custom Code) and native (.fdpi / .fbpi: never
        // approved automatically, the store quarantines them for review)
        else if (ext == ".fapi" || ext == ".fdpi" || ext == ".fbpi") { if (++plugins <= 4) add(n); }
    }
    return upload::WriteStoredZip(files);
}

} // namespace fz::store
