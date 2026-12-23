// Getting one file from the store on GitHub: a small script (Support Files\Data\get_file.bat) runs in the
// background, without a window, and fetches just the file that was asked for. Nothing else of the store
// is downloaded. When the script can't run on a PC, the Designer fetches the file itself.
#pragma once
#include "Core/Net.h"
#include <atomic>
#include <functional>
#include <string>

namespace fz::store {

// url: a store file's address (plain letters only, else it is refused). size: what the store says it is,
// for the progress. The file's bytes end up in data.
bool GetFile(const std::string& url, long long size, long long most, std::string& data, std::string& error,
             const std::function<void(const net::Progress&)>& progress = {}, std::atomic<bool>* cancel = nullptr);
bool PlainUrl(const std::string& url);
const std::string& LastWay();   // "script" or "designer": how the last file came (for the self-test and reports)

} // namespace fz::store
