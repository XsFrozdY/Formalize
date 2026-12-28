// Pictures without Windows' imaging parts (WIC), which a 64-bit Windows XP doesn't have by itself.
#pragma once
#include <string>
#include <vector>
#include <wincodec.h>

namespace fz::old {

IWICBitmap* NewSheet(int w, int h);   // something to draw on: Lock, CopyPixels and GetSize work, the rest doesn't
// A PNG, JPEG, GIF or BMP as four bytes a pixel, colours times opacity (GDI+, which XP has).
bool ReadPicture(const std::string& file, int& w, int& h, std::vector<BYTE>& bgra);
bool WritePng(int w, int h, const std::vector<BYTE>& straightBgra, std::vector<BYTE>& png);

} // namespace fz::old
