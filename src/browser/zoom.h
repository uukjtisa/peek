// How big a site is shown, remembered for each site the way Chrome does. Plain rules, so they are tested; app/zoom does the rest.
#pragma once
#include <map>
#include <string>

struct Zooms {
    std::map<std::wstring, double> sites;                            // only those that aren't at 100%
    double of(const std::wstring& url) const; bool set(const std::wstring& url, double z);   // set: true when something changed
    void read(const std::wstring& text); std::wstring text() const;
};
std::wstring zoomKey(const std::wstring& url);                       // a site, one file, or one of Peek's pages. Empty: nothing to remember it by
double zoomStep(double now, int way);                                // the next of Chrome's steps up (1) or down (-1)
std::wstring zoomText(double z);                                     // 110%
