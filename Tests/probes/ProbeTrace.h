#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "WindowMessageTrace.h"
#endif

#include <QAbstractNativeEventFilter>
#include <QAbstractEventDispatcher>
#include <QApplication>
#include <QEvent>
#include <QWindow>
#include <QTimer>
#include <map>
#include <atomic>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <mutex>

// Retain only message IDs, native handles and timing, never keyboard data.
class ProbeTrace final : public QObject, public QAbstractNativeEventFilter
{
public:
    void install(QApplication& app)
    {
        connect(&pulse, &QTimer::timeout, this, [this] {
            const auto now = elapsed();
            const auto gap = now - last.exchange(now);
            longest = (std::max)(longest.load(), gap);
            if (++ticks % 10 == 1) sample();
        });
        pulse.start(25);
        connect(&app, &QGuiApplication::focusWindowChanged, this, [this](QWindow* window) {
            const auto n = ++switches;
            if (n <= 32 || !(n & (n-1)))
                std::fprintf(stderr, "%lldms focusWindow count=%u target=%p\n",
                             elapsed(), n, static_cast<void*>(window));
        });
        app.installNativeEventFilter(this);
        app.installEventFilter(this);
        auto* dispatcher = QAbstractEventDispatcher::instance();
        connect(dispatcher, &QAbstractEventDispatcher::aboutToBlock, this, [this] { mark("aboutToBlock"); });
        connect(dispatcher, &QAbstractEventDispatcher::awake, this, [this] { mark("awake"); });
#ifdef _WIN32
        timing.install();
        std::fprintf(stderr, "GUI thread id=%lu\n", GetCurrentThreadId());
#endif
    }

    bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override
    {
#ifdef _WIN32
        if (type != "windows_generic_MSG" && type != "windows_dispatcher_MSG") return false;
        const auto* msg = static_cast<const MSG*>(message);
        if (msg) {
            mark("win32", msg->message, msg->hwnd);
            if (msg->hwnd) {
                auto& c = native[msg->hwnd];
                if (msg->message == WM_SHOWWINDOW) ++c.show;
                if (msg->message == WM_SIZE) ++c.size;
                if (msg->message == WM_PAINT) ++c.paint;
            }
        }
#else
        Q_UNUSED(type);
        Q_UNUSED(message);
#endif
        return false;
    }

    bool eventFilter(QObject* target, QEvent* event) override
    {
        if (event->type() == QEvent::Expose) {
            auto& e = exposes[target];
            if (!e.count++) e.first = elapsed();
            std::fprintf(stderr, "Expose target=%p count=%u firstMs=%lld\n",
                         static_cast<void*>(target), e.count, e.first);
        }
        switch (event->type()) {
        case QEvent::FocusIn: case QEvent::FocusOut:
        case QEvent::WindowActivate: case QEvent::WindowDeactivate: {
            const auto n = ++focusEvents;
            mark("focus", unsigned(event->type()), target);
            if (n <= 64 || !(n & (n-1)))
                std::fprintf(stderr, "%lldms focusEvent count=%u type=%d target=%p\n",
                             elapsed(), n, int(event->type()), static_cast<void*>(target));
            break;
        }
        case QEvent::Show: case QEvent::Hide: case QEvent::Resize:
        case QEvent::Expose: case QEvent::PlatformSurface: case QEvent::Timer:
        case QEvent::Paint: case QEvent::UpdateRequest:
            mark("qt", static_cast<unsigned>(event->type()), target);
            break;
        default: break;
        }
        return false;
    }

    void mark(const char* tag, unsigned number = 0, void* target = nullptr)
    {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        std::lock_guard<std::mutex> lock(mutex);
        history[next] = {ms, tag, number, target};
        next = (next + 1) % history.size();
    }

    // GUI thread only. Read existing handles without triggering native creation.
    void sample()
    {
        heartbeat();
        for (auto* w : QGuiApplication::allWindows()) {
            const auto& e = exposes[w];
            const auto r = w->geometry();
            std::fprintf(stderr, "window target=%p parent=%p visible=%d exposed=%d active=%d "
                         "minimized=%d rect=%d,%d,%d,%d exposeCount=%u firstMs=%lld",
                         static_cast<void*>(w), static_cast<void*>(w->parent()), int(w->isVisible()),
                         int(w->isExposed()), int(w->isActive()), int(w->windowState()==Qt::WindowMinimized),
                         r.x(), r.y(), r.width(), r.height(), e.count, e.first);
#ifdef _WIN32
            if (w->handle()) {
                auto h = reinterpret_cast<HWND>(w->winId());
                const auto c = native[h];
                RECT box{};
                GetWindowRect(h, &box);
                std::fprintf(stderr, " hwnd=%p IsWindowVisible=%d IsIconic=%d foreground=%d "
                            "nativeRect=%ld,%ld,%ld,%ld WM_SHOWWINDOW=%u WM_PAINT=%u WM_SIZE=%u",
                            static_cast<void*>(h), IsWindowVisible(h), IsIconic(h), int(GetForegroundWindow()==h),
                            box.left, box.top, box.right-box.left, box.bottom-box.top, c.show, c.paint, c.size);
            }
#endif
            std::fputc('\n', stderr);
        }
    }

    void dump()
    {
        heartbeat();
        decltype(history) copy;
        std::size_t index;
        {
            std::lock_guard<std::mutex> lock(mutex);
            copy = history;
            index = next;
        }
        for (std::size_t i = 0; i < copy.size(); ++i) {
            const auto& e = copy[(index + i) % copy.size()];
            if (e.tag) std::fprintf(stderr, "%lldms %s id=%u target=%p\n", e.ms, e.tag, e.number, e.target);
        }
        std::fflush(stderr);
    }

private:
    long long elapsed() const
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
    }
    void heartbeat() const
    {
        std::fprintf(stderr, "focusSummary changes=%u events=%u\n", switches.load(), focusEvents.load());
#ifdef _WIN32
        timing.report();
#endif
        const auto previous = last.load();
        std::fprintf(stderr, "heartbeat ticks=%u maxGapMs=%lld currentGapMs=%lld\n",
                     ticks.load(), longest.load(), elapsed()-previous);
    }
    std::atomic<unsigned> switches{0}, focusEvents{0};
#ifdef _WIN32
    WindowMessageTrace timing;
#endif
    QTimer pulse;
    std::atomic<unsigned> ticks{0};
    std::atomic<long long> last{0}, longest{0};
    struct Exposure { unsigned count = 0; long long first = -1; };
    std::map<QObject*, Exposure> exposes;
#ifdef _WIN32
    struct Messages { unsigned show = 0, paint = 0, size = 0; };
    std::map<HWND, Messages> native;
#endif
    struct Entry { long long ms; const char* tag; unsigned number; void* target; };
    std::array<Entry, 48> history{};
    std::size_t next = 0;
    std::mutex mutex;
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
};
