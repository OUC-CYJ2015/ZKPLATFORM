#pragma once
#include <QRasterWindow>
#include <QPainter>
#include <QGuiApplication>
#include <QRegion>

namespace ZKRender
{
// A binary native window region leaves Vulkan pixels in the interior untouched.
// Never request a per-pixel alpha backing store for this child window.
class DragOutline final : public QRasterWindow
{
    QRect tag;
    QString label;
    QColor edge, background;
public:
    explicit DragOutline(QWindow* parent) : QRasterWindow(parent)
    {
        setFlags(Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus | Qt::FramelessWindowHint);
        auto f=format();
        f.setAlphaBufferSize(0);
        setFormat(f);
    }

    void display(QRect area, bool crossing, qsizetype hits)
    {
        const QRect viewport(QPoint(),parent()->size());
        area=area.intersected(viewport);
        constexpr int minimum=3;
        if (area.width()<minimum || area.height()<minimum) { hide(); return; }
        edge=QColor(crossing ? "#16b66b" : "#278bfa");
        background=QColor(crossing ? "#075c3d" : "#124b88");
        label=(crossing ? QObject::tr("交叉选择 %1") : QObject::tr("窗口选择 %1")).arg(hits);
        const QFontMetrics fm(QGuiApplication::font(),this);
        const int w=qMin(viewport.width(),fm.horizontalAdvance(label)+14);
        const int h=qMin(viewport.height(),fm.height()+8);
        const int y=area.top()>=h ? area.top()-h :
            area.bottom()+h<viewport.height() ? area.bottom()+1 : area.top();
        tag=QRect(qMin(area.left(),viewport.width()-w),qMin(y,viewport.height()-h),w,h);
        const QRect bounds=area.united(tag);
        const int t=qMin(2,(qMin(area.width(),area.height())-1)/2);
        QRegion region;
        if (crossing) {
            for (int x=area.left();x<=area.right();x+=12) {
                const int w=qMin(8,area.right()-x+1);
                region+=QRect(x,area.top(),w,t);
                region+=QRect(x,area.bottom()-t+1,w,t);
            }
            for (int y=area.top();y<=area.bottom();y+=12) {
                const int h=qMin(8,area.bottom()-y+1);
                region+=QRect(area.left(),y,t,h);
                region+=QRect(area.right()-t+1,y,t,h);
            }
        } else {
            region=QRegion(area).subtracted(QRegion(area.adjusted(t,t,-t,-t)));
        }
        region+=tag;
        tag.translate(-bounds.topLeft());
        setGeometry(bounds);
        setMask(region.translated(-bounds.topLeft()));
        show();
        update();
    }
private:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(QRect(QPoint(),size()),edge);
        p.fillRect(tag,background);
        p.setFont(QGuiApplication::font());
        p.setPen(Qt::white);
        p.drawText(tag,Qt::AlignCenter,label);
    }
};
}
