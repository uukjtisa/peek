// Peek's own viewers: text and code, Markdown, pictures, video, sound, ebooks and comics. A tab keeps the file's real address; Peek answers for the file
// with a page of its own. That page reads the file through an address nobody can guess, made for this one visit, and every order it gives carries that name.
#pragma once
#include <memory>
#include <string>

class Window; struct Shared; struct Tab; struct Json; struct ICoreWebView2; struct ICoreWebView2WebResourceRequestedEventArgs;
using TabRef = std::shared_ptr<Tab>;
struct ViewDoc { std::wstring url, path, kind, key, from; bool served = false, dirty = false, plays = false; double at = 0; unsigned long long size = 0; };
class Viewer {
public:
    explicit Viewer(Shared& s) : s_(s) {}
    void starts(const TabRef& t, const std::wstring& url);          // a page is asked for: is it a file with a viewer?
    void arrived(const TabRef& t);                                  // it is there. A link that turned out to be a download never gets here, and the old page stays
    void fileAct(Window* w, const std::wstring& what, const std::wstring& path); static bool isFileAct(const std::wstring& what);
    bool serve(const TabRef& t, ICoreWebView2* v, ICoreWebView2WebResourceRequestedEventArgs* a, const std::wstring& url);
    bool heard(const TabRef& t, const std::wstring& json);          // true: it was for the viewer
    void tell(const TabRef& t, const std::wstring& what);           // {view: what}
    static bool editable(const std::wstring& url);                  // a web page on this PC: it shows as itself, and can be edited
    void edit(const TabRef& t);
private:
    Shared& s_; std::wstring from_; bool plays_ = false;
    void asked(const TabRef& t, const Json& m); void reply(const TabRef& t, const std::wstring& json); void save(const TabRef& t, const Json& m, bool as);
    std::wstring trackFile(const std::wstring& track) const; void findLyrics(const TabRef& t, const std::wstring& title, const std::wstring& artist, const std::wstring& album, const std::wstring& name, const std::wstring& by, int length); std::wstring wordsFile(const std::wstring& path, unsigned long long size) const; std::wstring words(const std::wstring& path, unsigned long long size) const; std::wstring beforeDir(const std::wstring& path) const; void keepBefore(const std::wstring& path); std::wstring draftFile(const std::wstring& path) const; std::wstring prefs() const; void pref(const std::wstring& k, const std::wstring& v);
    std::wstring config(const ViewDoc& d, const struct Look& k) const;
};
