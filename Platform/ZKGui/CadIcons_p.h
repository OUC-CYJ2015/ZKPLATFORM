#pragma once
#include <QIcon>
#include <QPainter>

namespace CadIcons {
enum Shape { Line, Polyline, Snap, Settings, Ortho, Finish, Back, Cancel, Measure, RectangleShape, Circle, ThreePoint, ArcThrough, ArcCenter };
inline QIcon make(Shape shape,bool dark)
{
    QIcon icon;
    for (int size:{16,24,32,48,64,96}) {
        QPixmap image(size,size);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(size/32.,size/32.);
        const QColor ink(dark?"#94dcff":"#12578d");
        const QColor accent(dark?"#ffcf75":"#ac4d08");
        p.setPen(QPen(ink,2.4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        auto node=[&](int x,int y){p.fillRect(x-3,y-3,6,6,accent);};
        switch (shape) {
        case RectangleShape:
            p.drawRect(5,8,22,16); node(5,8); node(27,24); break;
        case Circle:
            p.drawEllipse(4,4,24,24); p.drawLine(16,16,28,16); node(16,16); break;
        case ThreePoint:
            p.drawEllipse(4,4,24,24); node(16,4); node(6,22); node(26,22); break;
        case ArcThrough:
            p.drawArc(5,9,22,22,0,180*16); node(5,20); node(16,9); node(27,20); break;
        case ArcCenter:
            p.drawArc(-14,6,40,40,0,90*16); p.drawLine(6,26,26,26);
            node(6,26); node(26,26); node(6,6); break;
        case Line:
            p.drawLine(5,26,26,5); node(5,26); node(26,5); break;
        case Polyline:
            p.drawPolyline(QPolygon{{5,24},{11,7},{21,21},{27,6}});
            node(5,24); node(11,7); node(21,21); node(27,6); break;
        case Snap:
            p.drawEllipse(7,7,18,18); p.drawLine(3,16,29,16); p.drawLine(16,3,16,29); node(16,16); break;
        case Settings:
            for (int i=0;i<3;++i) { p.drawLine(4,7+i*9,28,7+i*9); node(i==1?22:10,7+i*9); }
            break;
        case Ortho:
            p.drawPolyline(QPolygon{{6,4},{6,26},{28,26}});
            p.setPen(QPen(accent,2)); p.drawPolyline(QPolygon{{6,17},{15,17},{15,26}}); break;
        case Finish:
            p.setPen(QPen(QColor(dark?"#61e5b3":"#007656"),3));
            p.drawPolyline(QPolygon{{4,17},{13,25},{28,7}}); break;
        case Back:
            p.drawPolyline(QPolygon{{12,5},{4,13},{12,21}});
            p.drawLine(4,13,21,13); p.drawArc(14,13,14,14,-90*16,180*16); break;
        case Cancel:
            p.setPen(QPen(QColor(dark?"#ff9898":"#bd3232"),3));
            p.drawLine(6,6,26,26); p.drawLine(6,26,26,6); break;
        case Measure:
            p.translate(16,16); p.rotate(-40);
            p.drawRect(-13,-5,26,10);
            for (int x=-8;x<=8;x+=4) p.drawLine(x,-5,x,x%8?0:2);
            break;
        }
        p.end();
        icon.addPixmap(image);
    }
    return icon;
}
}
