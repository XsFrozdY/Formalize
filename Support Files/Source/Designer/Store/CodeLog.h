// What an update changed in the code: the file behind a post's "Code" button (posts/code/<update>.txt).
//   @file <folder/name>|new or changed or gone|<lines added>|<lines taken out>
//   @@ <first line shown, new>|<old>            a place in the file
//   +text   a line that wasn't there before      >text  a changed line as it is now, <text  as it was
//   -text   a line that was taken out              text  (one space first) a line round it, unchanged
#pragma once
#include <string>
#include <vector>

namespace fz::store::codelog {

struct Row {
    enum Kind { Same, New, Changed, Gone, Place } kind = Same;
    int now = 0, was = 0;            // line numbers, 0: none on that side
    std::wstring text, old;          // Changed: the new and the old line (one may be empty)
};
struct File {
    std::string path, state;         // "Designer/Ui/Canvas.cpp"; new, changed, gone
    int added = 0, removed = 0;
    size_t from = 0, to = 0;         // its part of the text
};

std::vector<File> Files(const std::string& text);
std::vector<Row> Rows(const std::string& text, const File& f);   // changed lines stand side by side

} // namespace fz::store::codelog
