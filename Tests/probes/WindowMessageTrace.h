#pragma once

#ifdef _WIN32
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>

// Paired, thread-local observation of this probe's window procedures only.
// Do not inspect message payloads or call Qt from inside a hook.
class WindowMessageTrace
{
    struct Call { UINT id; long long start; };
    static inline thread_local WindowMessageTrace* current = nullptr;
    HHOOK entering = nullptr;
    HHOOK leaving = nullptr;
    std::array<Call, 128> stack{};
    unsigned level = 0;
    std::atomic<unsigned> depth{0}, peak{0}, focus{0}, active{0}, slowest{0};
    std::atomic<long long> since{0}, longest{0};

    static long long micros()
    {
        return std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    void publish()
    {
        if (level && level <= stack.size()) {
            since = stack[level-1].start;
            active = stack[level-1].id;
        } else {
            since = 0;
            active = 0;
        }
        depth = level;
    }

    static LRESULT CALLBACK before(int code, WPARAM w, LPARAM l)
    {
        if (code == HC_ACTION && current && current->leaving) {
            auto& self = *current;
            const auto id = reinterpret_cast<const CWPSTRUCT*>(l)->message;
            if (id == WM_SETFOCUS) ++self.focus;
            if (self.level < self.stack.size()) self.stack[self.level] = {id, micros()};
            ++self.level;
            if (self.level > self.peak.load()) self.peak = self.level;
            self.publish();
        }
        return CallNextHookEx(nullptr, code, w, l);
    }

    static LRESULT CALLBACK after(int code, WPARAM w, LPARAM l)
    {
        if (code == HC_ACTION && current && current->level) {
            auto& self = *current;
            --self.level;
            if (self.level < self.stack.size()) {
                const auto call = self.stack[self.level];
                const auto duration = micros() - call.start;
                if (call.id == reinterpret_cast<const CWPRETSTRUCT*>(l)->message &&
                    duration > self.longest.load()) {
                    self.slowest = call.id;
                    self.longest = duration;
                }
            }
            self.publish();
        }
        return CallNextHookEx(nullptr, code, w, l);
    }

public:
    void install()
    {
        current = this;
        const DWORD tid = GetCurrentThreadId();
        leaving = SetWindowsHookExW(WH_CALLWNDPROCRET, after, nullptr, tid);
        if (leaving) entering = SetWindowsHookExW(WH_CALLWNDPROC, before, nullptr, tid);
        if (!entering) std::fprintf(stderr, "nativeTiming unavailable error=%lu\n", GetLastError());
    }

    void report() const
    {
        const auto start = since.load();
        std::fprintf(stderr, "nativeTiming depth=%u peak=%u setFocus=%u msg=%u openUs=%lld slowest=%u maxUs=%lld\n",
                     depth.load(), peak.load(), focus.load(), active.load(), start ? micros()-start : 0LL,
                     slowest.load(), longest.load());
    }

    ~WindowMessageTrace()
    {
        current = nullptr;
        if (entering) UnhookWindowsHookEx(entering);
        if (leaving) UnhookWindowsHookEx(leaving);
    }
};
#endif
