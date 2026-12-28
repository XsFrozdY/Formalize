// Renders vector drawings to pixels only where Windows needs pixels: PNG files
// (--icons, --thumbnail), .ico files (file icons) and HICONs (window icons).
// The source is always vector (SVG icons or the design itself).
#pragma once
#include "Doc/Vec.h"
#include <d2d1_1.h>
#include <functional>
#include <string>
#include <vector>
#include <windows.h>

namespace fz::imageout {

using DrawFn = std::function<void(ID2D1RenderTarget*)>;

// Draws into a w x h premultiplied BGRA buffer.
bool Render(int w, int h, const DrawFn& draw, std::vector<BYTE>& bgra);
bool SavePng(const std::wstring& path, int w, int h, const DrawFn& draw);
// A picture file's pixels, premultiplied.
bool Decode(const std::string& file, int& w, int& h, std::vector<BYTE>& bgra);
bool EncodePng(int w, int h, const std::vector<BYTE>& bgra, std::vector<BYTE>& png);

// An SVG icon as a .ico file with 16-256 px images, or as an HICON.
bool SvgToIco(const std::string& icon, const std::wstring& path);
HICON SvgToHicon(const std::string& icon, int size);

} // namespace fz::imageout
