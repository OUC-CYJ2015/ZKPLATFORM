#pragma once

#include "Navigation_p.h"
#include "ViewCubeLabels_p.h"
#include "ViewCubeOptions.h"
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QBitmap>
#include <QSurfaceFormat>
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
        auto fmt=format();
#ifdef Q_OS_WIN
        // Use the regular RGB backing-store blit for a native Vulkan child.
        // The region below, not a layered HWND, exposes the view underneath.
        fmt.setAlphaBufferSize(0);
#else
        fmt.setAlphaBufferSize(8);
        setFlag(Qt::FramelessWindowHint);
#endif
        setFormat(fmt);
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
    bool whiteBackground=false;

    // Preserve partial coverage on white. The RGB child blends the retained
    // fringe against white, while fully transparent pixels stay outside it.
    static QRegion footprint(QImage logical,bool white)
    {
        logical.setDevicePixelRatio(1.);
        if (white) {
            for (int y=0;y<logical.height();++y) {
                auto* row=reinterpret_cast<QRgb*>(logical.scanLine(y));
                for (int x=0;x<logical.width();++x)
                    row[x]=qAlpha(row[x])>=16 ? 0xffffffffu : 0;
            }
        }
        return QRegion(QBitmap::fromImage(logical.createAlphaMask(Qt::ThresholdDither)));
    }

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
        const auto dpr=devicePixelRatio();
#ifdef Q_OS_WIN
        const bool smoothWhite=whiteBackground;
#else
        constexpr bool smoothWhite=false;
#endif
        auto frame=renderOverlay(smoothWhite ? 2*dpr : dpr);
        if (smoothWhite) {
            frame=frame.scaled(qCeil(width()*dpr),qCeil(height()*dpr),
                               Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
            frame.setDevicePixelRatio(dpr);
        }
        // Native Vulkan siblings may ignore per-pixel alpha on some platforms.
        // Clip to painted pixels there as well, leaving unused space to the view.
        auto logical=frame.scaled(size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        const auto shape=footprint(logical,smoothWhite);
        if (!shape.isEmpty() && mask()!=shape) setMask(shape);
        QPainter painter(this);
#ifdef Q_OS_WIN
        // An RGB child has no destination alpha. Keep even antialiased
        // boundary pixels deterministic and dim only the visible footprint.
        painter.fillRect(QRect(QPoint(),size()),smoothWhite ? QColor(Qt::white) : QColor("#758ba0"));
        if (!active && !pressed)
            painter.setOpacity(.5+.5*qBound(.05f,options.inactiveOpacity,1.f));
#else
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        if (!active && !pressed) {
            painter.fillRect(QRect(QPoint(),size()),Qt::transparent);
            painter.setOpacity(qBound(.05f,options.inactiveOpacity,1.f));
        }
#endif
        painter.drawImage(QPointF(),frame);
    }

public:
    QImage renderOverlay(qreal scale) const
    {
        QImage image(QSize(qCeil(width()*scale),qCeil(height()*scale)),QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(scale);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        const int w=width();

        QFont f=p.font();
        f.setPixelSize(qMax(10,w/10));
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        // Vector controls avoid missing glyphs and stay sharp at fractional DPI.
        p.setRenderHint(QPainter::TextAntialiasing);
        for (int i=0;i<3;++i) {
            p.save();
            p.translate(w*(i+.5)/3.,w*.09);
            p.scale(w/120.,w/120.);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(hot==i ? "#087bb9" : "#e4edf4"));
            p.drawEllipse(QPointF(),10.,10.);
            p.setPen(QPen(QColor(hot==i ? "#ffffff" : "#344e67"),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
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
        // Draw the compass behind the cube. Its north marker follows world +Y.
        const auto right=current.rotatedVector({1,0,0});
        const double angle=qAtan2(right.y(),right.x());
        if (options.compass) {
            auto ring=[&](double a,double radius) {
                return QPointF(w*(.5+.425*radius*std::sin(a)),w*(.716-.184*radius*std::cos(a)));
            };
            const QRectF rim(w*.075,w*.532,w*.85,w*.368);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#486279"),w*.043));
            p.drawEllipse(rim);
            p.setPen(QPen(QColor("#d9e6ef"),w*.033));
            p.drawEllipse(rim);
            p.setPen(QPen(QColor("#526d82"),1.));
            for (int k=0;k<48;++k) {
                double a=angle+qDegreesToRadians(k*7.5);
                p.drawLine(ring(a,k%3 ? .978 : .947),ring(a,1.023));
            }
        }

        const auto grid=cells();
        // Nine hit regions per face, but only ONE quad is painted. No borders
        // between hit regions, even at non-integral scale factors.
        p.setPen(Qt::NoPen);
        for (int i=0;i+8<grid.size();i+=9) {
            QPolygonF face{grid[i].polygon[0],grid[i+6].polygon[1],
                           grid[i+8].polygon[2],grid[i+2].polygon[3]};
            const auto axis=grid[i].face/2;
            const QColor tint(axis==2 ? "#f4f8fc" : axis==1 ? "#c8d8e6" : "#91abc3");
            QLinearGradient gradient(face.boundingRect().topLeft(),face.boundingRect().bottomRight());
            gradient.setColorAt(0,tint.lighter(material?116:104));
            gradient.setColorAt(1,tint.darker(material?120:106));
            p.setBrush(gradient);
            p.drawPolygon(face);
        }
        if (!hover.isNull()) {
            p.setBrush(QColor("#65c7ff"));
            for (const auto& t:grid) if (t.direction==hover) p.drawPolygon(t.polygon);
        }
        p.setPen(QColor("#182f44"));
        if (options.showLabels) {
            for (const auto& t:grid) if (t.label) {
                const auto value=options.faceLabels.value(t.face,ViewCubeLabels::label(t.face,english));
                const QColor ink(t.direction==hover ? "#00213a" :
                                 whiteBackground ? "#10273b" : "#182f44");
                labels.draw(p,t.face,t.polygon,w*.201*1.2,value,ink);
            }
        }
        // Keep cardinal labels legible when a rear marker crosses a face.
        if (options.compass) {
            const auto names=QString::fromUtf8(english?"NESW":"北东南西");
            for (int i=0;i<4;++i) {
                const double a=angle+qDegreesToRadians(i*90.);
                const auto pos=QPointF(w*(.5+.437*std::sin(a)),w*(.716-.202*std::cos(a)));
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(i==0 ? "#b63c33" : "#435f76"));
                p.drawEllipse(pos,w*.057,w*.057);
                QFont small=f;
                small.setPixelSize(qMax(8,qRound(w*.077)));
                p.setFont(small);
                p.setPen(Qt::white);
                p.drawText(QRectF(pos.x()-w*.06,pos.y()-w*.06,w*.12,w*.12),Qt::AlignCenter,names.mid(i,1));
            }
        }
        p.end();
        return image;
    }

private:
    mutable ViewCubeLabels labels;
    QVariantAnimation animation;
    QQuaternion current,start,from,target;
    int hot=-1;
    QPointF origin;
    QVector3D hover;
    bool active=false,pressed=false,dragging=false,fitAfter=false;
};
}
