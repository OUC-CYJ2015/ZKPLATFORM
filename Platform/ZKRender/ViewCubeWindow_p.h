#pragma once

#include "Navigation_p.h"
#include "ViewCubeOptions.h"
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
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
        // QWindow and mouse positions are already logical pixels. Never
        // multiply the interaction coordinates by the monitor scale.
        connect(host,&QWindow::screenChanged,this,[this](QScreen*){ place(); });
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
    std::function<void()> home,fit,started;
    ViewCubeOptions options;
    bool english=false,material=false;

    void place()
    {
        const int extent=qMin(parent()->width(),parent()->height());
        const int side=options.sizePercent ? 88+qBound(5,options.sizePercent,100) :
                       qBound(112,extent/5,168);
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
#if QT_VERSION >= QT_VERSION_CHECK(6,6,0)
        case QEvent::DevicePixelRatioChange: update(); break;
#endif
        case QEvent::Enter: active=true; update(); break;
        case QEvent::Leave: active=false; hover={}; hot=-1; update(); break;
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
        if (started) started();
        parent()->requestActivate();
        origin=e->position();
        pressed=true;
        start=current;
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        const auto pos=e->position();
        hot=pos.y()>=0 && pos.y()<width()*.18 ? int(pos.x()*3/width()) : -1;
        const auto delta=pos-origin;
        if (pressed && (dragging || delta.manhattanLength()>=QApplication::startDragDistance())) {
            dragging=true;
            apply(Nav::orbit(start,delta*(150./width()),options.upright));
            hover={};
        } else hover=Nav::hit(cells(),pos);
        setCursor(dragging ? Qt::ClosedHandCursor :
                  (hot>=0 || !hover.isNull()) ? Qt::PointingHandCursor : Qt::OpenHandCursor);
        update();
    }

    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (!pressed || e->button()!=Qt::LeftButton) return;
        setCursor(Qt::PointingHandCursor);
        pressed=false;
        if (dragging) {
            dragging=false;
            if (options.snap) change(Nav::standard(Nav::nearest(current.rotatedVector({0,0,1}))),false);
            return;
        }
        const auto pos=e->position();
        if (!QRectF(QPointF(),size()).contains(pos)) return;
        if (pos.y()<width()*.18 && origin.y()<width()*.18) {
            const int button=int(3*pos.x()/width());
            if (button!=int(3*origin.x()/width())) return;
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
        // Vector controls avoid missing glyphs and stay sharp at fractional DPI.
        p.setRenderHint(QPainter::TextAntialiasing);
        for (int i=0;i<3;++i) {
            p.save();
            p.translate(w*(i+.5)/3.,w*.09);
            p.scale(w/120.,w/120.);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(hot==i ? "#14699c" : "#293c50"));
            p.drawRoundedRect(QRectF(-18,-9,36,18),4,4);
            p.setPen(QPen(QColor("#e7f4ff"),1.55,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            if (i==1) {
                p.drawPolyline(QPolygonF{{-7,0},{0,-6},{7,0}});
                p.drawPolyline(QPolygonF{{-5,-1},{-5,5},{5,5},{5,-1}});
                p.drawLine(QPointF(0,5),QPointF(0,1));
            } else {
                if (i==2) p.scale(-1,1);
                QPainterPath arrow;
                arrow.moveTo(4,5);
                arrow.cubicTo(12,-2,0,-10,-6,-2);
                p.drawPath(arrow);
                p.drawPolyline(QPolygonF{{-6,-6},{-6,-1},{-1,-1}});
            }
            p.restore();
        }
        const char* zh[]={"左","右","前","后","底","顶"};
        const char* en[]={"L","R","F","B","D","T"};
        const auto grid=cells();
        for (const auto& t:grid) {
            const QColor base=t.direction==hover?QColor("#50c7ff"):
                QColor("#e2edf7").darker(100+(2-t.face/2)*14);
            QLinearGradient g(t.polygon.boundingRect().topLeft(),t.polygon.boundingRect().bottomRight());
            g.setColorAt(0,base.lighter(115)); g.setColorAt(1,base.darker(140));
            p.setBrush(material?QBrush(g):QBrush(base));
            const double stroke=qMax(1.,qRound(devicePixelRatio()*.7)*1.)/devicePixelRatio();
            p.setPen(QPen(QColor(t.direction==hover?"#bceaff":"#647d94"),stroke));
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
            for (int tick=-12;tick<12;++tick) {
                const double off=std::remainder(angle+tick*qDegreesToRadians(15.),qDegreesToRadians(360.));
                if (qAbs(off)>1.9 || tick%6==0) continue;
                const double x=w*(.5+off*.21);
                p.drawLine(QPointF(x,y-2),QPointF(x,y+2));
            }
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#5cc8ff"));
            p.drawPolygon(QPolygonF{{w*.47,y-w*.074},{w*.53,y-w*.074},{w*.5,y-w*.04}});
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
    int hot=-1;
    QPointF origin;
    QVector3D hover;
    bool active=false,pressed=false,dragging=false,fitAfter=false;
};
}
