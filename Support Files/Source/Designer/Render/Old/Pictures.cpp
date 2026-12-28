#include "Render/Old/Pictures.h"
#include "Core/Trace.h"
#include "Render/Old/Com.h"
#include "miniz.h"
#include <cstring>

#pragma clang diagnostic ignored "-Wmicrosoft-exception-spec"
#pragma clang diagnostic ignored "-Winconsistent-missing-override"

namespace fz::old {

namespace {
class Sheet final : public Com<IWICBitmap> {
public:
    int w = 0, h = 0;
    std::vector<BYTE> px;
    HRESULT STDMETHODCALLTYPE GetSize(UINT* x, UINT* y) override { *x = (UINT)w; *y = (UINT)h; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPixelFormat(WICPixelFormatGUID* f) override { *f = GUID_WICPixelFormat32bppPBGRA; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetResolution(double* x, double* y) override { *x = *y = 96; return S_OK; }
    HRESULT STDMETHODCALLTYPE CopyPalette(IWICPalette*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CopyPixels(const WICRect* r, UINT stride, UINT size, BYTE* to) override {
        const WICRect a = r ? *r : WICRect{ 0, 0, w, h };
        if (a.X < 0 || a.Y < 0 || a.X + a.Width > w || a.Y + a.Height > h || (size_t)stride * (size_t)a.Height > size) return E_INVALIDARG;
        for (int y = 0; y < a.Height; ++y) std::memcpy(to + (size_t)stride * (size_t)y, At(a.X, a.Y + y), (size_t)a.Width * 4);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Lock(const WICRect* r, DWORD, IWICBitmapLock** out) override;
    HRESULT STDMETHODCALLTYPE SetPalette(IWICPalette*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetResolution(double, double) override { return S_OK; }
    BYTE* At(int x, int y) { return &px[((size_t)y * (size_t)w + (size_t)x) * 4]; }
};
class Held final : public Com<IWICBitmapLock> {
public:
    Held(Sheet* s, const WICRect& r) : s_(s), r_(r) { s_->AddRef(); }
    ~Held() override { s_->Release(); }
    HRESULT STDMETHODCALLTYPE GetSize(UINT* x, UINT* y) override { *x = (UINT)r_.Width; *y = (UINT)r_.Height; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetStride(UINT* n) override { *n = (UINT)s_->w * 4; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetDataPointer(UINT* size, BYTE** p) override { *p = s_->At(r_.X, r_.Y); *size = (UINT)(s_->px.data() + s_->px.size() - *p); return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPixelFormat(WICPixelFormatGUID* f) override { return s_->GetPixelFormat(f); }
private:
    Sheet* s_;
    WICRect r_;
};
HRESULT Sheet::Lock(const WICRect* r, DWORD, IWICBitmapLock** out) {
    const WICRect a = r ? *r : WICRect{ 0, 0, w, h };
    if (a.X < 0 || a.Y < 0 || a.Width <= 0 || a.Height <= 0 || a.X + a.Width > w || a.Y + a.Height > h) return E_INVALIDARG;
    *out = new Held(this, a);
    return S_OK;
}

struct Start { UINT32 version; void* debug; BOOL noThread, noCodecs; };
struct Data { UINT w, h; INT stride, format; void* scan; UINT_PTR reserved; };
struct Plus {   // GDI+, asked for by name
    int(WINAPI* start)(ULONG_PTR*, const Start*, void*) = nullptr;
    int(WINAPI* open)(IStream*, void**) = nullptr;
    int(WINAPI* close)(void*) = nullptr;
    int(WINAPI* width)(void*, UINT*) = nullptr;
    int(WINAPI* height)(void*, UINT*) = nullptr;
    int(WINAPI* lock)(void*, const RECT*, UINT, INT, Data*) = nullptr;
    int(WINAPI* unlock)(void*, Data*) = nullptr;
    bool good = false;
    Plus() {
        const HMODULE m = LoadLibraryW(L"gdiplus.dll");
        if (!m) return;
        const auto get = [m](auto& f, const char* name) { f = (std::remove_reference_t<decltype(f)>)(void*)GetProcAddress(m, name); return f != nullptr; };
        if (!get(start, "GdiplusStartup") || !get(open, "GdipCreateBitmapFromStream") || !get(close, "GdipDisposeImage") || !get(width, "GdipGetImageWidth")
            || !get(height, "GdipGetImageHeight") || !get(lock, "GdipBitmapLockBits") || !get(unlock, "GdipBitmapUnlockBits")) return;
        ULONG_PTR token = 0;
        const Start s{ 1, nullptr, FALSE, FALSE };
        good = start(&token, &s, nullptr) == 0;
    }
};
} // namespace

IWICBitmap* NewSheet(int w, int h) {
    FZ_TRACE();
    if (w <= 0 || h <= 0) return nullptr;
    auto* s = new Sheet;
    s->w = w; s->h = h;
    s->px.assign((size_t)w * (size_t)h * 4, 0);
    return s;
}

bool ReadPicture(const std::string& file, int& w, int& h, std::vector<BYTE>& bgra) {
    FZ_TRACE();
    static const Plus plus;
    if (!plus.good || file.empty()) return false;
    IStream* st = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &st))) return false;
    st->Write(file.data(), (ULONG)file.size(), nullptr);
    st->Seek({}, STREAM_SEEK_SET, nullptr);
    void* image = nullptr;
    bool ok = false;
    if (plus.open(st, &image) == 0 && image) {
        UINT x = 0, y = 0;
        plus.width(image, &x);
        plus.height(image, &y);
        const RECT all{ 0, 0, (LONG)x, (LONG)y };   // (GDI+ means x, y, width, height)
        Data d{};
        constexpr INT kPremultiplied = 0x000E200B;
        if (x && y && x < 20000 && y < 20000 && plus.lock(image, &all, 1, kPremultiplied, &d) == 0) {
            w = (int)x; h = (int)y;
            bgra.resize((size_t)x * y * 4);
            for (UINT k = 0; k < y; ++k) std::memcpy(&bgra[(size_t)k * x * 4], (const BYTE*)d.scan + (ptrdiff_t)d.stride * (ptrdiff_t)k, (size_t)x * 4);
            plus.unlock(image, &d);
            ok = true;
        }
        plus.close(image);
    }
    st->Release();
    return ok;
}

bool WritePng(int w, int h, const std::vector<BYTE>& straight, std::vector<BYTE>& png) {
    FZ_TRACE();
    std::vector<BYTE> rgba = straight;
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) std::swap(rgba[i], rgba[i + 2]);
    size_t n = 0;
    void* p = tdefl_write_image_to_png_file_in_memory_ex(rgba.data(), w, h, 4, &n, 6, MZ_FALSE);
    if (!p) return false;
    png.assign((BYTE*)p, (BYTE*)p + n);
    mz_free(p);
    return true;
}

} // namespace fz::old
