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
    const QColor normal(light?"#48647e":"#c5d7e8");
    const QColor active(light?"#087adb":"#65c4ff");
    const QColor ink=down ? QColor(Qt::white) : hover>0 ? active : normal;
    p.setPen(Qt::NoPen);
    if (down || hover>0 || id==Frame) {
        QColor bg(down ? (light?"#176bb5":"#167ac6") : (light?"#dceeff":"#294b67"));
        bg.setAlphaF(down ? 1. : qMax(id==Frame?.80:0.,hover));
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
    } else if (id==Frame) {
        QFont font=p.font();
        font.setPixelSize(11);
        p.setFont(font);
        p.drawText(QRectF(-14,-11,enabled?36:48,22),Qt::AlignCenter,
                   p.fontMetrics().elidedText(name,Qt::ElideRight,enabled?36:48));
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        if (enabled) p.drawPolygon(QPolygonF{{24,-2},{32,-2},{28,3}});
        p.translate(-24,2);
        p.setPen(QPen(QColor("#e14b44"),2)); p.drawLine(0,0,7,3);
        p.setPen(QPen(QColor("#31a66a"),2)); p.drawLine(0,0,-6,4);
        p.setPen(QPen(QColor("#428bf1"),2)); p.drawLine(0,0,0,-9);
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
