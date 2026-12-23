// Small helpers shared by the command-line tools: UTF-8 arguments on Windows, last line of a log.
#pragma once

#include <string>
#include <vector>


namespace fz::upload {

#ifdef _WIN32
std::vector<std::string> WideArgs(int argc, wchar_t** argv);
#endif

// The last non-empty line of a text file ("" if none), read from its last 1 MiB.
std::string LastLine(const std::string& path);

}  // namespace fz::upload
