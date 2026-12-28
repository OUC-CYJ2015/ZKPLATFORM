#pragma once

#include "Navigation_p.h"
#include "ViewCubeOptions.h"
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QRasterWindow>
#include <QVariantAnimation>
#include <functional>

namespace ZKRender
{
// A native child of the embedded Vulkan window avoids QWidget stacking conflicts.
// No scene nodes, swapchain changes or perpetual redraw timer.
class ViewCubeWindow final : public QRasterWindow
{
public:
    explicit ViewCubeWindow(QWindow* host) : QRasterWindow(host)
    {
        setObjectName("zk.render.viewcube");
        setFlag(Qt::WindowDoesNotAcceptFocus);
        connect(host,&QWindow::widthChanged,this,[this]{ place(); });
        connect(host,&QWindow::heightChanged,this,[this]{ place(); });
        animation.setDuration(220);
        animation.setStartValue(0.);
        animation.setEndValue(1.);
        connect(&animation,&QVariantAnimation::valueChanged,this,[this](const QVariant& v){
            apply(Nav::interpolate(from,target,v.toFloat()));
        });
        connect(&animation,&QVariantAnimation::finished,this,[this]{
            if (fitAfter && options.fit) fit();
        });
    }

    std::function<void(QQuaternion)> apply;
    std::function<void()> home,fit;
    ViewCubeOptions options;
    bool english=false,material=false;

    void place()
    {
        const int extent=qMin(parent()->width(),parent()->height());
        const int side=options.sizePercent ? 88+qBound(5,options.sizePercent,100) :
                       qBound(92,extent/5,156);
        const int w=qMin(side,qMax(1,extent-16));
        const int h=options.compass?w:w*85/100;
        setGeometry(options.corner.endsWith("right")?parent()->width()-w-8:8,
                    options.corner.startsWith("bottom")?parent()->height()-h-8:8,w,h);
        update();
    }

    void sync(QQuaternion pose)
    {
        if (pose==current) return;
        current=pose;
        update();
    }

    void cancel()
    {
        animation.stop();
        pressed=dragging=false;
    }

    void change(QQuaternion pose,bool zoom)
    {
        animation.stop();
        from=current;
        target=pose;
        fitAfter=zoom;
        animation.start();
    }

private:
    QList<Nav::Tile> cells() const
    {
        return Nav::tiles(current,{width()*.5,width()*.525},width()*.201);
    }

    bool event(QEvent* e) override
    {
        switch (e->type()) {
        case QEvent::Enter: active=true; update(); break;
        case QEvent::Leave: active=false; hover={}; update(); break;
        case QEvent::UngrabMouse: pressed=dragging=false; break;
        case QEvent::Hide: cancel(); break;
        default: break;
        }
        return QRasterWindow::event(e);
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button()!=Qt::LeftButton) return;
        cancel();
        parent()->requestActivate();
        origin=e->position();
        pressed=true;
        start=current;
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        const auto delta=e->position()-origin;
        if (pressed && (dragging || delta.manhattanLength()>=QApplication::startDragDistance())) {
            dragging=true;
            apply(Nav::orbit(start,delta*(150./width()),options.upright));
            hover={};
        } else hover=Nav::hit(cells(),e->position());
        update();
    }

    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (!pressed || e->button()!=Qt::LeftButton) return;
        pressed=false;
        if (dragging) {
            dragging=false;
            if (options.snap) change(Nav::standard(Nav::nearest(current.rotatedVector({0,0,1}))),false);
            return;
        }
        const auto pos=e->position();
        if (pos.y()<width()*.18) {
            const int button=int(3*pos.x()/width());
            if (button==1) home();
            else change(QQuaternion::fromAxisAndAngle(0,0,1,button==0?-45:45)*current,false);
        } else {
            const auto dir=Nav::hit(cells(),pos);
            if (!dir.isNull()) change(Nav::standard(dir),true);
        }
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int w=width();
        p.fillRect(QRect(0,0,w,height()),QColor("#192532"));
        p.setOpacity(active||pressed ? 1. : qBound(.05f,options.inactiveOpacity,1.f));
        QFont f=p.font();
        f.setPixelSize(qMax(10,w/9));
        p.setFont(f);
        p.setPen(QColor("#deedff"));
        for (int i=0;i<3;++i)
            p.drawText(QRect(i*w/3,0,w/3,int(w*.18)),Qt::AlignCenter,
                       i==0?QStringLiteral("↶"):i==2?QStringLiteral("↷"):QStringLiteral("⌂"));
        const char* zh[]={"左","右","前","后","底","顶"};
        const char* en[]={"L","R","F","B","D","T"};
        const auto grid=cells();
        for (const auto& t:grid) {
            const QColor base=t.direction==hover?QColor("#50c7ff"):
                QColor("#e2edf7").darker(100+(2-t.face/2)*14);
            QLinearGradient g(t.polygon.boundingRect().topLeft(),t.polygon.boundingRect().bottomRight());
            g.setColorAt(0,base.lighter(115)); g.setColorAt(1,base.darker(140));
            p.setBrush(material?QBrush(g):QBrush(base));
            p.setPen(QPen(QColor("#486882"),.65));
            p.drawPolygon(t.polygon);
        }
        for (const auto& t:grid) if (t.label) {
            const auto rect=t.polygon.boundingRect();
            const auto u=t.polygon[1]-t.polygon[0], v=t.polygon[3]-t.polygon[0];
            if (qAbs(u.x()*v.y()-u.y()*v.x())<w*w*.022) continue;
            p.setPen(QColor("#152b40"));
            p.drawText(rect,Qt::AlignCenter,QString::fromUtf8(english?en[t.face]:zh[t.face]));
        }
        if (options.compass) {
            const auto right=current.rotatedVector({1,0,0});
            const double angle=qAtan2(right.y(),right.x());
            const char* cardinal=english?"NESW":"北东南西";
            const auto labels=QString::fromUtf8(cardinal);
            const double y=w*.921;
            f.setPixelSize(qMax(9,w/11));
            p.setFont(f);
            p.setPen(QColor("#647d94"));
            p.drawLine(QPointF(.07*w,y),QPointF(.93*w,y));
            for (int i=0;i<4;++i) {
                const double offset=std::remainder(angle+i*qDegreesToRadians(90.),qDegreesToRadians(360.));
                if (qAbs(offset)>qDegreesToRadians(110.)) continue;
                const double x=w*(.5+offset*.21);
                QRectF box(x-w*.06,y-w*.07,w*.12,w*.14);
                p.fillRect(box,QColor("#192532"));
                p.setPen(QColor(i==0?"#fead73":"#d0e2ef"));
                p.drawText(box,Qt::AlignCenter,labels.mid(i,1));
            }
        }
    }

    QVariantAnimation animation;
    QQuaternion current,start,from,target;
    QPointF origin;
    QVector3D hover;
    bool active=false,pressed=false,dragging=false,fitAfter=false;
};
}
