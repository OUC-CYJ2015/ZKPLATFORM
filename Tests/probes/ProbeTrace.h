#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#endif

#include <QAbstractNativeEventFilter>
#include <QAbstractEventDispatcher>
#include <QApplication>
#include <QEvent>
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
        app.installNativeEventFilter(this);
        app.installEventFilter(this);
        auto* dispatcher = QAbstractEventDispatcher::instance();
        connect(dispatcher, &QAbstractEventDispatcher::aboutToBlock, this, [this] { mark("aboutToBlock"); });
        connect(dispatcher, &QAbstractEventDispatcher::awake, this, [this] { mark("awake"); });
#ifdef _WIN32
        std::fprintf(stderr, "GUI thread id=%lu\n", GetCurrentThreadId());
#endif
    }

    bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override
    {
#ifdef _WIN32
        if (type != "windows_generic_MSG" && type != "windows_dispatcher_MSG") return false;
        const auto* msg = static_cast<const MSG*>(message);
        if (msg) mark("win32", msg->message, msg->hwnd);
#else
        Q_UNUSED(type);
        Q_UNUSED(message);
#endif
        return false;
    }

    bool eventFilter(QObject* target, QEvent* event) override
    {
        switch (event->type()) {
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

    void dump()
    {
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
    struct Entry { long long ms; const char* tag; unsigned number; void* target; };
    std::array<Entry, 48> history{};
    std::size_t next = 0;
    std::mutex mutex;
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
};

#ifdef _WIN32
// Explicit opt-in only, restricted to this disposable diagnostic process.
inline void writeLocalDump(const char* name)
{
    char path[96]{};
    std::snprintf(path, sizeof(path), "%s-%lu.dmp", name, GetCurrentProcessId());
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        std::fprintf(stderr, "Cannot create dump: %lu\n", GetLastError());
        return;
    }
    const BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file,
                                      MiniDumpNormal, nullptr, nullptr, nullptr);
    const DWORD error = ok ? 0 : GetLastError();
    CloseHandle(file);
    std::fprintf(stderr, "Local dump %s error=%lu\n", path, error);
}
#endif
