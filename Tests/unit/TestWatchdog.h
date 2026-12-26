#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

// Test-only deadline. The callback runs with no Qt event loop or GUI access.
class TestWatchdog
{
    using Clock = std::chrono::steady_clock;
public:
    explicit TestWatchdog(std::function<void(const std::string&)> onTimeout)
        : m_thread([this, callback = std::move(onTimeout)] {
            std::unique_lock<std::mutex> lock(m_mutex);
            while (!m_stopped) {
                const auto version = m_version;
                const auto deadline = m_deadline;
                if (m_wake.wait_until(lock, deadline, [this, version] {
                        return m_stopped || version != m_version;
                    })) continue;
                const auto label = m_label;
                lock.unlock();
                callback(label);
                return;
            }
        }) {}

    void arm(std::chrono::milliseconds duration, std::string label)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_label = std::move(label);
        m_deadline = Clock::now() + duration;
        ++m_version;
        m_wake.notify_one();
    }

    ~TestWatchdog()
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_stopped = true;
            m_wake.notify_one();
        }
        m_thread.join();
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_wake;
    Clock::time_point m_deadline = Clock::now() + std::chrono::seconds(10);
    std::string m_label = "startup";
    unsigned m_version = 0;
    bool m_stopped = false;
    std::thread m_thread;
};
