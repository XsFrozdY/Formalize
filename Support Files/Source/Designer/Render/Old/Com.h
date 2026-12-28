// The small part of COM that our own drawing objects need: counting who holds them.
#pragma once
#include <windows.h>

namespace fz::old {

template <class I> class Com : public I {
public:
    virtual ~Com() = default;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (iid != __uuidof(IUnknown)) {   // (nobody asks one of ours for another side of it)
            *out = nullptr; return E_NOINTERFACE; }
        *out = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return (ULONG)InterlockedIncrement(&held_); }
    ULONG STDMETHODCALLTYPE Release() override { const LONG n = InterlockedDecrement(&held_); if (!n) delete this; return (ULONG)n; }
private:
    LONG held_ = 1;
};

} // namespace fz::old
