// Selecting text with the mouse, in every window of Formalize: what a panel draws is remembered as pieces of
// text; dragging over them marks from here to there, Ctrl+C copies, a double-click takes a word, and the right
// button offers the rest. Panel does the calling; a panel whose dragging means something else switches it off.
#pragma once
#include "Render/Gfx.h"
#include <string>
#include <vector>
#include <windows.h>

namespace fz {

class TextSelect {
public:
    std::vector<TextRun> runs;                      // as painted last, in the order they were painted
    bool Down(Vec2 p, bool anywhere);               // the button went down; anywhere: also beside the text (nothing clickable there)
    bool Move(Vec2 p);                              // true: text is being marked
    bool Up();                                      // true: it was, so this was no click
    bool Word(Vec2 p);                              // marks the word at p
    void All();                                     // everything in the part of the window that was clicked last (or the one with the most text)
    void Clear() { from_ = to_ = {}; armed_ = marking_ = false; }
    bool Any() const { return from_.run >= 0 && (from_.run != to_.run || from_.at != to_.at); }
    bool Marking() const { return marking_; }
    bool Over(Vec2 p) const { return At(p) >= 0; }
    std::wstring Text() const;                      // what is marked
    std::wstring Piece(Vec2 p) const;               // the whole paragraph at p
    void Paint(Gfx& g);                             // the marks, over what was painted; forgets them when the text is no longer there
private:
    struct Spot { int run = -1; int at = 0; };
    Spot from_, to_;
    std::wstring fromText_, toText_;
    bool Find(Spot& s, const std::wstring& text, double left) const;   // where that piece is now
    double fromLeft_ = 0, toLeft_ = 0;
    Vec2 down_{};
    bool armed_ = false, marking_ = false;
    int At(Vec2 p) const;                           // the piece at p, -1: none
    Spot Near(Vec2 p, int like) const;              // the place in the text closest to p, among the pieces that belong with `like`
    bool Together(int a, int b) const;              // the same part of the window (and the same side of the code)
    bool Range(int i, int& a, int& b) const;        // which letters of piece i are marked
    void Set(Spot from, Spot to);
};

bool CopyText(HWND owner, const std::wstring& text);   // onto the clipboard

} // namespace fz
