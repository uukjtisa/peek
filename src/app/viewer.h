// Peek's own viewers: text and code, Markdown, pictures, video, sound, ebooks and comics. A tab keeps the file's real address; Peek answers for the file
// with a page of its own. That page reads the file through an address nobody can guess, made for this one visit, and every order it gives carries that name.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Window; struct Shared; struct Tab; struct Json; struct ICoreWebView2; struct ICoreWebView2WebResourceRequestedEventArgs;
using TabRef = std::shared_ptr<Tab>;
// What the drive knows about a file and its folder. Never asked on the window's own thread.
struct Look { bool ok = false; std::wstring at, kind, odd; unsigned long long size = 0; std::vector<std::wstring> near_, beside; std::vector<std::pair<std::wstring, int>> lists; };
// url: the address the engine has. real: the song the player went on to since, on the same page. folders: where the songs of the user's queue from elsewhere lie
struct ViewDoc { std::wstring url, path, dir, real, kind, key, from; std::vector<std::wstring> folders; bool served = false, dirty = false, plays = false, web = false; double at = 0; unsigned long long size = 0; std::function<void()> gone; ~ViewDoc() { if (gone) gone(); } };
class Viewer {
public:
    explicit Viewer(Shared& s) : s_(s) {}
    void starts(const TabRef& t, const std::wstring& url, bool again = false);   // a page is asked for: is it a file with a viewer? again: a reload, or Back and Forward
    std::wstring real(const TabRef& t, const std::wstring& url) const;   // the file a tab is at, when its player has gone on to another song
    void arrived(const TabRef& t);                                  // it is there. A link that turned out to be a download never gets here, and the old page stays
    void fileAct(Window* w, const std::wstring& what, const std::wstring& path); static bool isFileAct(const std::wstring& what);
    bool serve(const TabRef& t, ICoreWebView2* v, ICoreWebView2WebResourceRequestedEventArgs* a, const std::wstring& url);
    bool heard(const TabRef& t, const std::wstring& json);          // true: it was for the viewer
    void tell(const TabRef& t, const std::wstring& what);           // {view: what}
    static bool editable(const std::wstring& url);                  // a web page on this PC: it shows as itself, and can be edited
    void edit(const TabRef& t);
    void landed(const TabRef& t);                                   // a page is there: if it is a PDF from a website, the viewer takes it over
    bool library(const TabRef& t, ICoreWebView2WebResourceRequestedEventArgs* a, struct ICoreWebView2Environment* env, const std::wstring& name);   // from https://lib.peekfile/
    std::string printPage(const std::wstring& title) const; void pref(const std::wstring& k, const std::wstring& v);
private:
    Shared& s_; std::wstring from_; bool plays_ = false;
    void asked(const TabRef& t, const Json& m); void reply(const TabRef& t, const std::wstring& json); void save(const TabRef& t, const Json& m, bool as);
    std::wstring trackFile(const std::wstring& track) const; void findLyrics(const TabRef& t, const std::wstring& title, const std::wstring& artist, const std::wstring& album, const std::wstring& name, const std::wstring& by, int length, int n); std::wstring wordsFile(const std::wstring& path, unsigned long long size) const; std::wstring words(const std::wstring& path, unsigned long long size) const; std::wstring beforeDir(const std::wstring& path) const; void keepBefore(const std::wstring& path); std::wstring draftFile(const std::wstring& path) const; std::wstring prefs() const;
    std::wstring config(const ViewDoc& d, const Look& k) const;
    bool subsAsked(const TabRef& t, const std::wstring& what, const Json& m);   // viewer_subs.cpp
    bool web(const TabRef& t, const std::wstring& url); std::wstring webConfig(const ViewDoc& d, bool secret) const; std::wstring draftPdf(const std::wstring& path) const; bool pdfAsked(const TabRef& t, const std::wstring& what, const Json& m);   // viewer_pdf.cpp
    // viewer_songs.cpp
    bool songAsked(const TabRef& t, const std::wstring& what, const Json& m); void ahead(const TabRef& t, const Json& m); void moved(const TabRef& t, const Json& m); void facts(const TabRef& t, const Json& m); void tags(const TabRef& t, const Json& m, bool back); void lrc(const TabRef& t, const std::wstring& text); void listSave(const TabRef& t, const Json& m); void listOpen(const TabRef& t, const std::wstring& name);
    std::wstring factsFile(const std::wstring& path, unsigned long long size) const; std::wstring oldDetails(const std::wstring& path) const; std::wstring songExtras(const std::wstring& path, unsigned long long size, const Look& k) const; bool song(const TabRef& t, ICoreWebView2WebResourceRequestedEventArgs* a, const std::wstring& rest); static Look lookAround(const std::wstring& path, const std::wstring& kind); static void findLists(Look& k, const std::wstring& dir, const std::vector<std::wstring>& names); template <class F> void aside(const TabRef& t, F work);
};
