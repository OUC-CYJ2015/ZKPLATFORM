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
    if (argc>1 && !sheet.save(argv[1])) return 3;
    qInfo()<<"300 face, language, scale and roll cases passed";
}
