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
    cube.resize(180,270);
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
    click({90,93});
    if (actual.rotatedVector({0,0,1}).z()<.999) return 10;
    click({90,226});
    if (actual.rotatedVector({0,0,1}).y()>-.999) return 7;
    cube.sync(start);
    send(QEvent::MouseButtonPress,{90,226});
    send(QEvent::MouseMove,{166,201});
    send(QEvent::MouseButtonRelease,{166,201});
    if (qAbs(actual.rotatedVector({0,0,1}).z()-1./std::sqrt(3.))>.001) return 8;
    // Exercise real input dispatch for every direction.
    int tested=0;
    for (int x=-1;x<=1;++x) for (int y=-1;y<=1;++y) for (int z=-1;z<=1;++z) {
        QVector3D d(x,y,z);
        if (d.isNull()) continue;
        const auto pose=ZKRender::Nav::standard(d);
        const auto cells=ZKRender::Nav::tiles(pose,{90,94.5},180*.201);
        for (const auto& tile:cells) if (tile.direction==d) {
            cube.sync(pose);
            actual={0,0,0,0};
            click((tile.polygon[0]+tile.polygon[2])*.5);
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
    click({90,257});
    auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
    if (!menu || menu->objectName()!="zk.cube.frames" || menu->actions().size()!=4) return 14;
    menu->actions().at(1)->trigger();
    menu->actions().last()->trigger();
    menu->close();
    if (chosen!="UCS" || qAbs(QQuaternion::dotProduct(defined,start))<.9999) return 15;
    cube.options.frameRotation=start;
    cube.sync(start);
    click({166,201});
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
    QImage views(1440,540,QImage::Format_ARGB32_Premultiplied);
    QPainter out(&views);
    for (int i=0;i<4;++i) {
        cube.whiteBackground=i<2;
        cube.english=i%2;
        cube.sync(i%2?QQuaternion():start);
        const QRect region(i*360,0,360,540);
        out.fillRect(region,i<2?QColor("#f3f6fa"):QColor("#1a2534"));
        send(QEvent::MouseMove,i%2?QPointF(165,15):QPointF(15,15));
        out.drawImage(region,cube.renderOverlay(2));
    }
    out.end();
    if (argc>2 && !views.save(argv[2])) return 9;
    if (argc>1 && !sheet.save(argv[1])) return 3;
    qInfo()<<"300 face, language, scale and roll cases passed";
}
