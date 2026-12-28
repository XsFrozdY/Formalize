// Most of a picture rests from one to the next (backgrounds, frames, names). What rests is kept, drawn, in layers, and
// only what changes is drawn again. A piece may join a layer below something that changes when the two don't touch,
// so a page of 1,200 pieces needs a handful of layers. Preview (Ui/DesignLayers.cpp) and Live (Lua/LiveGame.cpp) use it.
#pragma once
#include "Render/Gfx.h"
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace fz {

class StillLayers {
public:
    struct Piece {
        uint64_t print = 0;     // a number for how it looks and where it is (Doc/Print.h); 0: it moves by itself
        Rect on;                // where it may draw, on the canvas
        bool rests = false;
    };
    ~StillLayers() { Clear(); }
    void Clear();
    // A new picture. view: a number for what all of it depends on (the view, the size); another one drops everything.
    void Begin(uint64_t view);
    // The next piece, from the lowest to the topmost. id: the same for the same piece in every picture; covers: where it
    // may draw (asked for only when it is needed).
    Piece See(uint64_t id, uint64_t print, const std::function<Rect()>& covers);
    // Draws them. draw(g, i, at): piece i with `at` as the transform; false: something of it was missing, so it isn't kept.
    // ground (or 0): a number for what lies below all of them, drawn by paintGround: the lowest layer is drawn on it, so its
    // colours aren't rounded once more.
    void Draw(Gfx& g, const Rect& part, const std::vector<Piece>& all, const D2D1_MATRIX_3X2_F& at,
              const std::function<bool(Gfx&, size_t, const D2D1_MATRIX_3X2_F&)>& draw, uint64_t ground = 0, const std::function<void(Gfx&)>& paintGround = nullptr);

private:
    struct Layer { ID2D1BitmapRenderTarget* rt = nullptr; ID2D1Bitmap* bmp = nullptr; unsigned long long used = 0; };
    struct Seen { uint64_t print = 0; int same = 0, changes = 0; Rect on; unsigned long long used = 0; };
    std::unordered_map<uint64_t, Layer> kept_;
    std::unordered_map<uint64_t, Seen> seen_;
    uint64_t view_ = 0;
    unsigned long long turn_ = 0;
};

} // namespace fz
