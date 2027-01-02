#include "ViewCubeWindow_p.h"
#include <QApplication>
#include <QDebug>

// Build as a standalone Qt Widgets executable with Platform/ZKRender on the include path.
int main(int argc,char** argv)
{
    QApplication app(argc,argv);
    QWindow host;
    ZKRender::ViewCubeWindow cube(&host);
    cube.resize(168,168);
    cube.options.compass=false;
    QImage sheet(6*336,3*336,QImage::Format_ARGB32_Premultiplied);
    sheet.fill(Qt::white);
    QPainter preview(&sheet);
    for (int face=0;face<6;++face) {
        QVector3D direction;
        direction[face/2]=face%2 ? 1 : -1;
        auto pose=ZKRender::Nav::standard(direction);
        for (bool en:{false,true}) {
            cube.english=en;
            for (double dpi:{1.,1.25,1.5,1.75,2.}) {
                QImage reference;
                for (int angle:{0,45,90,180,270}) {
                    cube.sync(pose*QQuaternion::fromAxisAndAngle(0,0,1,angle));
                    cube.options.showLabels=false;
                    const auto blank=cube.renderOverlay(dpi);
                    cube.options.showLabels=true;
                    const auto frame=cube.renderOverlay(dpi);
                    if (frame==blank || frame!=cube.renderOverlay(dpi)) return 1;
                    if (!angle) reference=frame.copy(QRect(65*dpi,69*dpi,38*dpi,38*dpi));
                    if (angle==180) {
                        const auto rolled=frame.copy(QRect(65*dpi,69*dpi,38*dpi,38*dpi));
                        int error=0;
                        for (int y=0;y<rolled.height();++y)
                            for (int x=0;x<rolled.width();++x)
                                error+=qAbs(qGray(reference.pixel(x,y))-qGray(rolled.pixel(x,y)));
                        if (error>rolled.width()*rolled.height()) return 2;
                    }
                    if (dpi==2 && !angle) preview.drawImage(QRect(face*336,en*336,336,336),frame);
                }
            }
        }
        cube.sync(ZKRender::Nav::standard({1,-1,1})*QQuaternion::fromAxisAndAngle(0,0,1,face*45));
        preview.drawImage(QRect(face*336,672,336,336),cube.renderOverlay(2));
    }
    preview.end();
    cube.resize(180,238);
    cube.options.compass=true;
    cube.options.animate=false;
    cube.sync(ZKRender::Nav::standard({1,-1,1}));
    cube.apply=[&](QQuaternion q){ cube.sync(q); };
    int homes=0;
    cube.home=[&]{++homes;};
    auto send=[&](QEvent::Type type,QPointF point) {
        QMouseEvent e(type,point,point,type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                      type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(&cube,&e);
    };
    auto click=[&](QPointF point) {
        send(QEvent::MouseButtonPress,point);
        send(QEvent::MouseButtonRelease,point);
    };
    click({15,15});
    click({70,15});
    send(QEvent::MouseButtonPress,{15,15});
    send(QEvent::MouseMove,{70,70});
    send(QEvent::MouseButtonRelease,{70,70});
    if (homes!=1) return 4;
    QQuaternion actual;
    cube.apply=[&](QQuaternion q){ actual=q; cube.sync(q); };
    const auto start=ZKRender::Nav::standard({1,-1,1});
    click({165,15});
    if (QVector3D::dotProduct(actual.rotatedVector({1,0,0}),start.rotatedVector({0,1,0}))<.9999) return 5;
    click({133,15});
    if (qAbs(QQuaternion::dotProduct(actual,start))<.9999) return 6;
    cube.sync({});
    click({90,119});
    if (actual.rotatedVector({0,0,1}).z()<.999) return 10;
    click({90,191});
    if (actual.rotatedVector({0,0,1}).y()>-.999) return 7;
    cube.sync(start);
    const QPointF bodyOffset(0,24.6);
    const ZKRender::ViewCubeCompass iso(start,180);
    const auto from=bodyOffset+iso.at(qDegreesToRadians(135.));
    const auto to=bodyOffset+iso.at(qDegreesToRadians(165.));
    send(QEvent::MouseButtonPress,from);
    send(QEvent::MouseMove,to);
    send(QEvent::MouseButtonRelease,to);
    const auto expected=QQuaternion::fromAxisAndAngle(0,0,1,30)*start;
    if (qAbs(QQuaternion::dotProduct(actual,expected))<.9999) return 8;
    // Exercise real input dispatch for every direction.
    int tested=0;
    for (int x=-1;x<=1;++x) for (int y=-1;y<=1;++y) for (int z=-1;z<=1;++z) {
        QVector3D d(x,y,z);
        if (d.isNull()) continue;
        const auto pose=ZKRender::Nav::standard(d);
        const auto cells=ZKRender::Nav::tiles(pose,{90,94.5},180*.176);
        for (const auto& tile:cells) if (tile.direction==d) {
            cube.sync(pose);
            actual={0,0,0,0};
            click(bodyOffset+(tile.polygon[0]+tile.polygon[2])*.5);
            if (qAbs(QQuaternion::dotProduct(actual,pose))<.9999) return 11;
            ++tested;
            break;
        }
    }
    if (tested!=26) return 12;
    const QPolygonF overlap{{0,0},{10,0},{10,10},{0,10}};
    const QList<ZKRender::Nav::Tile> tiles{{overlap,{1,0,0},0,true},
        {overlap,{1,1,0},0,false},{overlap,{1,1,1},0,false}};
    if (ZKRender::Nav::hit(tiles,{5,5})!=QVector3D(1,1,1)) return 13;
    qInfo()<<"26 directions, overlap priority, Home, roll and compass passed";
    // Menu input must not pass through to orbit or call Home on right click.
    cube.options.frameNames=QStringList{"WCS","UCS"};
    QString chosen;
    bool saved=false,parallel=false,settings=false;
    cube.options.requestFrame=[&](QString value){ chosen=value; };
    cube.options.saveHome=[&](bool save){ saved=save; };
    cube.options.parallel=[&]{return parallel;};
    cube.options.setParallel=[&](bool enabled){ parallel=enabled; };
    cube.options.settings=[&]{ settings=true; };
    cube.options.setCompass=[&](bool enabled){ cube.options.compass=enabled; };
    QQuaternion defined;
    cube.options.defineFrame=[&](QQuaternion q){defined=q;};
    cube.sync(start);
    click({90,225});
    auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
    if (!menu || menu->objectName()!="zk.cube.frames" || menu->actions().size()!=4) return 14;
    menu->actions().at(1)->trigger();
    menu->actions().last()->trigger();
    menu->close();
    if (chosen!="UCS" || qAbs(QQuaternion::dotProduct(defined,start))<.9999) return 15;
    cube.options.frameRotation=start;
    cube.sync(start);
    click({162,119});
    if (QVector3D::dotProduct(actual.rotatedVector({0,0,1}),start.rotatedVector({1,0,0}))<.9999) return 16;
    cube.options.frameRotation={};
    for (auto type:{QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
        QMouseEvent e(type,{90,95},{90,95},Qt::RightButton,
                      type==QEvent::MouseButtonPress?Qt::RightButton:Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(&cube,&e);
    }
    menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
    if (!menu || menu->objectName()!="zk.cube.context" || menu->actions().size()!=9) return 17;
    menu->actions().at(1)->trigger();
    if (!saved || homes!=1) return 18;
    menu->actions().at(2)->trigger();
    menu->actions().at(4)->trigger();
    menu->actions().at(7)->trigger();
    menu->actions().last()->trigger();
    if (saved || !parallel || cube.options.compass || !settings) return 19;
    menu->close();
    cube.options.compass=true;
    qInfo()<<"Frame popup, local UCS, context actions and event isolation passed";
    using ZKRender::ViewCubeCompass;
    int poses=0;
    for (int yaw=0;yaw<360;yaw+=5) for (int pitch=0;pitch<=180;pitch+=5)
        for (int roll:{0,45,90,180}) {
            const auto q=QQuaternion::fromAxisAndAngle(0,0,1,yaw)*
                         QQuaternion::fromAxisAndAngle(1,0,0,pitch)*
                         QQuaternion::fromAxisAndAngle(0,0,1,roll);
            const ViewCubeCompass ring(q,180);
            // Independently project the physical bottom corners and derive
            // the ring anchors from the base, without using the compass axes.
            const auto inv=q.conjugated();
            auto project=[&](QVector3D v) {
                auto point=inv.rotatedVector(v);
                return QPointF(90.+point.x(),94.5-point.y());
            };
            const double halfSide=180*.176;
            const auto bottom=(project({-31.68f,-31.68f,-31.68f})+
                               project({31.68f,31.68f,-31.68f}))*.5;
            const auto down=project({0,0,-5.58f})-QPointF(90.,94.5);
            if (ring.length(bottom+down-ring.center)>.001) return 26;
            const auto silhouette=ring.silhouette();
            for (int k=0;k<24;++k) {
                const auto a=qDegreesToRadians(15.*k);
                const auto radius=180*.412;
                const auto p=project({float(radius*std::sin(a)),float(radius*std::cos(a)),-37.26f});
                if (ring.length(p-ring.at(a))>.001) return 27;
                if (silhouette.containsPoint(p,Qt::OddEvenFill) && ring.hit(p)) return 28;
            }
            for (const auto& tile:ring.tiles()) {
                if (!tile.label) continue;
                const auto& poly=tile.polygon;
                const auto u=poly[1]-poly[0],v=poly[3]-poly[0];
                const double side=1.2*halfSide;
                const double visibility=qAbs(ring.cross(u,v))/(side*side);
                if (visibility<=.16) continue;
                const auto axes=ZKRender::ViewCubeLabels::faceAxes(u,v,side,visibility);
                const auto x=axes.map(QPointF(1,0)),y=axes.map(QPointF(0,1));
                if (ring.cross(x,y)<=0 || x.x()<0) return 29;
                if (visibility>.99999) {
                    if (ring.length(x-QPointF(side,0))>.001 || ring.length(y-QPointF(0,side))>.001) return 30;
                } else {
                    auto matches=[&](QPointF a,QPointF b){
                        return qMin(ring.length(a-b),ring.length(a+b))<.001;
                    };
                    if (!((matches(x,u)&&matches(y,v))||(matches(x,v)&&matches(y,u)))) return 31;
                }
            }
            for (int i=0;i<4;++i) {
                const auto a=qDegreesToRadians(90.*i);
                const auto anchor=ring.at(a);
                if (ring.length((anchor+ring.at(a+qDegreesToRadians(180.)))*.5-ring.center)>.001) return 21;
                if ((pitch==0 || pitch==180) &&
                    (ring.length(ring.center-ring.cube)>.001 ||
                     qAbs(ring.length(anchor-ring.cube)-180*ring.radius)>.001)) return 22;
                if (ring.opacity(i)>0 && (ring.clearance(ring.marker(i))<ring.badge ||
                    !QRectF(9,9,162,169).contains(ring.marker(i)))) { qInfo()<<yaw<<pitch<<roll<<ring.marker(i)<<ring.clearance(ring.marker(i)); return 23; }
                if (qAbs(ring.det)>=.12 &&
                    ring.length(ring.dragVector(anchor)-QPointF(std::sin(a),-std::cos(a)))>.001) return 24;
            }
            ++poses;
        }
    qInfo()<<poses<<"compass poses passed";
    cube.options.compassHoverOnly=true;
    cube.sync({});
    const auto hidden=cube.renderOverlay(1);
    QEnterEvent enter({90,119},{90,119},{90,119});
    QApplication::sendEvent(&cube,&enter);
    if (cube.renderOverlay(1)==hidden) return 25;
    cube.options.compassHoverOnly=false;
    if (argc>3) {
        cube.resize(240,301);
        cube.english=false;
        cube.whiteBackground=false;
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(&cube,&leave);
        QImage pair(1200,602,QImage::Format_ARGB32_Premultiplied);
        pair.fill(QColor("#222830"));
        QPainter outPair(&pair);
        for (int i=0;i<2;++i) {
            cube.sync(i?ZKRender::Nav::standard({-1,1,-1}):start);
            outPair.drawImage(QRect(60+i*600,0,480,602),cube.renderOverlay(2));
        }
        outPair.end();
        if (!pair.save(argv[3])) return 32;
    }
    cube.resize(180,238);
    QImage views(1080,952,QImage::Format_ARGB32_Premultiplied);
    QPainter out(&views);
    const QQuaternion examples[]={start,{},ZKRender::Nav::standard({0,-1,0}),
        ZKRender::Nav::standard({0,0,-1}),ZKRender::Nav::standard({-1,1,-1}),
        start*QQuaternion::fromAxisAndAngle(0,0,1,45)};
    for (int i=0;i<6;++i) {
        cube.whiteBackground=i<3;
        cube.english=i%2;
        cube.sync(examples[i]);
        const QRect region(i%3*360,i/3*476,360,476);
        out.fillRect(region,i<3?QColor("#f3f6fa"):QColor("#1a2534"));
        send(QEvent::MouseMove,{90,15});
        out.drawImage(region,cube.renderOverlay(2));
    }
    out.end();
    if (argc>2 && !views.save(argv[2])) return 9;
    if (argc>1 && !sheet.save(argv[1])) return 3;
    qInfo()<<"300 face, language, scale and roll cases passed";
}
