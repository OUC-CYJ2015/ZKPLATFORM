#pragma once
#include <QElapsedTimer>
#include <QJsonObject>
#include <QJsonArray>
#include <algorithm>
#include <cmath>
#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#elif defined(Q_OS_LINUX)
#include <sys/resource.h>
#endif

namespace Benchmark
{
struct Metrics
{
    QJsonObject data;
    QElapsedTimer clock;
    void start() { clock.start(); }
    double elapsed() const { return clock.nsecsElapsed()/1.e6; }
    void finish(const QString& name) { data[name+"Ms"] = elapsed(); }

    void samples(const QString& name, QVector<double> values)
    {
        QJsonArray raw;
        for (auto ms : values) raw.append(ms);
        std::sort(values.begin(),values.end());
        auto quantile = [&](double q) { return values.at(int(std::ceil(values.size()*q))-1); };
        data[name+"Ms"] = QJsonObject{{"p50",quantile(.50)},{"p95",quantile(.95)},
                                      {"max",values.last()},{"raw",raw}};
    }

    void memory()
    {
        double peak = -1;
#ifdef Q_OS_WIN
        PROCESS_MEMORY_COUNTERS counters{};
        if (GetProcessMemoryInfo(GetCurrentProcess(),&counters,sizeof(counters)))
            peak = double(counters.PeakWorkingSetSize);
#elif defined(Q_OS_LINUX)
        rusage stats{};
        if (getrusage(RUSAGE_SELF,&stats)==0) peak = double(stats.ru_maxrss)*1024;
#endif
        data["peakRssMiB"] = peak<0 ? QJsonValue(QJsonValue::Null) : QJsonValue(peak/1048576.);
    }
};
}
