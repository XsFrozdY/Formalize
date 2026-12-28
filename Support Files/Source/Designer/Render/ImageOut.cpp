#include "Render/ImageOut.h"
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include "Render/Old/Pictures.h"
#include "Render/SvgIcon.h"
#include "Core/Paths.h"
#include <cstring>

namespace fz::imageout {

bool Render(int w, int h, const DrawFn& draw, std::vector<BYTE>& out) {
    FZ_TRACE();
    IWICBitmap* bmp = gfx::NewSheet(w, h);
    if (!bmp) return false;
    ID2D1RenderTarget* rt = nullptr;
    gfx::Factory()->CreateWicBitmapRenderTarget(bmp, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE), &rt);
    if (!rt) { bmp->Release(); return false; }
    rt->BeginDraw();
    rt->Clear(D2D1::ColorF(0, 0, 0, 0));
    draw(rt);
    HRESULT hr = rt->EndDraw();
    rt->Release();
    out.assign((size_t)w * h * 4, 0);
    if (SUCCEEDED(hr)) hr = bmp->CopyPixels(nullptr, w * 4, (UINT)out.size(), out.data());
    bmp->Release();
    return SUCCEEDED(hr);
}

bool EncodePng(int w, int h, const std::vector<BYTE>& bgra, std::vector<BYTE>& png) {
    FZ_TRACE();
    IWICImagingFactory* f = gfx::Wic();
    // PNG wants straight alpha: un-premultiply.
    std::vector<BYTE> straight = bgra;
    for (size_t i = 0; i + 3 < straight.size(); i += 4) {
        BYTE a = straight[i + 3];
        if (a && a < 255) for (int c = 0; c < 3; ++c) straight[i + c] = (BYTE)std::min(255, straight[i + c] * 255 / a);
    }
    if (!f) return old::WritePng(w, h, straight, png);
    IStream* st = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &st))) return false;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    bool ok = false;
    if (SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) && SUCCEEDED(enc->Initialize(st, WICBitmapEncoderNoCache)) &&
        SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr))) {
        frame->SetSize(w, h);
        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
        frame->SetPixelFormat(&fmt);
        if (SUCCEEDED(frame->WritePixels(h, w * 4, (UINT)straight.size(), straight.data())) && SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit())) {
            HGLOBAL mem = nullptr;
            if (SUCCEEDED(GetHGlobalFromStream(st, &mem))) {
                STATSTG ss{};
                st->Stat(&ss, STATFLAG_NONAME);
                void* p = GlobalLock(mem);
                if (p) { png.assign((BYTE*)p, (BYTE*)p + ss.cbSize.QuadPart); GlobalUnlock(mem); ok = true; }
            }
        }
    }
    SafeRelease(frame);
    SafeRelease(enc);
    st->Release();
    return ok;
}

bool Decode(const std::string& file, int& w, int& h, std::vector<BYTE>& bgra) {
    FZ_TRACE();
    IWICImagingFactory* f = gfx::Wic();
    if (!f) return old::ReadPicture(file, w, h, bgra);
    IWICStream* st = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* fr = nullptr;
    IWICFormatConverter* cv = nullptr;
    UINT x = 0, y = 0;
    bool ok = SUCCEEDED(f->CreateStream(&st)) && SUCCEEDED(st->InitializeFromMemory((BYTE*)const_cast<char*>(file.data()), (DWORD)file.size())) &&
        SUCCEEDED(f->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr)) &&
        SUCCEEDED(f->CreateFormatConverter(&cv)) &&
        SUCCEEDED(cv->Initialize(fr, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(cv->GetSize(&x, &y)) && x && y;
    if (ok) {
        w = (int)x; h = (int)y;
        bgra.resize((size_t)x * y * 4);
        ok = SUCCEEDED(cv->CopyPixels(nullptr, x * 4, (UINT)bgra.size(), bgra.data()));
    }
    SafeRelease(cv);
    SafeRelease(fr);
    SafeRelease(dec);
    SafeRelease(st);
    return ok;
}

bool SavePng(const std::wstring& path, int w, int h, const DrawFn& draw) {
    FZ_TRACE();
    std::vector<BYTE> px, png;
    if (!Render(w, h, draw, px) || !EncodePng(w, h, px, png)) return false;
    return paths::WriteFileAtomic(path, std::string((const char*)png.data(), png.size()));
}

bool SvgToIco(const std::string& icon, const std::wstring& path) {
    FZ_TRACE();
    const int sizes[] = { 16, 20, 24, 32, 40, 48, 64, 256 };
    std::vector<std::vector<BYTE>> pngs;
    for (int s : sizes) {
        std::vector<BYTE> px, png;
        if (!Render(s, s, [&](ID2D1RenderTarget* rt) { svg::Draw(rt, icon, { 0, 0, (double)s, (double)s }, 1.f); }, px)) return false;
        if (!EncodePng(s, s, px, png)) return false;
        pngs.push_back(std::move(png));
    }
    // ICONDIR + entries + PNG images (allowed for every size since Windows Vista).
    std::string out;
    auto u16 = [&](int v) { out.push_back((char)(v & 255)); out.push_back((char)((v >> 8) & 255)); };
    auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back((char)((v >> (8 * i)) & 255)); };
    u16(0); u16(1); u16((int)pngs.size());
    uint32_t offset = 6 + 16 * (uint32_t)pngs.size();
    for (size_t i = 0; i < pngs.size(); ++i) {
        int s = sizes[i];
        out.push_back((char)(s >= 256 ? 0 : s));
        out.push_back((char)(s >= 256 ? 0 : s));
        out.push_back(0); out.push_back(0);
        u16(1); u16(32);
        u32((uint32_t)pngs[i].size());
        u32(offset);
        offset += (uint32_t)pngs[i].size();
    }
    for (auto& p : pngs) out.append((const char*)p.data(), p.size());
    return paths::WriteFileAtomic(path, out);
}

HICON SvgToHicon(const std::string& icon, int size) {
    FZ_TRACE();
    std::vector<BYTE> px;
    if (!Render(size, size, [&](ID2D1RenderTarget* rt) { svg::Draw(rt, icon, { 0, 0, (double)size, (double)size }, 1.f); }, px)) return nullptr;
    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof bi; bi.bV5Width = size; bi.bV5Height = -size; bi.bV5Planes = 1; bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS; bi.bV5RedMask = 0x00FF0000; bi.bV5GreenMask = 0x0000FF00; bi.bV5BlueMask = 0x000000FF; bi.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(dc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    if (!color) return nullptr;
    memcpy(bits, px.data(), px.size());
    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    ICONINFO ii{ TRUE, 0, 0, mask, color };
    HICON h = CreateIconIndirect(&ii);
    DeleteObject(color);
    DeleteObject(mask);
    return h;
}

} // namespace fz::imageout
