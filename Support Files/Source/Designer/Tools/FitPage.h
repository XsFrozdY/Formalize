// Another aspect ratio: the UI moves and changes size with the page, in every one of its layouts. What sits at an
// edge stays at it, what belongs together stays together, what spans the page gets wider or narrower with it, and
// on a page too narrow for it everything gets smaller. Going back brings back exactly what was there before,
// except for what was moved by hand in between.
#pragma once
#include "Doc/Document.h"

namespace fz::fitpage {

// The page is `was` wide before (doc.screen has its new size already). Returns how many Widgets changed.
int To(Document& doc, double was);

} // namespace fz::fitpage
