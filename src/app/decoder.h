// Videos and songs the page engine can't play by itself (HEVC, AVI, WMV, AC-3 and so on). The part "media" is a small program that reads them and hands over
// what every engine plays; the player asks for it piece by piece. It only ever reads the one file the player is showing.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

struct Shared; struct Tab; struct Json; struct ICoreWebView2WebResourceRequestedEventArgs;
class Decoder {
public:
    explicit Decoder(Shared& s) : s_(s) {} ~Decoder();
    bool asked(const std::shared_ptr<Tab>& t, const std::wstring& what, const Json& m);   // from the player: is it here, get it, what is in this file
    bool serve(const std::shared_ptr<Tab>& t, ICoreWebView2WebResourceRequestedEventArgs* a, const std::wstring& rest);   // https://lib.peekfile/media/<visit>/...
    void stop(const std::wstring& visit);                                                  // the page is gone
    struct Run;
private:
    Shared& s_; std::map<std::wstring, std::map<std::wstring, std::shared_ptr<Run>>> runs_; std::wstring tool();
};
