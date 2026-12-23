// The instructions Peek gives to AI programs, as a skill in their folder. Peek keeps the ones it wrote up to date, and leaves one the user changed alone.
#pragma once
#include <string>
enum class SkillIs { None, Current, Old, Changed, Other };   // Other: someone else's skill that is also called peek
struct SkillInfo { SkillIs is = SkillIs::None; std::wstring version; bool byItself = false; };   // version: the Peek that wrote it. byItself: an update put it there
std::wstring skillText();                                                    // for this version
SkillInfo skillOf(const std::wstring& root, const std::wstring& program);    // "claude" or "codex"
std::wstring putSkill(const std::wstring& root, const std::wstring& program); // adds, updates or restores it, and says which
std::wstring dropSkill(const std::wstring& root, const std::wstring& program);
void refreshAfterUpdate(const std::wstring& root);                           // skills, Windows' file types and Peek's own shortcuts
