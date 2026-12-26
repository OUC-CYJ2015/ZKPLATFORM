#include "FrameScheduler_p.h"
#include "PendingResize_p.h"
#include "TestWatchdog.h"
#include <future>
#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <array>
#include <cstdio>
#include <vector>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    // No Qt events are processed here. A QTimer-based watchdog would fail.
    std::promise<std::string> signal;
    auto fired = signal.get_future();
    {
        TestWatchdog watchdog([&](const std::string& label) { signal.set_value(label); });
        watchdog.arm(std::chrono::seconds(3), "old");
        watchdog.arm(std::chrono::milliseconds(50), "new");
        if (fired.wait_for(std::chrono::seconds(1)) != std::future_status::ready ||
            fired.get() != "new") return 2;
    }
    using Resize = ZKRender::PendingResize;
    Resize pending;
    const QSize oldSize(640, 480), newSize(800, 600);
    for (int i = 0; i < 100; ++i) pending.request();
    if (pending.take(QSize(0, 10), oldSize) != Resize::Action::Defer ||
        pending.take(newSize, oldSize) != Resize::Action::Rebuild ||
        pending.take(newSize, oldSize) != Resize::Action::None) return 3;
    pending.request();
    if (pending.take(oldSize, oldSize) != Resize::Action::Notify) return 4;
    pending.request(true);
    pending.request();
    if (pending.take(oldSize, oldSize) != Resize::Action::Rebuild) return 5;

    for (bool queued : {false, true}) {
        app.setProperty("_zkProbeQueuedDispatch", queued);
        ZKRender::FrameScheduler scheduler;
        std::array<QObject, 5> views;
        std::vector<int> order;
        bool nested = false;
        bool busy = false;
        {
            QObject closing;
            scheduler.request(&closing, [&] { order.push_back(-1); });
        }
        for (int i = 0; i < 5; ++i) {
            for (int n = 0; n < 20; ++n) {
                scheduler.request(&views[i], [&, i] {
                    if (busy) nested = true;
                    order.push_back(i);
                    if (i != 0) return;
                    busy = true;
                    scheduler.request(&views[0], [&] {
                        if (busy) nested = true;
                        order.push_back(5);
                        app.quit();
                    });
                    // A nested Qt loop must not dispatch another viewport.
                    QEventLoop loop;
                    QTimer::singleShot(35, &loop, &QEventLoop::quit);
                    loop.exec();
                    busy = false;
                }, i == 3);
            }
        }
        QTimer::singleShot(2000, &scheduler, [&app] { app.quit(); });
        app.exec();
        if (nested || order != std::vector<int>{3, 0, 1, 2, 4, 5}) {
            std::fprintf(stderr, "Invalid dispatch order, count or reentrancy\n");
            return 1;
        }
    }
    return 0;
}
