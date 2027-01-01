// The graphics card, whoever made it (Direct3D 11): one device for the panels' pictures and for the Effects, so a picture
// made on the card is shown from there and never travels back and forth. Without one (an old card or driver, an old
// Windows, FZ_NO_CARD=1) everything is drawn as before: Direct2D by itself, the Effects by the processor.
#pragma once
#include <d2d1_1.h>
#include <d3d11.h>
#include <string>

namespace fz::card {

bool On();                       // there is one that can do all of it; asked again after it was lost
unsigned Turn();                 // another number once the card was lost: everything made before is worthless
void Lost();                     // a driver was updated, a card was taken out, it stopped answering
std::wstring Name();             // its name, for the reports
ID3D11Device* Device();
ID3D11DeviceContext* Context();
void End();

// A window's own picture on the card. rt: what is drawn on (the caller's until Resize or the end of it).
class Window {
public:
    static Window* Make(HWND hwnd, float dpi);   // none: draw the old way
    ~Window();
    ID2D1RenderTarget* Target() const { return rt_; }
    bool Resize(UINT w, UINT h, float dpi);      // everything made for the target has to be let go before
    bool Show(bool paced);                       // false: the card is lost
private:
    Window() = default;
    bool Open(float dpi);
    HWND hwnd_ = nullptr;
    IDXGISwapChain* chain_ = nullptr;
    ID2D1RenderTarget* rt_ = nullptr;
};

} // namespace fz::card
