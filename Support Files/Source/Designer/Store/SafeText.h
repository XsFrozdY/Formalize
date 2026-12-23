// The safe text renderer (checklist Part 6): store posts, descriptions and comments are plain
// text plus a small fixed set of formatting, never code. Nothing in the text can run, load,
// style or reach anything: no HTML, no scripts, no pictures, no colours, no WoW |c escapes
// (shown as typed). Links only to https addresses on GitHub, opened only after the user sees
// the full address.
//
//   # Heading   ## Heading   ### Heading
//   - item / * item          1. item
//   **bold**                 [text](https://github.com/...)
//   ---                      (a line)
#pragma once
#include "Doc/Color.h"
#include "Doc/Vec.h"
#include <string>
#include <vector>

namespace fz {
class Gfx;
}

namespace fz::store::safetext {

struct Span {
    std::wstring text;
    bool bold = false;
    std::string link;          // empty, or an allowed https address
};

enum class Kind { Para, H1, H2, H3, Bullet, Numbered, Rule };

struct Block {
    Kind kind = Kind::Para;
    int number = 0;            // Numbered
    std::vector<Span> spans;
};

// Never fails: anything it doesn't know stays plain text. Over 64 KB or 2000 blocks is cut.
std::vector<Block> Parse(const std::string& utf8);
// Only https on github.com, *.github.io, raw.githubusercontent.com, objects.githubusercontent.com.
bool AllowedLink(const std::string& url);
// The plain text again (for search and copy).
std::wstring PlainText(const std::vector<Block>& blocks);

struct LinkHit { Rect r; std::string url; };

// Draws blocks top-down into width w from (x, y); returns the height used. Links' rectangles
// are added to hits (for clicks). g may be null to only measure (then text widths are estimated
// from the font through DirectWrite all the same).
double Draw(Gfx* g, const std::vector<Block>& blocks, double x, double y, double w, Color text, Color link, std::vector<LinkHit>* hits);

// Opens a clicked link after asking (the full address is shown). Returns true if opened.
bool OpenLink(void* ownerHwnd, const std::string& url);

} // namespace fz::store::safetext
