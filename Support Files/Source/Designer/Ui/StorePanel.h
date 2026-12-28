// The Formalize Designer User Content Store (checklist Part 6, 1.12): its own window, built
// from the same panel and controls as the rest of the Designer, loaded on demand from the store
// repository. Home (News, Guide, Wiki, Change Log), Generated (browse entries), Users, an entry's
// page, My Stuff (downloads and uploads) and signing in with GitHub.
#pragma once
#include "Ui/ClockFace.h"
#include "Store/Client.h"
#include "Store/Pages.h"
#include "Store/CodeLog.h"
#include "Store/SafeText.h"
#include "Store/Badge.h"
#include "Ui/AutoScroll.h"
#include "Ui/Panel.h"
#include <map>
#include <memory>
#include <mutex>

struct ID2D1Bitmap;

namespace fz {

class StorePanel : public Panel {
    friend struct SelfTestAccess;
public:
    StorePanel();
    ~StorePanel() override;
    void Open(HWND owner);            // shows the window (made on first use) and loads the store
    void Reload();
    enum class Page { Home, Generated, Users, User, Entry, MyStuff, Account, Builder };
    void Go(Page p);
    Page Current() const { return page_; }

    // Back and forward through what was open (Mouse Button 4 and 5, Alt+Left and Alt+Right). Every place is
    // remembered as it is drawn, so whatever leads somewhere can be walked back.
    struct Where { Page page = Page::Generated; std::string entry, user, tree, part, post, tab; double scroll = 0; bool Same(const Where& o) const; };
    bool Step(int by);                // -1 back, 1 forward; false when there is nothing there
    Where Here() const;
    std::vector<Where> trail_;
    int at_ = -1;
    // The red stars: how many there are, and taking them all off (Home).
    int Stars() const;
    void ClearStars();
    void Scroll(double by);
    AutoScroll wheel_;                // Mouse 3

    // state the pages draw (also read by the self-test)
    std::vector<store::Entry> index_;
    std::vector<store::pages::Post> posts_;
    std::string section_ = "All", sort_ = "Recent", status_;
    std::wstring search_, userSearch_;
    std::string userSection_ = "All", userSort_ = "A-Z";
    std::string entryId_, user_, tree_ = "News", part_ = "Designer", postId_;
    std::vector<store::safetext::Block> postBlocks_;      // the open post's words
    struct Piece { std::vector<store::safetext::Block> words; std::string picture; std::wstring caption; };
    std::vector<Piece> postPieces_;                       // and its words and pictures in their order
    std::string codeText_, codeSay_;                      // what the update changed (Store/CodeLog.h)
    std::vector<store::codelog::File> codeFiles_;
    std::vector<store::codelog::Row> codeRows_;
    bool codeOpen_ = false;
    int codeFile_ = -1;
    void OpenCode();
    void OpenCodeFile(int i);
    void ClosePost();
    std::vector<std::string> likedBy_, dislikedBy_, pardoned_;   // pardoned_: who was reported here, and pardoned
    struct Comment { std::string login, time; std::vector<store::safetext::Block> text; int number = 0; std::vector<std::string> up, down; };
    std::vector<Comment> comments_;
    std::vector<store::safetext::Block> description_;
    bool reported_ = false;
    std::map<std::string, bool> ticked_;                  // My Stuff row ticks
    struct Prog { double pct = 0, speed = 0; std::wstring status; bool busy = false, failed = false; };
    std::map<std::string, Prog> progress_;
    std::map<std::string, std::shared_ptr<std::pair<double, double>>> live_;   // % and bytes/s, written by the download
    Prog Live(const std::string& id);
    // account pages
    std::string accountTab_ = "About";
    Json me_ = Json::Object(), bans_ = Json::Object(), other_ = Json::Object();   // my users file, public bans, the shown user's file
    std::vector<std::string> myBannedEntries_, verified_;   // verified_: the logins with the badge
    Json badges_ = Json::Object();                        // store/verified.json, for the badge's page
    bool Verified(const std::string& login) const;
    std::wstring Barred(const std::string& kind, const std::map<std::string, std::string>& fields) const;   // why the store would say no, or ""
    double Mark(Gfx& g, const std::string& login, double x, double middle, double size);   // the badge beside a name, when they have it
    void ReadPost(const store::pages::Post& p);         // to its end
    Json renames_ = Json::Object();                       // the Formalize Manager's name changes
    std::map<std::string, std::wstring> renameDraft_;
    void SendRename(const std::string& entry, const std::wstring& name);
    std::map<std::string, std::wstring> profileDraft_;
    void LoadAccount();
    void Visited(const std::vector<std::string>& posts, const std::string& day);   // for the store: News opened, a day here
    void SendWaiting(bool visitsNow);      // what waits in the outbox, in the background; also on a timer
    bool sending_ = false;
    static constexpr UINT_PTR kSendTimer = 0x5E4D, kClockTimer = 0x5E4E;
    ClockFace clock_;
    void Appeal(const std::string& entry, const std::wstring& text);
    void SaveProfile();
    static int Seen(const std::string& list);
    static void SetSeen(const std::string& list, int n);
    store::DeviceCode login_;
    bool loggingIn_ = false;
    std::wstring loginStatus_;

    // actions (buttons call these; the self-test too)
    void OpenEntry(const std::string& id);
    void OpenUser(const std::string& login);
    // Messages, reports and requests. All of them are public files of the store; every box that asks for
    // words says so first.
    std::wstring AskPublic(const std::wstring& title, const std::wstring& prompt);
    void Write(const std::string& entry, const std::string& login, const char* type, int answers = 0);
    void Flag(const std::string& entry, const char* what, const std::string& number, const std::wstring& reason);   // a comment, a message, a user
    void Install(const std::string& id);
    void UpdateItems(bool all);
    void DeleteItems(bool all);
    void Like() { Vote(true); }
    void Vote(bool up, int comment = 0);                        // the open entry, or one of its comments
    void ReportEntry(const std::wstring& reason, bool bug);
    void AddComment(const std::wstring& text);
    void DeleteOwn();
    void UploadPackage(const std::wstring& folder);
    bool UploadAllowed(const std::wstring& folder, std::wstring& why);
    void MakeStoreMade();
    void ChoosePart(const std::string& slot, const Rect& at);   // the UI builder: a menu of what the store has for this line
    void AddToBuilder(const store::Entry& e, const std::string& part, const std::string& name, const std::string& type, bool component);   // or takes it off
    void FinishBuild(bool share);                               // makes the UI: opens it, or sends it to the store
    void StartSignIn();
    void OpenPost(const std::string& id);

protected:
    void Paint(Gfx& g, const Rect& content) override;
    void MouseWheel(Vec2, int delta, int mods) override;
    LRESULT Message(UINT, WPARAM, LPARAM, bool& handled) override;

private:
    Page page_ = Page::Generated;
    double scroll_ = 0, contentH_ = 0;
    double wantScroll_ = -1;                                    // where a place walked back to was left
    void LoadEntry(const std::string& id);

    void Remember();
    HWND owner_ = nullptr;
    std::vector<store::safetext::LinkHit> links_;
    // previews: PNG bytes by entry id, and their bitmaps for the current render target
    std::mutex imgLock_;
    std::map<std::string, std::string> png_;
    std::map<std::string, ID2D1Bitmap*> bmp_;
    void* bmpTarget_ = nullptr;
    ID2D1Bitmap* Preview(Gfx& g, const std::string& id);
    void FetchPreview(const store::Entry& e);
    const store::Entry* Find(const std::string& id) const;

    void PaintTop(Gfx& g, const Rect& r);
    void PaintHome(Gfx& g, Rect r);
    double PaintPosts(Gfx& g, const Rect& r);                   // Ui/StorePages/Posts.cpp
    double PaintPost(Gfx& g, const Rect& r, const store::pages::Post& p);
    double PaintCode(Gfx& g, const Rect& r);
    void WantPicture(const store::pages::Post& p, const std::string& file);
    double Picture(Gfx& g, const store::pages::Post& p, const std::string& file, const Rect& box, bool fill);
    Rect body_;                                                 // what shows of the page
    void PaintGenerated(Gfx& g, Rect r);
    void PaintUsers(Gfx& g, Rect r);
    void PaintUser(Gfx& g, Rect r);
    double PaintBadge(Gfx& g, const Rect& r);                   // the Verified badge's page (Ui/StorePages/Badge.cpp)
    void MessageButtons(Gfx& g, const Rect& r, const Json& m, bool inbox);
    void PaintEntry(Gfx& g, Rect r);
    void PaintMyStuff(Gfx& g, Rect r);
    void PaintAccount(Gfx& g, Rect r);
    double PaintAbout(Gfx& g, Rect r, const Json& user, const std::string& login);
    void PaintLogin(Gfx& g, const Rect& r);
    void PaintBuilder(Gfx& g, Rect r);                          // Ui/StoreBuilder.cpp
    std::wstring buildName_ = L"My UI";
    void Card(Gfx& g, const Rect& r, const store::Entry& e, int number);
    void Bar(Gfx& g, const Rect& r, const Prog& p, bool upload);
};

StorePanel& Store();   // the one store window

} // namespace fz
