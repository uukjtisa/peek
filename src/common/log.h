// The session log: what Peek did, one file per run, for finding out why something failed.
// Never logged: typed text, page titles or contents, cookies, and the part of an address after "?" or "#",
// which is where sites put login codes. Addresses go through logUrl so a shared report can hide them.
#pragma once
#include <string>
#include <vector>

enum class Level { Info, Warn, Fail };
void logStart(const std::wstring& folder);                // opens this run's file and drops old ones
void logLine(Level level, const char* area, const std::wstring& text);
inline void note(const char* area, const std::wstring& text) { logLine(Level::Info, area, text); }
// What happened before this run had a log, and when its last window was closed: written down once the log is open.
inline struct Early { int came = 0, waited = 0; unsigned long long closing = 0; } early;
void step(const char* name); std::wstring steps();                        // the start, piece by piece: how long since the one before. Main thread only
int sinceLaunch();                                        // ms since this process was made
std::wstring logFolder();
std::wstring logName();                                   // this run's file name
std::vector<std::wstring> logRuns();                      // file names, newest first
std::string logRead(const std::wstring& name);            // only names from logRuns
void logDeleteOld();                                      // every run but this one
bool logEndedBadly();                                     // the run before this one never said goodbye
void logGoodbye();

std::wstring logUrl(const std::wstring& url);             // <https://host/path>, long codes in the path cut out
std::wstring logMask(const std::wstring& text);           // the same text with sites and files numbered instead of named
