#pragma once
#include <QPainter>
#include <QPainterPath>

namespace ZKRender::Icons {
enum Control { None=-1, Home, Left, Right, Frame, Ring, North, East, South, West, Cube };

inline QRectF rect(int id,int w,int h)
{
    const qreal size=qMin(30.,w*.30);
    if (id==Frame) return {(w-76)*.5,h-25.,76,24};
    return {id==Home ? 0. : w-(id==Left ? 2*size+2 : size),0,size,size};
}

inline void draw(QPainter& p,int id,QRectF box,bool light,qreal hover,bool down,
                 const QString& name={},bool enabled=true)
{
    p.save();
    if (id==Frame) {
        p.setPen(QPen(QColor("#858993"),1.));
        p.setBrush(QColor(down?"#8795a7":hover>0?"#c8d4df":"#abafb8"));
        p.drawRoundedRect(box.adjusted(1,1,-1,-1),5,5);
        p.setPen(QColor("#4a4d54"));
        QFont font=p.font();
        font.setWeight(QFont::Normal);
        font.setPixelSize(14);
        p.setFont(font);
        p.drawText(box.adjusted(3,0,enabled?-19:-3,0),Qt::AlignCenter,
                   p.fontMetrics().elidedText(name,Qt::ElideRight,enabled?52:68));
        if (enabled) {
            p.translate(box.right()-14,box.center().y());
            p.setPen(QPen(QColor("#858993"),.7));
            p.setBrush(QColor("#c4c8cf"));
            p.drawPolygon(QPolygonF{{-6,-3},{6,-3},{0,3}});
        }
        p.restore();
        return;
    }
    const QColor normal(light?"#48647e":"#c5d7e8");
    const QColor active(light?"#087adb":"#65c4ff");
    const QColor ink=down ? QColor(Qt::white) : hover>0 ? active : normal;
    p.setPen(Qt::NoPen);
    if (down || hover>0) {
        QColor bg(down ? (light?"#176bb5":"#167ac6") : (light?"#dceeff":"#294b67"));
        bg.setAlphaF(down ? 1. : hover);
        p.setBrush(bg);
        p.drawRoundedRect(box.adjusted(1,1,-1,-1),5,5);
    }
    p.translate(box.center()+QPointF(0,down?1:0));
    p.setPen(QPen(ink,1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    if (id==Home) {
        p.setBrush(down ? QColor("#619fd2") : QColor("#aac8df"));
        p.drawPolygon(QPolygonF{{-7,-1},{0,-7},{7,-1},{7,8},{2,8},{2,2},{-2,2},{-2,8},{-7,8}});
        p.setBrush(ink);
        p.drawPolygon(QPolygonF{{-10,-1},{0,-10},{10,-1},{8,1},{0,-6},{-8,1}});
    } else {
        if (id==Right) p.scale(-1,1);
        p.setPen(QPen(ink,2.2,Qt::SolidLine,Qt::RoundCap));
        p.drawArc(QRectF(-7.5,-7.5,15,15),-95*16,265*16);
        p.setBrush(ink);
        p.setPen(Qt::NoPen);
        p.drawPolygon(QPolygonF{{-11,-4},{-4,-2},{-9,3}});
    }
    p.restore();
}
}
