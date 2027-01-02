#pragma once

#include "Navigation_p.h"
#include "ViewCubeCompass_p.h"
#include <QTimer>
#include "ViewCubeIcons_p.h"
#include <QToolTip>
#include <QHelpEvent>
#include <QMenu>
#include <QPointer>
#include <QContextMenuEvent>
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
        host->installEventFilter(this);
        shortcutDelay.setSingleShot(true);
        shortcutDelay.setInterval(320);
        connect(&shortcutDelay,&QTimer::timeout,this,[this] {
            if (!active && !pressed) showShortcuts(false);
        });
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
        leaveDelay.setSingleShot(true);
        leaveDelay.setInterval(280);
        connect(&leaveDelay,&QTimer::timeout,this,[this]{ revealCompass(false); });
        compassFade.setDuration(140);
        connect(&compassFade,&QVariantAnimation::valueChanged,this,[this](const QVariant& v){
            reveal=v.toReal();
            update();
        });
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
        leaveDelay.stop();
        compassFade.stop();
        reveal=active?1.:0.;
        const int extent=qMin(parent()->width(),parent()->height());
        const int side=options.sizePercent ? 88+qBound(5,options.sizePercent,100) :
                       qBound(112,extent/5,168);
        const int extra=options.showFrame?26:0;
        int w=qMin(side,qMax(1,parent()->width()-16));
        auto heightFor=[&](int width) {
            return qCeil((options.compass ? 1.04 : .88)*width+top(width))+extra;
        };
        while (w>1 && heightFor(w)>parent()->height()-16) --w;
        const int h=heightFor(w);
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
        rightPress=false;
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
    qreal top(int w) const {
        // Oversized controls already have space between the two toolbar ends.
        return qMax(0.,30.-(options.compass?.03:.17)*w-qMax(0,w-180)*.4);
    }
    QQuaternion basis() const {
        return options.frameRotation.isNull()?QQuaternion():options.frameRotation.normalized();
    }
    QQuaternion local() const { return basis().conjugated()*current; }
    QList<Nav::Tile> cells() const {
        return ViewCubeCompass(local(),width()).tiles();
    }
    QPointF body(QPointF pos) const { return pos-QPointF(0,top(width())); }
    qreal compassAlpha() const {
        return !options.compass ? 0. : options.compassHoverOnly ? reveal : 1.;
    }
    void revealCompass(bool show) {
        leaveDelay.stop();
        if (!options.compass || !options.compassHoverOnly) return;
        compassFade.stop();
        compassFade.setStartValue(reveal);
        compassFade.setEndValue(show?1.:0.);
        compassFade.setDuration(options.animate?140:0);
        compassFade.start();
    }
    int control(QPointF pos) const {
        using namespace Icons;
        for (int i=Home;i<=Frame;++i)
            if ((i!=Frame || options.showFrame) && rectFor(i).contains(pos)) return i;
        const auto point=body(pos);
        if (!Nav::hit(cells(),point).isNull()) return Cube;
        if (compassAlpha()<=.05) return None;
        const ViewCubeCompass ring(local(),width());
        for (int i=0;i<4;++i)
            if (ring.opacity(i)>.25 && QLineF(point,ring.marker(i)).length()<=width()*ring.badge) return North+i;
        return ring.hit(point) ? Ring : None;
    }
    QRectF rectFor(int i) const { return Icons::rect(i,width(),height()); }
    bool canSwitch() const { return options.requestFrame && !options.frameNames.isEmpty(); }

    QPointer<QMenu> popup;
    void fillFrames(QMenu* menu) {
        for (const auto& name:options.frameNames) {
            auto* action=menu->addAction(name);
            action->setCheckable(true);
            action->setChecked(name==options.frameName);
            connect(action,&QAction::triggered,this,[this,name] {
                auto request=options.requestFrame;
                if (request) request(name);
            });
        }
        if (options.defineFrame) {
            menu->addSeparator();
            auto* define=menu->addAction(english?"Set UCS from current view":"按当前视图定义 UCS");
            connect(define,&QAction::triggered,this,[this] {
                auto define=options.defineFrame;
                if (define) define(current.normalized());
            });
        }
    }
    void openMenu(QPoint global,bool framesOnly) {
        if (popup && popup->isVisible()) return;
        cancel();
        auto* menu=new QMenu;
        popup=menu;
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->setObjectName(framesOnly?"zk.cube.frames":"zk.cube.context");
        connect(this,&QObject::destroyed,menu,&QMenu::close);
        if (framesOnly) fillFrames(menu);
        else {
            auto add=[this,menu](QString label,std::function<void()> fn) {
                auto* a=menu->addAction(label);
                a->setEnabled(bool(fn));
                if (fn) connect(a,&QAction::triggered,this,[fn]{fn();});
                return a;
            };
            add(english?"Go Home":"转到主视图",home);
            if (auto save=options.saveHome) {
                add(english?"Set current view as Home":"设置当前视图为主视图",[save]{save(true);});
                add(english?"Reset Home":"重置主视图",[save]{save(false);});
            }
            menu->addSeparator();
            if (auto project=options.setParallel) {
                for (bool ortho:{true,false}) {
                    auto* action=add(ortho?(english?"Orthographic":"平行投影"):(english?"Perspective":"透视投影"),
                                     [project,ortho]{project(ortho);});
                    action->setCheckable(true);
                    action->setChecked(options.parallel && options.parallel()==ortho);
                }
            }
            if (canSwitch()) fillFrames(menu->addMenu(english?"Coordinate system":"切换坐标系"));
            if (auto compass=options.setCompass) {
                auto* a=add(english?"Show compass":"显示罗盘",[compass,show=!options.compass]{compass(show);});
                a->setCheckable(true);
                a->setChecked(options.compass);
            }
            add(english?"ViewCube settings…":"ViewCube 设置…",options.settings);
        }
        menu->popup(global);
    }

    void showShortcuts(bool show) {
        shortcutDelay.stop();
        if (shortcuts==show) return;
        shortcuts=show;
        update();
    }
    bool buttonVisible(int id) const {
        return id==Icons::Frame ? options.showFrame : shortcuts || active || pressed;
    }
    // Inactive Windows RGB children must have no toolbar-shaped pixels.
    // Observe motion in the parent's uncovered gaps without consuming it.
    bool eventFilter(QObject* watched,QEvent* event) override {
        if (watched==parent() && isVisible() && !pressed) {
            if (event->type()==QEvent::MouseMove) {
                const auto* mouse=static_cast<QMouseEvent*>(event);
                if (mouse->buttons()==Qt::NoButton)
                    showShortcuts(geometry().contains(mouse->position().toPoint()));
            } else if (event->type()==QEvent::Leave && !active && shortcuts) {
                shortcutDelay.start();
            }
        }
        return false;
    }

    bool event(QEvent* e) override
    {
        switch (e->type()) {
#if QT_VERSION >= QT_VERSION_CHECK(6,6,0)
        case QEvent::DevicePixelRatioChange: update(); break;
#endif
        case QEvent::ContextMenu:
            e->accept();
            if (static_cast<QContextMenuEvent*>(e)->reason()==QContextMenuEvent::Keyboard)
                openMenu(mapToGlobal(QPoint(width()/2,height()/2)),false);
            return true;
        case QEvent::ToolTip: {
            auto* help=static_cast<QHelpEvent*>(e);
            const auto i=control(help->pos());
            const QStringList tips=english ?
                QStringList{"Home","Rotate counterclockwise 90°","Rotate clockwise 90°",options.frameName} :
                QStringList{"返回主视图 (Home)","逆时针旋转 90°","顺时针旋转 90°",options.frameName};
            if (i>=0 && i<tips.size()) QToolTip::showText(help->globalPos(),tips[i]);
            return true;
        }
        case QEvent::Enter: active=true; showShortcuts(true); revealCompass(true); update(); break;
        case QEvent::Leave: active=false; shortcutDelay.start(); if (!pressed && options.compass && options.compassHoverOnly) leaveDelay.start(); hover={}; hot=-1; fade.stop(); update(); break;
        case QEvent::UngrabMouse:
        case QEvent::FocusOut:
            if (pressed || rightPress) { cancel(); update(); }
            break;
        case QEvent::Wheel: cancel(); break;
        case QEvent::Hide: active=false; shortcuts=false; shortcutDelay.stop(); reveal=0.; leaveDelay.stop(); compassFade.stop(); if (popup) popup->close(); fade.stop(); cancel(); break;
        default: break;
        }
        return QRasterWindow::event(e);
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        e->accept();
        cancel();
        rightPress=e->button()==Qt::RightButton;
        if (e->button()!=Qt::LeftButton) return;
        lastPointer=origin=e->position();
        down=hot=control(origin);
        if (down<0 || (down==Icons::Frame && !canSwitch())) return;
        parent()->requestActivate();
        pressed=true;
        start=local();
        lastRadius=ViewCubeCompass(start,width()).dragVector(body(origin));
        turn=0.;
        initialHit=Nav::hit(cells(),body(origin));
        update();
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        e->accept();
        showShortcuts(true);
        movePointer(e->position());
    }

    void movePointer(QPointF pos)
    {
        lastPointer=pos;
        const int next=control(pos);
        if (hot!=next && next>=0 && next<=Icons::Frame && options.animate) {
            fade.stop(); fade.setStartValue(0.); fade.setEndValue(1.); fade.start();
        }
        hot=next;
        const auto delta=pos-origin;
        const bool compassDrag=down>=Icons::Ring && down<=Icons::West;
        const auto threshold=compassDrag ? qMin(4,QApplication::startDragDistance()) :
                                           QApplication::startDragDistance();
        if (pressed && (dragging || delta.manhattanLength()>=threshold)) {
            if (!dragging && down>=Icons::Ring && started) started();
            dragging=true;
            if (down==Icons::Cube)
                apply(basis()*Nav::orbit(start,delta*(150./width()),options.upright));
            else if (down>=Icons::Ring) {
                const ViewCubeCompass ring(start,width());
                const auto r=ring.dragVector(body(pos));
                if (qAbs(ring.det)<.12) {
                    turn=ring.edgeDrag(delta);
                    apply(basis()*QQuaternion::fromAxisAndAngle(0,0,1,turn)*start);
                } else if (QPointF::dotProduct(r,r)>.04 && !lastRadius.isNull()) {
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
        if (e->button()==Qt::RightButton) {
            e->accept();
            if (rightPress && QRectF(QPointF(),size()).contains(e->position()))
                openMenu(e->globalPosition().toPoint(),false);
            rightPress=false;
            return;
        }
        if (!pressed || e->button()!=Qt::LeftButton) return;
        // The final displacement can arrive only on button-up when native
        // mouse movement is compressed. Retain the press owner outside the rim.
        if (down>=Ring && down<=West && lastPointer!=e->position()) movePointer(e->position());
        pressed=false;
        if (!active) shortcutDelay.start();
        if (!active && options.compass && options.compassHoverOnly) leaveDelay.start();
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
            openMenu(e->globalPosition().toPoint(),true);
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
        const auto painting=current;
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
        // centre of each visible arrow, never the invisible backing plate.
        for (int i=0;i<=(options.showFrame?3:2);++i) {
            if (!buttonVisible(i)) continue;
            QPainterPath plate;
            plate.addRoundedRect(rectFor(i).adjusted(1,1,-1,-1),5,5);
            shape+=QRegion(plate.toFillPolygon().toPolygon());
        }
        if (!shape.isEmpty() && mask()!=shape) setMask(shape);
        QPainter painter(this);
#ifdef Q_OS_WIN
        // An RGB child has no destination alpha. Keep even antialiased
        // boundary pixels deterministic and dim only the visible footprint.
        painter.fillRect(QRect(QPoint(),size()),smoothWhite ? QColor(Qt::white) : QColor("#222830"));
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
        painter.end();
        paintedPose=painting;
        ++paintSerial;
    }

public:
    // Updated only after a real native paint, not by renderOverlay previews.
    quint64 paintSerial=0;
    QQuaternion paintedPose;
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
            if (!buttonVisible(i)) continue;
            const qreal level=fade.state()==QAbstractAnimation::Running ? fade.currentValue().toReal() : 1.;
#ifdef Q_OS_WIN
            // The opaque child must paint all newly exposed hit pixels.
            p.save();
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(whiteBackground ? "#f2f6fb" : "#293f54"));
            p.drawRoundedRect(rectFor(i).adjusted(1,1,-1,-1),5,5);
            p.restore();
#endif
            Icons::draw(p,i,rectFor(i),whiteBackground,hot==i ? level : 0.,
                        pressed && !dragging && down==i && hot==i,options.frameName,canSwitch());
        }
        p.translate(0,top(w));
        const qreal alpha=compassAlpha();
        const ViewCubeCompass ring(local(),w);
        QPainterPath annulus;
        if (alpha>0.) {
            annulus.setFillRule(Qt::OddEvenFill);
            annulus.addPolygon(ring.outline(1.+ring.band/ring.radius));
            annulus.addPolygon(ring.outline(1.-ring.band/ring.radius));
            p.save();
            p.setOpacity(alpha);
            const QColor rim(hot==Icons::Ring?"#7795ad":whiteBackground?"#b5b9bf":"#40454d");
            p.fillPath(annulus,rim);
            if (2*w*ring.band*qAbs(ring.det)<ring.minStroke) {
                p.setPen(QPen(rim,ring.minStroke,Qt::SolidLine,Qt::RoundCap));
                p.drawPolyline(ring.outline());
            }
            p.restore();
        }

        const auto grid=ring.tiles();
        // Nine hit regions per face, but only ONE quad is painted. No borders
        // between hit regions, even at non-integral scale factors.
        p.setPen(Qt::NoPen);
        for (int i=0;i+8<grid.size();i+=9) {
            QPolygonF face{grid[i].polygon[0],grid[i+6].polygon[1],
                           grid[i+8].polygon[2],grid[i+2].polygon[3]};
            const auto axis=grid[i].face/2;
            const QColor tint(axis==2 ? "#adafb1" : axis==1 ? "#a6a8ab" : "#a1a3a6");
            QLinearGradient gradient(face.boundingRect().topLeft(),face.boundingRect().bottomRight());
            gradient.setColorAt(0,tint.lighter(material?111:102));
            gradient.setColorAt(1,tint.darker(material?116:102));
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
            // Subtle corner panels identify the vertex targets without a
            // continuous bevel around each face.
            if (hover.isNull()) {
                p.setBrush(QColor(76,80,85,26));
                for (int corner=0;corner<4;++corner) {
                    const auto origin=face[corner];
                    if (QLineF(origin,ring.cube).length()>w*.11) continue;
                    const auto a=(face[(corner+1)%4]-origin)*.16;
                    const auto b=(face[(corner+3)%4]-origin)*.16;
                    p.drawPolygon(QPolygonF{origin,origin+a,origin+a+b,origin+b});
                }
            }
            const bool selected=QVector3D::dotProduct(local().rotatedVector({0,0,1}),id)>.99999f;
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(selected && active?"#2589eb":"#65696f"),selected && active?1.4:.65));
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
        // From underneath the base plane the forward arc passes in front
        // of the body. Composite only the overlap and keep text legible.
        if (alpha>0. && ring.det>0.) {
            p.save();
            QPainterPath box;
            box.addPolygon(ring.silhouette());
            p.setClipPath(box);
            p.setOpacity(alpha*qMin(1.,ring.det*5.)*.28);
            p.fillPath(annulus,QColor("#42464c"));
            p.restore();
        }
        if (options.showLabels) {
            QFont lettering=f;
            lettering.setFamilies({"SimSun","Songti SC","Noto Serif CJK SC","DejaVu Serif"});
            lettering.setWeight(QFont::Normal);
            p.setFont(lettering);
            for (const auto& t:grid) if (t.label) {
                const auto value=options.faceLabels.value(t.face,ViewCubeLabels::label(t.face,english));
                const QColor ink(t.direction==hover ? "#00213a" :
                                 whiteBackground ? "#363b40" : "#484d54");
                labels.draw(p,t.face,t.polygon,w*ViewCubeCompass::half*1.2,value,ink);
            }
        }

        if (alpha>0.) {
            const auto names=QString::fromUtf8(english?"NESW":"北东南西");
            for (int i=0;i<4;++i) {
                const auto opacity=ring.opacity(i);
                if (opacity<=0) continue;
                const auto pos=ring.marker(i);
                p.save();
                p.setOpacity(alpha*opacity);
                p.translate(pos);
                const auto tangent=ring.direction(qDegreesToRadians(90.*(i+1)));
                const auto radial=ring.direction(qDegreesToRadians(90.*i));
                if (qAbs(ring.det)>.25) {
                    auto x=tangent, y=radial;
                    if (x.x()<0) x=-x;
                    if (ring.cross(x,y)<0) y=-y;
                    p.setWorldTransform(QTransform(x.x(),x.y(),y.x(),y.y(),0,0),true);
                }
                QFont small=f;
                small.setFamilies({"SimSun","Songti SC","Noto Serif CJK SC","DejaVu Serif"});
                small.setPixelSize(qMax(10,qRound(w*.146)));
                small.setWeight(QFont::Normal);
                p.setFont(small);
                p.setPen(QColor(hot==Icons::North+i ? "#55baff" : whiteBackground?"#383c43":"#c0c1c3"));
                p.drawText(QRectF(-w*.14,-w*.14,w*.28,w*.28),Qt::AlignCenter,names.mid(i,1));
                p.restore();
            }
        }
        if (dragging && down>=Icons::Ring && down<=Icons::West) {
            p.setPen(whiteBackground?QColor("#163453"):QColor("#bcd6ed"));
            p.drawText(QRectF(0,-top(w),w,26),Qt::AlignCenter,QString::number(turn,'f',0)+"°");
        }
        p.end();
        return image;
    }

private:
    mutable ViewCubeLabels labels;
    QVariantAnimation animation,fade,compassFade;
    QTimer leaveDelay,shortcutDelay;
    bool shortcuts=false;
    qreal reveal=0.;
    bool rightPress=false;
    int down=-1;
    QPointF lastRadius;
    double turn=0;
    QVector3D initialHit;
    QQuaternion current,start,from,target;
    int hot=-1;
    QPointF origin,lastPointer;
    QVector3D hover;
    bool active=false,pressed=false,dragging=false,fitAfter=false;
};
}
