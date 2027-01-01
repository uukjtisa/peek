#include "app/ceiling.h"
#include <cmath>

// A page that reaches it gets slower, never an error: Windows takes out what it touched longest ago and keeps that compressed.
void Ceiling::memory(Held& h, double mb) { if (std::abs(h.mb - mb) < 8 && (h.mb > 0) == (mb > 0)) return; h.mb = mb; SetProcessWorkingSetSizeEx(h.process, 1 << 20, mb > 0 ? (SIZE_T)(mb * 1048576) : (SIZE_T)1 << 32, QUOTA_LIMITS_HARDWS_MIN_DISABLE | (mb > 0 ? QUOTA_LIMITS_HARDWS_MAX_ENABLE : QUOTA_LIMITS_HARDWS_MAX_DISABLE)); }
// A job for each process: the engine has put every page in a job of its own, and one job can't hold pages from several.
void Ceiling::processor(Held& h, double cpu) {
    if (std::abs(h.cpu - cpu) < .5 && (h.cpu > 0) == (cpu > 0)) return; h.cpu = cpu;
    if (!h.job) { if (cpu <= 0) return; h.job = CreateJobObjectW(nullptr, nullptr); if (!h.job) return; if (!AssignProcessToJobObject(h.job, h.process)) { CloseHandle(h.job); h.job = nullptr; return; } }
    JOBOBJECT_CPU_RATE_CONTROL_INFORMATION r{}; if (cpu > 0) { r.ControlFlags = JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP; r.CpuRate = (DWORD)(cpu * 100); } SetInformationJobObject(h.job, JobObjectCpuRateControlInformation, &r, sizeof r);
}
void Ceiling::end(Held& h) { memory(h, 0); processor(h, 0); if (h.job) CloseHandle(h.job); CloseHandle(h.process); }
void Ceiling::hold(DWORD pid, HANDLE process, double mb, double cpu) {
    auto i = held_.find(pid); if (i == held_.end()) { if (mb <= 0 && cpu <= 0) return; Held h; if (!DuplicateHandle(GetCurrentProcess(), process, GetCurrentProcess(), &h.process, 0, FALSE, DUPLICATE_SAME_ACCESS)) return; i = held_.emplace(pid, h).first; }
    memory(i->second, mb); processor(i->second, cpu);   // the job stays when the limit goes: a process can't leave one, and it does nothing by itself
}
void Ceiling::lift(DWORD pid) { if (auto i = held_.find(pid); i != held_.end()) { memory(i->second, 0); processor(i->second, 0); } }
void Ceiling::lift() { for (auto& [pid, h] : held_) end(h); held_.clear(); }
void Ceiling::gone(const std::map<DWORD, bool>& alive) { for (auto i = held_.begin(); i != held_.end();) if (!alive.count(i->first)) { if (i->second.job) CloseHandle(i->second.job); CloseHandle(i->second.process); i = held_.erase(i); } else ++i; }
