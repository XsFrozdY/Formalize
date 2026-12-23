// Default Support files built into the program (checklist 0.4): icons and data
// catalogues. Any that are missing at start are written back; files the user
// changed are never overwritten.
#pragma once
#include <cstddef>

namespace fz::defaults {

struct File { const wchar_t* path; const unsigned char* data; size_t size; };
extern const File kFiles[];
extern const size_t kFileCount;

int Restore();   // returns how many files were put back

} // namespace fz::defaults
