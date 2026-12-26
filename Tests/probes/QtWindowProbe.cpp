#include "ProbeTrace.h"
#include "TestWatchdog.h"
#include <QScreen>
#include <QWidget>
#include <cstdlib>
#include <memory>
#include <vector>

int main(int argc, char** argv)
{
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    const std::string mode = argc == 2 ? argv[1] : "";
    if (mode != "single" && mode != "five" && mode != "stagger" && mode != "activate") return 1;
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    ProbeTrace trace;
    trace.install(app);
    std::fprintf(stderr, "START %s Qt=%s platform=%s\n", mode.c_str(), qVersion(), qPrintable(app.platformName()));
#ifdef _WIN32
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    GetStartupInfoW(&startup);
    std::fprintf(stderr, "useShowWindow=%d showWindow=%u\n",
                 int(bool(startup.dwFlags & STARTF_USESHOWWINDOW)), unsigned(startup.wShowWindow));
#endif
    TestWatchdog watchdog([&](const std::string& stage) {
        std::fprintf(stderr, "WATCHDOG %s %s\n", mode.c_str(), stage.c_str());
        trace.dump();
        std::_Exit(2);
    });
    if (!app.primaryScreen()) return 3;
    const auto area = app.primaryScreen()->availableGeometry();
    std::vector<std::unique_ptr<QWidget>> hosts;
    for (int i = 0; i < (mode == "single" ? 1 : 5); ++i) {
        auto& host = hosts.emplace_back(std::make_unique<QWidget>());
        host->resize(320, 240);
        if (mode == "stagger" || mode == "activate")
            host->move(area.topLeft() + QPoint(20 + 60*i, 20 + 45*i));
        host->show();
        if (mode == "activate") {
            host->raise();
            host->activateWindow();
        }
        std::fprintf(stderr, "host=%d target=%p\n", i+1, static_cast<void*>(host->windowHandle()));
    }
    trace.sample();
    watchdog.arm(std::chrono::seconds(5), "exposure");
    QTimer poll;
    int beats = 0;
    bool passed = false;
    QObject::connect(&poll, &QTimer::timeout, &app, [&] {
        if (++beats < 30) return;
        for (const auto& host : hosts)
            if (!host->windowHandle() || !host->windowHandle()->isExposed()) return;
        passed = true;
        app.exit(0);
    });
    poll.start(10);
    const int code = app.exec();
    trace.sample();
    if (!passed || code) return 1;
    watchdog.arm(std::chrono::seconds(5), "teardown");
    hosts.clear();
    std::fprintf(stderr, "RESULT %s PASS\n", mode.c_str());
    return 0;
}
