#pragma once
#include <QImage>
#include <QWindow>
#include <QScreen>
#include <QPixmap>
#include <QScopeGuard>
#include <stdexcept>
#include <algorithm>
#include <array>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace Benchmark
{
// Require three consecutive qualifying samples. A single stale compositor
// frame or a transient yellow overlay must not decide the result.
struct SampleWindow
{
    std::array<int,3> values{};
    int count=0;
    void append(int n) { values[count++%3]=n; }
    template<class Predicate>
    bool accepts(Predicate ok) const
    {
        return count>=3 && std::all_of(values.begin(),values.end(),ok);
    }
    int median() const
    {
        auto sorted=values;
        std::sort(sorted.begin(),sorted.end());
        return sorted[1];
    }
};

inline int yellowPixels(const QImage& image)
{
    if (image.isNull()) throw std::runtime_error("empty desktop sample");
    int yellow=0;
    for (int y=0;y<image.height();++y)
        for (int x=0;x<image.width();++x) {
            const auto c=image.pixelColor(x,y);
            if (c.red()>90 && c.green()>65 && c.red()>c.green() && c.green()>2*c.blue()) ++yellow;
        }
    return yellow;
}

// Only read the native viewport client rectangle. Never save desktop pixels.
inline QImage desktopSample(QWindow& input,QRect& bounds)
{
    if (!input.isExposed()) throw std::runtime_error("viewport is not exposed");
#ifdef Q_OS_WIN
    const auto hwnd=reinterpret_cast<HWND>(input.winId());
    const auto root=GetAncestor(hwnd,GA_ROOT);
    if (!root || IsIconic(root) || GetForegroundWindow()!=root)
        throw std::runtime_error("benchmark must be in foreground");
    RECT client{};
    POINT origin{};
    if (!GetClientRect(hwnd,&client) || !ClientToScreen(hwnd,&origin))
        throw std::runtime_error("cannot locate viewport client");
    const int w=client.right-client.left, h=client.bottom-client.top;
    const QRect region(origin.x,origin.y,w,h);
    MONITORINFO monitor{};
    monitor.cbSize=sizeof(monitor);
    if (!GetMonitorInfo(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONULL),&monitor) ||
        w<=0 || h<=0 || origin.x<monitor.rcMonitor.left || origin.y<monitor.rcMonitor.top ||
        origin.x+w>monitor.rcMonitor.right || origin.y+h>monitor.rcMonitor.bottom)
        throw std::runtime_error("viewport must fit on one monitor");
    for (int y:{1,3,5}) for (int x:{1,3,5}) {
        const POINT pt{origin.x+x*w/6,origin.y+y*h/6};
        if (GetAncestor(WindowFromPoint(pt),GA_ROOT)!=root)
            throw std::runtime_error("viewport occluded");
    }
    QImage image(w,h,QImage::Format_RGB32);
    if (image.isNull()) throw std::runtime_error("desktop image allocation failed");
    HDC screen=GetDC(nullptr);
    if (!screen) throw std::runtime_error("desktop DC unavailable");
    const auto release=qScopeGuard([&]{ ReleaseDC(nullptr,screen); });
    HDC memory=CreateCompatibleDC(screen);
    if (!memory) throw std::runtime_error("memory DC unavailable");
    const auto destroy=qScopeGuard([&]{ DeleteDC(memory); });
    HBITMAP bitmap=CreateCompatibleBitmap(screen,w,h);
    if (!bitmap) throw std::runtime_error("desktop bitmap allocation failed");
    const auto discard=qScopeGuard([&]{ DeleteObject(bitmap); });
    const auto old=SelectObject(memory,bitmap);
    if (!old || old==HGDI_ERROR) throw std::runtime_error("desktop bitmap selection failed");
    const BOOL copied=BitBlt(memory,0,0,w,h,screen,origin.x,origin.y,SRCCOPY);
    SelectObject(memory,old);
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w;
    info.bmiHeader.biHeight=-h;
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    info.bmiHeader.biCompression=BI_RGB;
    if (!copied || GetDIBits(memory,bitmap,0,h,image.bits(),&info,DIB_RGB_COLORS)!=h)
        throw std::runtime_error("desktop BitBlt or readback failed");
#else
    auto* screen=input.screen();
    if (!screen) throw std::runtime_error("viewport has no screen");
    const QRect region(input.mapToGlobal(QPoint()),input.size());
    if (!screen->geometry().contains(region)) throw std::runtime_error("viewport must fit on one monitor");
    const auto local=region.translated(-screen->geometry().topLeft());
    const auto image=screen->grabWindow(0,local.x(),local.y(),local.width(),local.height()).toImage();
#endif
    if (!bounds.isEmpty() && bounds!=region) throw std::runtime_error("viewport moved during sampling");
    bounds=region;
    return image;
}
}
