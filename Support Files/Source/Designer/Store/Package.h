// A shared package folder (design.fpf, thumbnail.png, info.txt, up to 8 more .fpf) as the
// stored zip the store receives and checks (Part 6, 1.12).
#pragma once
#include "Upload/common.h"
#include <string>

namespace fz::store {

// Empty when design.fpf is missing.
upload::Bytes ZipPackage(const std::wstring& dir);

} // namespace fz::store
