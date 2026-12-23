#include "Store/CodeLog.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cstdlib>

namespace fz::store::codelog {

std::vector<File> Files(const std::string& text) {
    FZ_TRACE();
    std::vector<File> out;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        if (text.compare(at, 6, "@file ") == 0) {
            if (!out.empty()) out.back().to = at;
            const std::vector<std::string> p = Split(text.substr(at + 6, end - at - 6), '|');
            File f;
            if (p.size() > 0) f.path = p[0];
            if (p.size() > 1) f.state = p[1];
            if (p.size() > 2) f.added = std::atoi(p[2].c_str());
            if (p.size() > 3) f.removed = std::atoi(p[3].c_str());
            f.from = std::min(end + 1, text.size());
            f.to = text.size();
            out.push_back(f);
        }
        at = end + 1;
    }
    return out;
}

std::vector<Row> Rows(const std::string& text, const File& f) {
    FZ_TRACE();
    std::vector<Row> out;
    int now = 1, was = 1;
    std::vector<std::wstring> fresh, old;
    auto flush = [&] {
        for (size_t i = 0; i < std::max(fresh.size(), old.size()); ++i) {
            Row r;
            r.kind = Row::Changed;
            if (i < fresh.size()) { r.text = fresh[i]; r.now = now++; }
            if (i < old.size()) { r.old = old[i]; r.was = was++; }
            out.push_back(std::move(r));
        }
        fresh.clear(); old.clear();
    };
    for (size_t at = f.from; at < f.to;) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos || end > f.to) end = f.to;
        if (end > at) {
            const char k = text[at];
            if (k == '@') {
                flush();
                const std::vector<std::string> p = Split(text.substr(at + 2, end - at - 2), '|');
                now = p.empty() ? now : std::atoi(p[0].c_str());
                was = p.size() < 2 ? was : std::atoi(p[1].c_str());
                Row r; r.kind = Row::Place; r.now = now; r.was = was;
                if (!out.empty()) out.push_back(r);
            } else {
                std::wstring s = Widen(text.substr(at + 1, end - at - 1));
                for (size_t t; (t = s.find(L'\t')) != std::wstring::npos;) s.replace(t, 1, L"    ");
                if (k == '>') { if (!old.empty()) flush(); fresh.push_back(std::move(s)); }
                else if (k == '<') old.push_back(std::move(s));
                else {
                    flush();
                    Row r;
                    if (k == '+') { r.kind = Row::New; r.now = now++; r.text = std::move(s); }
                    else if (k == '-') { r.kind = Row::Gone; r.was = was++; r.old = std::move(s); }
                    else { r.now = now++; r.was = was++; r.text = std::move(s); }
                    out.push_back(std::move(r));
                }
            }
        }
        at = end + 1;
    }
    flush();
    return out;
}

} // namespace fz::store::codelog
