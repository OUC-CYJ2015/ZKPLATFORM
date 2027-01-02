#pragma once
#include "ClassicChrome_p.h"
#include <QIcon>
#include <QPainter>
#include <QPainterPath>

namespace RibbonIcons {
enum class Shape {
    Plan, Section, Cube, Example, Close, Tile, Cascade, Sync, Target, Filter,
    Fit, Zoom, Mouse, Parallel, Bookmark, Sun, Moon, Sky, Cloud, Quality, Background,
    Translate, Rename, Exit, SaveAs, Graphics
};

// Logical 24-unit artboard. Render each density directly to keep diagonals sharp.
inline QIcon make(Shape shape,bool dark)
{
    QIcon icon;
    const auto t=ClassicChrome::palette(dark);
    const QColor ink(t.text), accent(t.accent);
    for (int px:{16,20,24,28,32,40,48,56,64,96}) {
        QPixmap image(px,px);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.scale(px/24.,px/24.);
        p.setRenderHint(QPainter::Antialiasing);
        auto pen=[&](QColor color) {
            p.setPen(QPen(color,px<=20?1.8:1.45,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        };
        auto line=[&](QPolygonF pts){ p.drawPolyline(pts); };
        pen(ink);
        switch (shape) {
        case Shape::Plan:
            p.drawRect(3,4,18,16); line({{10,4},{10,13},{3,13}});
            pen(accent); line({{14,20},{14,13},{21,13}}); break;
        case Shape::Section:
            line({{3,19},{3,11},{9,6},{16,12},{21,9},{21,19},{3,19}});
            pen(accent); p.drawLine(12,3,12,21); line({{8,3},{12,3},{12,6}}); break;
        case Shape::Example:
        case Shape::Cube:
            line({{3,7},{12,2},{21,7},{21,17},{12,22},{3,17},{3,7}});
            pen(accent); line({{3,7},{12,12},{21,7}}); p.drawLine(12,12,12,22);
            if (shape==Shape::Example) p.drawLine(7,5,16,10);
            break;
        case Shape::Close:
            p.drawRect(3,4,18,16); pen(accent); p.drawLine(9,9,15,15); p.drawLine(15,9,9,15); break;
        case Shape::Tile:
            p.drawRect(2,4,20,16); p.drawLine(12,4,12,20); pen(accent); p.drawLine(12,12,22,12); break;
        case Shape::Cascade:
            line({{7,15},{3,15},{3,3},{17,3},{17,8}}); pen(accent); p.drawRect(7,8,14,13); break;
        case Shape::Sync:
            line({{3,15},{6,19},{17,19},{21,15},{21,11}}); line({{17,14},{21,10},{23,15}});
            pen(accent); line({{21,8},{17,5},{7,5},{3,9},{3,12}}); line({{1,9},{3,13},{7,10}}); break;
        case Shape::Target:
            p.drawEllipse(5,5,14,14); pen(accent);
            for (int i=0;i<4;++i) { p.drawLine(12,2,12,8); p.translate(12,12); p.rotate(90); p.translate(-12,-12); }
            break;
        case Shape::Filter:
            line({{2,4},{22,4},{14,13},{14,19},{10,21},{10,13},{2,4}}); pen(accent); p.drawLine(8,8,16,8); break;
        case Shape::Fit:
            for (int i=0;i<4;++i) { line({{3,9},{3,3},{9,3}}); p.translate(12,12); p.rotate(90); p.translate(-12,-12); }
            pen(accent); p.drawRect(8,8,8,8); break;
        case Shape::Zoom:
            p.drawEllipse(3,3,13,13); p.drawLine(14,14,21,21); pen(accent); p.drawRect(7,7,5,5); break;
        case Shape::Mouse:
            p.drawRoundedRect(5,2,14,20,7,7); pen(accent); p.drawLine(12,6,12,10); break;
        case Shape::Parallel:
            line({{3,16},{8,6},{21,6},{16,16},{3,16}}); pen(accent); p.drawLine(3,20,16,20); break;
        case Shape::Bookmark:
            line({{6,21},{6,3},{18,3},{18,21},{12,16},{6,21}}); pen(accent); p.drawLine(9,8,15,8); break;
        case Shape::Sun:
        case Shape::Sky:
            p.drawEllipse(7,7,10,10); pen(accent);
            for (int i=0;i<8;++i) { p.drawLine(12,2,12,4); p.translate(12,12); p.rotate(45); p.translate(-12,-12); }
            if (shape==Shape::Sky) p.drawLine(2,18,22,18);
            break;
        case Shape::Moon: {
            QPainterPath path;
            path.moveTo(10,3); path.cubicTo(6,11,13,18,21,14); path.cubicTo(16,28,-3,17,10,3);
            p.drawPath(path); pen(accent); p.drawLine(17,3,17,9); p.drawLine(14,6,20,6); break;
        }
        case Shape::Cloud: {
            QPainterPath path;
            path.moveTo(6,18); path.cubicTo(0,18,1,10,6,10); path.cubicTo(7,2,17,2,18,10);
            path.cubicTo(23,10,24,18,18,18); path.closeSubpath(); p.drawPath(path); break;
        }
        case Shape::Background:
            p.drawRect(2,4,20,16); pen(accent); line({{3,18},{9,11},{13,15},{17,11},{21,16}});
            p.drawEllipse(14,7,3,3); break;
        case Shape::Quality:
            for (int i=0;i<4;++i) { if (i==2) pen(accent); p.drawRect(3+5*i,16-4*i,3,4+4*i); } break;
        case Shape::Translate:
            line({{2,19},{9,12},{15,18}}); pen(accent); line({{8,10},{15,3},{22,10}});
            line({{17,16},{21,12},{21,17}}); break;
        case Shape::Rename:
            line({{3,7},{3,4},{15,4},{15,7}}); p.drawLine(9,4,9,19); p.drawLine(5,19,12,19);
            pen(accent); line({{14,21},{15,17},{21,10},{23,12},{17,20},{14,21}}); break;
        case Shape::Exit:
            line({{13,4},{4,4},{4,20},{13,20}}); pen(accent); p.drawLine(10,12,22,12); line({{17,7},{22,12},{17,17}}); break;
        case Shape::SaveAs:
            line({{11,21},{3,21},{3,3},{16,3},{20,7},{20,9}}); p.drawRect(7,3,8,6);
            pen(accent); line({{13,21},{14,17},{20,11},{23,14},{17,20},{13,21}}); break;
        case Shape::Graphics:
            p.drawRect(2,4,20,13); p.drawLine(12,17,12,21); p.drawLine(7,21,17,21);
            pen(accent); line({{5,12},{9,8},{13,13},{18,8}}); break;
        }
        p.end();
        icon.addPixmap(image);
    }
    return icon;
}
}
