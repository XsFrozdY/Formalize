// The Store window: packages on their way up.
#include "Ui/StorePages/StorePages.h"
#include "Data/PresetCopies.h"

namespace fz {

void StorePanel::MakeStoreMade() {
    FZ_TRACE();
    auto picks = store::Picks();
    // every picked entry must be on this PC first
    for (auto& p : picks)
        if (!paths::Exists(paths::Support(L"Downloads\\" + Widen(p.entry) + L"\\design.fpf"))) {
            dialogs::Info(hwnd(), L"Store-Made Package", L"Download entry " + Widen(p.entry) + L" first: its Components are packed from your copy.");
            return;
        }
    std::wstring name = dialogs::AskText(hwnd(), L"Store-Made Package", L"Package name:", L"My Store-Made Package");
    if (name.empty()) return;
    std::string err;
    std::wstring dir = store::MakeStoreMadePackage(picks, name, err);
    if (dir.empty()) { dialogs::Info(hwnd(), L"Store-Made Package", Widen(err)); return; }
    store::SetPicks({});
    status_ = "Made " + Narrow(name) + " in Shared: Upload a package to put it in the store.";
    Invalidate();
}

// Addition.md: an upload only starts once every Widget (and a UI) holds its whole list.
bool StorePanel::UploadAllowed(const std::wstring& folder, std::wstring& why) {
    FZ_TRACE();
    if (store::IsStoreMadeFolder(folder)) return true;   // only store parts: the store checks they are
    std::string text, err;
    Json j;
    Document doc;
    if (!paths::ReadFile(paths::Join(folder, L"design.fpf"), text) || !Json::Parse(text, j) || !doc.FromJson(j, err)) {
        why = L"The package's design.fpf can't be read.";
        return false;
    }
    if (const std::string no = copies::Refusal(doc); !no.empty()) { why = L"The store doesn't take it: " + Widen(no) + L"."; return false; }
    rules::Result r = rules::Check(doc);
    if (r.Ok()) return true;
    why = L"A Widget or UI is only uploaded once its whole list is there:\n\n" + Widen(r.Text(20));
    return false;
}

void StorePanel::UploadPackage(const std::wstring& folder) {
    FZ_TRACE();
    if (std::wstring why; !UploadAllowed(folder, why)) {
        dialogs::Info(hwnd(), L"Upload", L"This can't be uploaded yet. " + why);
        status_ = "Upload stopped: see why in the message.";
        Invalidate();
        return;
    }
    std::string info;
    paths::ReadFile(paths::Join(folder, L"info.txt"), info);
    store::Meta m = store::FromInfo(info);
    store::OutboxItem o;
    o.packageFolder = Narrow(folder);
    // an entry of your own with the same name is updated; otherwise it's a new upload
    std::string me = store::SignedInAs();
    for (auto& e : index_)
        if (e.login == me && e.name == m.name) { o.kind = "update"; o.fields["entry"] = e.id; }
    if (o.kind.empty()) { o.kind = "upload"; o.fields["name"] = m.name.empty() ? Narrow(paths::FileName(folder)) : m.name; }
    QueueAndSend(this, o, "Upload sent.");
    Go(Page::MyStuff);
}

} // namespace fz
