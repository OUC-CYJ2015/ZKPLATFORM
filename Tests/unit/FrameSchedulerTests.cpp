#include "FrameScheduler_p.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <array>
#include <cstdio>
#include <vector>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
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
    QTimer::singleShot(2000, &app, &QCoreApplication::quit);
    app.exec();
    if (nested || order != std::vector<int>{3, 0, 1, 2, 4, 5}) {
        std::fprintf(stderr, "Invalid dispatch order, count or reentrancy\n");
        return 1;
    }
    return 0;
}
