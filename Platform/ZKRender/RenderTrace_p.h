#pragma once

#include <QtGlobal>
#include <array>
#include <chrono>
#include <cstdio>
#include <mutex>

namespace ZKRender
{
// Copy fixed-size records under a short lock. No calls to Qt or the driver
// while holding it: a watchdog can read this even if GUI dispatch is stuck.
class RenderTrace
{
    using Clock = std::chrono::steady_clock;
    using Line = std::array<char, 192>;
    using History = std::array<Line, 24>;
public:
    static RenderTrace& instance()
    {
        static RenderTrace trace;
        return trace;
    }

    void mark(unsigned id, const char* stage, quint64 frame, int a, int b)
    {
        if (!m_enabled) return;
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - m_start).count();
        Line line{};
        std::snprintf(line.data(), line.size(), "ZKRender %lldms view=%u frame=%llu %s [%d,%d]\n",
                      static_cast<long long>(ms), id, static_cast<unsigned long long>(frame), stage, a, b);
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_lines[m_next] = line;
            m_next = (m_next + 1) % m_lines.size();
        }
        std::fputs(line.data(), stderr);
        std::fflush(stderr);
    }

    void dump()
    {
        History snapshot;
        std::size_t start;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            snapshot = m_lines;
            start = m_next;
        }
        for (std::size_t i = 0; i < snapshot.size(); ++i)
            std::fputs(snapshot[(start + i) % snapshot.size()].data(), stderr);
        std::fflush(stderr);
    }

private:
    const bool m_enabled = qEnvironmentVariableIntValue("ZK_RENDER_TRACE") != 0;
    const Clock::time_point m_start = Clock::now();
    History m_lines{};
    std::size_t m_next = 0;
    std::mutex m_mutex;
};

inline void traceStage(unsigned id, const char* stage, quint64 frame = 0, int a = 0, int b = 0)
{
    RenderTrace::instance().mark(id, stage, frame, a, b);
}
}
