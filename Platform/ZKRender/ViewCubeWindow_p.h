#pragma once

#include "Navigation_p.h"
#include "ViewCubeIcons_p.h"
#include <QToolTip>
#include <QHelpEvent>
#include <QMenu>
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
        fade.setDuration(120);
        connect(&fade,&QVariantAnimation::valueChanged,this,[this]{ update(); });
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
        const int extra=options.showFrame?26:0;
        const int w=qMin(side,qMax(1,extent-16-extra-16));
        const int h=(options.compass?w:w*88/100)+extra+qCeil(top(w));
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
        if (!options.animate) {
            apply(target);
            if (fitAfter && options.fit && fit) fit();
            return;
        }
        animation.setDuration(qBound(300,options.durationMs,500));
        animation.start();
    }

private:
    static qreal top(int w) { return qMax(0.,30.-.17*w); }
    QQuaternion basis() const {
        return options.frameRotation.isNull()?QQuaternion():options.frameRotation.normalized();
    }
    QQuaternion local() const { return basis().conjugated()*current; }
    QList<Nav::Tile> cells() const {
        return Nav::tiles(local(),{width()*.5,width()*.525},width()*.201);
    }
    QPointF body(QPointF pos) const { return pos-QPointF(0,top(width())); }
    double azimuth() const {
        const auto right=local().rotatedVector({1,0,0});
        return qAtan2(right.y(),right.x());
    }
    QPointF marker(int i) const {
        const auto a=azimuth()+qDegreesToRadians(i*90.);
        return {width()*(.5+.437*std::sin(a)),width()*(.716-.202*std::cos(a))};
    }
    bool visibleMarker(int i) const {
        const auto pos=marker(i);
        for (const auto& tile:cells()) {
            if (tile.polygon.containsPoint(pos,Qt::OddEvenFill)) return false;
            for (int k=0;k<4;++k) {
                const auto a=tile.polygon[k], d=tile.polygon[(k+1)%4]-a;
                const auto t=qBound(0.,QPointF::dotProduct(pos-a,d)/
                                    qMax(1.e-10,QPointF::dotProduct(d,d)),1.);
                if (QLineF(pos,a+t*d).length()<width()*.061) return false;
            }
        }
        return true;
    }
    QPointF radial(QPointF pos) const {
        return {(pos.x()/width()-.5)/.425,(body(pos).y()/width()-.716)/.184};
    }
    int control(QPointF pos) const {
        using namespace Icons;
        for (int i=Home;i<=Frame;++i)
            if ((i!=Frame || options.showFrame) && rectFor(i).contains(pos)) return i;
        const auto point=body(pos);
        if (options.compass)
            for (int i=0;i<4;++i)
                if (QLineF(point,marker(i)).length()<=width()*.06 && visibleMarker(i)) return North+i;
        if (!Nav::hit(cells(),point).isNull()) return Cube;
        const auto r=radial(pos);
        return options.compass && qAbs(std::hypot(r.x(),r.y())-1.)<.13 ? Ring : None;
    }
    QRectF rectFor(int i) const { return Icons::rect(i,width(),height()); }
    bool canSwitch() const { return options.requestFrame && !options.frameNames.isEmpty(); }

    bool event(QEvent* e) override
    {
        switch (e->type()) {
#if QT_VERSION >= QT_VERSION_CHECK(6,6,0)
        case QEvent::DevicePixelRatioChange: update(); break;
#endif
        case QEvent::ToolTip: {
            auto* help=static_cast<QHelpEvent*>(e);
            const auto i=control(help->pos());
            const QStringList tips=english ?
                QStringList{"Home","Rotate counterclockwise 90°","Rotate clockwise 90°",options.frameName} :
                QStringList{"返回主视图 (Home)","逆时针旋转 90°","顺时针旋转 90°",options.frameName};
            if (i>=0 && i<tips.size()) QToolTip::showText(help->globalPos(),tips[i]);
            return true;
        }
        case QEvent::Enter: active=true; update(); break;
        case QEvent::Leave: active=false; hover={}; hot=-1; fade.stop(); update(); break;
        case QEvent::UngrabMouse:
        case QEvent::FocusOut:
            if (pressed) { cancel(); update(); }
            break;
        case QEvent::Wheel: cancel(); break;
        case QEvent::Hide: fade.stop(); cancel(); break;
        default: break;
        }
        return QRasterWindow::event(e);
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        e->accept();
        cancel();
        if (e->button()!=Qt::LeftButton) return;
        origin=e->position();
        down=hot=control(origin);
        if (down<0 || (down==Icons::Frame && !canSwitch())) return;
        parent()->requestActivate();
        pressed=true;
        start=local();
        lastRadius=radial(origin);
        turn=0.;
        initialHit=Nav::hit(cells(),body(origin));
        update();
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        const auto pos=e->position();
        const int next=control(pos);
        if (hot!=next && next>=0 && next<=Icons::Frame && options.animate) {
            fade.stop(); fade.setStartValue(0.); fade.setEndValue(1.); fade.start();
        }
        hot=next;
        const auto delta=pos-origin;
        if (pressed && (dragging || delta.manhattanLength()>=QApplication::startDragDistance())) {
            if (!dragging && down>=Icons::Ring && started) started();
            dragging=true;
            if (down==Icons::Cube)
                apply(basis()*Nav::orbit(start,delta*(150./width()),options.upright));
            else if (down>=Icons::Ring) {
                const auto r=radial(pos);
                if (QPointF::dotProduct(r,r)>.04 && !lastRadius.isNull()) {
                    turn+=qRadiansToDegrees(qAtan2(lastRadius.x()*r.y()-lastRadius.y()*r.x(),
                                                   QPointF::dotProduct(lastRadius,r)));
                    apply(basis()*QQuaternion::fromAxisAndAngle(0,0,1,turn)*start);
                }
                lastRadius=QPointF::dotProduct(r,r)>.04 ? r : QPointF();
            }
            hover={};
        } else hover=hot==Icons::Cube ? Nav::hit(cells(),body(pos)) : QVector3D();
        setCursor(dragging ? Qt::ClosedHandCursor :
                  (hot>=0 && (hot!=Icons::Frame || canSwitch())) ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }

    void mouseReleaseEvent(QMouseEvent* e) override
    {
        using namespace Icons;
        if (!pressed || e->button()!=Qt::LeftButton) return;
        pressed=false;
        hot=control(e->position());
        update();
        setCursor(Qt::ArrowCursor);
        if (dragging) {
            dragging=false;
            if (down==Cube && options.snap)
                change(basis()*Nav::standard(Nav::nearest(local().rotatedVector({0,0,1}))),false);
            return;
        }
        if (hot!=down) return;
        if (down==Home) {
            if (started) started();
            if (home) home();
            return;
        }
        if (down==Frame) {
            if (!canSwitch()) return;
            QMenu menu;
            for (const auto& name:options.frameNames) {
                auto* item=menu.addAction(name);
                item->setCheckable(true);
                item->setChecked(name==options.frameName);
                connect(item,&QAction::triggered,this,[this,name]{
                    if (options.requestFrame) options.requestFrame(name);
                });
            }
            menu.exec(e->globalPosition().toPoint());
            return;
        }
        if (down==Ring) return;
        if (down==Cube && Nav::hit(cells(),body(e->position()))!=initialHit) return;
        if (started) started();
        if (down==Left || down==Right) {
            change(current*QQuaternion::fromAxisAndAngle(0,0,1,down==Left?-90:90),false);
        } else {
            const QVector3D directions[]={{0,1,0},{1,0,0},{0,-1,0},{-1,0,0}};
            change(basis()*Nav::standard(down==Cube ? initialHit : directions[down-North]),true);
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
        auto shape=footprint(logical,smoothWhite);
        // A native window mask also controls mouse routing. Include the hollow
        // centre of each arrow even before hover, on RGB and alpha backends.
        for (int i=0;i<=(options.showFrame?3:2);++i)
            shape+=rectFor(i).adjusted(1,1,-1,-1).toAlignedRect();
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
        for (int i=0;i<=(options.showFrame?3:2);++i) {
            const qreal level=fade.state()==QAbstractAnimation::Running ? fade.currentValue().toReal() : 1.;
#ifdef Q_OS_WIN
            // The opaque child must paint all newly exposed hit pixels.
            p.fillRect(rectFor(i).adjusted(1,1,-1,-1),
                       whiteBackground ? QColor("#f2f6fb") : QColor("#293f54"));
#endif
            Icons::draw(p,i,rectFor(i),whiteBackground,hot==i ? level : 0.,
                        pressed && !dragging && down==i && hot==i,options.frameName,canSwitch());
        }
        p.translate(0,top(w));
        const double angle=azimuth();
        if (options.compass) {
            auto ring=[&](double a,double radius) {
                return QPointF(w*(.5+.425*radius*std::sin(a)),w*(.716-.184*radius*std::cos(a)));
            };
            const QRectF rim(w*.075,w*.532,w*.85,w*.368);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#486279"),w*.043));
            p.drawEllipse(rim);
            p.setPen(QPen(QColor(hot==Icons::Ring?"#76c5ff":"#d9e6ef"),w*.033));
            p.drawEllipse(rim);
            p.setPen(QPen(QColor("#526d82"),1.));
            p.drawEllipse(rim.adjusted(w*.027,w*.014,-w*.027,-w*.014));
            for (int k=0;k<36;++k) {
                double a=angle+qDegreesToRadians(k*10.);
                p.drawLine(ring(a,k%9==0 ? .89 : k%3 ? .978 : .947),ring(a,1.023));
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
            const auto u=face[1]-face[0], v=face[3]-face[0];
            const auto point=[&](double a,double b){ return face[0]+a*u+b*v; };
            const auto id=grid[i+4].direction;
            QPolygonF inset;
            for (int k=0;k<4;++k) {
                const auto corner=face[k];
                const auto a=face[(k+1)%4]-corner,b=face[(k+3)%4]-corner;
                inset << corner+.05*(a+b);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(gradient);
            p.drawPolygon(face);
            for (int k=0;k<4;++k) {
                const int next=(k+1)%4;
                p.setBrush(face[k].y()+face[next].y()<w*1.05 ?
                           QColor(255,255,255,125) : QColor(48,79,110,65));
                p.drawPolygon(QPolygonF{face[k],face[next],inset[next],inset[k]});
            }
            const bool selected=QVector3D::dotProduct(local().rotatedVector({0,0,1}),id)>.99999f;
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(selected?"#2589eb":"#71879d"),selected?1.6:.8));
            p.drawPolygon(face);
            if (hover.isNull()) continue;
            for (int k=0;k<9;++k) {
                if (grid[i+k].direction!=hover) continue;
                const int a=k/3,b=k%3;
                const double x=a==2?1:0,y=b==2?1:0;
                const double dx=x?-.26:.26,dy=y?-.26:.26;
                QPolygonF area;
                if (a==1 && b==1) area=inset;
                else if (a==1) area={point(.1,y),point(.9,y),point(.9,y+dy*.4),point(.1,y+dy*.4)};
                else if (b==1) area={point(x,.1),point(x,.9),point(x+dx*.4,.9),point(x+dx*.4,.1)};
                else area={point(x,y),point(x+dx,y),point(x,y+dy)};
                p.setPen(QPen(QColor("#1886e1"),1.));
                p.setBrush(pressed ? QColor(32,138,230,190) : QColor(98,195,255,160));
                p.drawPolygon(area);
            }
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
        // Occluded markers must not cover labels or capture face clicks.
        if (options.compass) {
            const auto names=QString::fromUtf8(english?"NESW":"北东南西");
            for (int i=0;i<4;++i) {
                const double a=angle+qDegreesToRadians(i*90.);
                if (!visibleMarker(i)) continue;
                const auto pos=marker(i);
                if (i==0) {
                    p.save();
                    p.translate(pos);
                    p.rotate(qRadiansToDegrees(a));
                    p.setBrush(QColor("#cf4641"));
                    p.setPen(Qt::NoPen);
                    p.drawPolygon(QPolygonF{{-w*.04,0},{0,-w*.08},{w*.04,0}});
                    p.restore();
                }
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(hot==Icons::North+i ? "#087adb" : i==0 ? "#b63c33" : "#435f76"));
                p.drawEllipse(pos,w*.057,w*.057);
                QFont small=f;
                small.setPixelSize(qMax(8,qRound(w*.077)));
                p.setFont(small);
                p.setPen(Qt::white);
                p.drawText(QRectF(pos.x()-w*.06,pos.y()-w*.06,w*.12,w*.12),Qt::AlignCenter,names.mid(i,1));
            }
        }
        if (dragging && down>=Icons::Ring && down<=Icons::West) {
            p.setPen(QColor("#163453"));
            p.drawText(QRectF(0,w*.4,w,w*.2),Qt::AlignCenter,QString::number(turn,'f',1)+"°");
        }
        p.end();
        return image;
    }

private:
    mutable ViewCubeLabels labels;
    QVariantAnimation animation,fade;
    int down=-1;
    QPointF lastRadius;
    double turn=0;
    QVector3D initialHit;
    QQuaternion current,start,from,target;
    int hot=-1;
    QPointF origin;
    QVector3D hover;
    bool active=false,pressed=false,dragging=false,fitAfter=false;
};
}
