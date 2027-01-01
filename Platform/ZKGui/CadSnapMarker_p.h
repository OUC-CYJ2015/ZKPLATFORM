#pragma once
#include "CadSnap.h"
#include <QVariant>
#include <optional>
#include <QFontMetrics>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QRasterWindow>
#include <QRegion>

// An opaque shaped child of the native Vulkan input surface. The opening in
// the glyph and the gap to the label leave the model visible.
class CadSnapMarker final : public QRasterWindow
{
public:
    explicit CadSnapMarker(QWindow* parent) : QRasterWindow(parent)
    {
        setObjectName("zk.snap.marker");
        setFlags(Qt::FramelessWindowHint|Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus);
        auto f=format();
        f.setAlphaBufferSize(0);
        setFormat(f);
    }
    void display(const ZKCad::SnapCandidate& hit,QElapsedTimer start,std::optional<QPoint> pointer={})
    {
        using ZKCad::SnapKind;
        const QRect viewport(QPoint(),parent()->size());
        const QPoint point(qRound(hit.x),qRound(hit.y));
        QPainterPath glyph;
        switch (hit.kind) {
        case SnapKind::Center:
            glyph.addEllipse(QPointF(),7,7);
            glyph.moveTo(-4,0); glyph.lineTo(4,0); glyph.moveTo(0,-4); glyph.lineTo(0,4);
            label=tr("圆心");
            break;
        case SnapKind::Quadrant:
            glyph.moveTo(0,-8); glyph.lineTo(8,0); glyph.lineTo(0,8); glyph.lineTo(-8,0); glyph.closeSubpath();
            label=tr("象限点");
            break;
        case SnapKind::Endpoint:
            glyph.addRect(-6,-6,12,12);
            label=tr("端点");
            break;
        case SnapKind::Midpoint:
            glyph.moveTo(0,-7); glyph.lineTo(-7,6); glyph.lineTo(7,6); glyph.closeSubpath();
            label=tr("中点");
            break;
        case SnapKind::Point:
            glyph.addEllipse(QPointF(),8,8);
            label=tr("独立点");
            break;
        case SnapKind::Intersection:
            label=tr("交点");
            break;
        }
        if (hit.kind==SnapKind::Point || hit.kind==SnapKind::Intersection) {
            glyph.moveTo(-5,-5); glyph.lineTo(5,5);
            glyph.moveTo(-5,5); glyph.lineTo(5,-5);
        }
        QPainterPathStroker stroke;
        stroke.setWidth(2.5);
        QRegion mask(stroke.createStroke(glyph).toFillPolygon().toPolygon(),Qt::WindingFill);
        mask.translate(point);
        const QFontMetrics fm(QGuiApplication::font());
        const int w=fm.horizontalAdvance(label)+14,h=fm.height()+8;
        if (viewport.width()<w || viewport.height()<h) { hide(); return; }
        const int x=point.x()+12+w<=viewport.width() ? point.x()+12 : point.x()-12-w;
        const int y=point.y()-h-10>=0 ? point.y()-h-10 : point.y()+10;
        tag=QRect(qBound(0,x,viewport.width()-w),qBound(0,y,viewport.height()-h),w,h);
        mask=(mask+tag).intersected(viewport);
        if (pointer) mask-=QRect(*pointer-QPoint(1,1),QSize(3,3));
        const auto bounds=mask.boundingRect();
        tag.translate(-bounds.topLeft());
        started=start;
        ++serial;
        setProperty("snapSerial",serial);
        setProperty("snapKind",int(hit.kind));
        setProperty("snapId",hit.id);
        setProperty("snapOther",hit.otherId);
        setProperty("snapText",label);
        setProperty("snapPosition",QPointF(hit.x,hit.y));
        setProperty("snapWorld",QVariantList{hit.world.x,hit.world.y,hit.world.z});
        setGeometry(bounds);
        setMask(mask.translated(-bounds.topLeft()));
        show();
        update();
    }
private:
    void paintEvent(QPaintEvent*) override
    {
        {
            QPainter painter(this);
            painter.fillRect(QRect(QPoint(),size()),QColor("#39f990"));
            painter.fillRect(tag,QColor("#075138"));
            painter.setFont(QGuiApplication::font());
            painter.setPen(Qt::white);
            painter.drawText(tag,Qt::AlignCenter,label);
        }
        if (painted!=serial) {
            painted=serial;
            setProperty("snapPaintMs",started.nsecsElapsed()/1.e6);
            setProperty("snapPaintSerial",painted);
        }
    }
    QElapsedTimer started;
    quint64 serial=0,painted=0;
    QString label;
    QRect tag;
};
