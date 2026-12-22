// Keeps Peek current: looks for a new release, downloads and checks it quietly, and swaps it in when Peek closes.
// Everything of the user's lives in the data folder, which an update never touches; the small files are copied first anyway.
#pragma once
#include "net/release.h"
#include <windows.h>
#include <string>

struct Shared;
struct UpdateNews { bool limited = false, manual = false, failed = false; Release found; std::wstring file, why; };   // file: a checked copy, ready to swap in
class Updater {
public:
    explicit Updater(Shared& s) : s_(s) {}
    void begin();                                      // at the start: copies the small files after a version change, and finds an update that waits
    void look(bool manual); void news(UpdateNews n);   // the answer, back on the main thread
    void tick();                                       // every few minutes: looks every six hours, and shows the card again when its rest is over
    void offer();                                      // the card, on whatever tab is in front
    void rest(int hours); void skip(); void restart(); void turn(bool on);
    bool automatic() const; bool ready() const { return !file_.empty(); }
    std::wstring json() const;                         // for the home screen and the About page
    bool swapIn(bool& again) const;                    // after everything is saved and closed. again: the user asked for a restart
private:
    Shared& s_; Release next_; std::wstring file_, skipped_, state_ = L"idle", why_; long long restUntil_ = 0, asked_ = 0, apiAfter_ = 0;   // asked_: when GitHub last answered, kept across restarts. apiAfter_: its API said "too many", so not before this
    ULONGLONG looked_ = 0; bool busy_ = false, shown_ = false, restart_ = false;
    std::wstring folder() const; void save() const;
};
