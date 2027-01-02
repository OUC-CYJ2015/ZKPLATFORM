#pragma once
#include <QRasterWindow>
#include <QPainter>
#include <QPainterPath>
#include <optional>
#include <QVariant>
#include <cmath>

class CadPreview final : public QRasterWindow {
public:
    explicit CadPreview(QWindow* parent, QColor color=QColor("#ffbf38")):QRasterWindow(parent),ink(color) {
        setObjectName("zk.cad.preview");
        setFlags(Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus|Qt::FramelessWindowHint);
        auto f=format();
        f.setAlphaBufferSize(ink.alpha()==255?0:8);
        setFormat(f);
    }
    void display(const QVector<QLineF>& fixed,std::optional<QLineF> moving,
                 std::optional<QPoint> pointer={}) {
        const QRect viewport(QPoint(),parent()->size());
        QRegion mask;
        // Rasterize each stroke independently. Joining disconnected dashes
        // into a single integer polygon can lose narrow runs at fractional DPI.
        auto stroke=[&](QLineF line) {
            QPainterPath path;
            path.moveTo(line.p1());
            path.lineTo(line.p2());
            QPainterPathStroker pen;
            pen.setWidth(3);
            pen.setCapStyle(Qt::SquareCap);
            mask+=QRegion(pen.createStroke(path).toFillPolygon().toPolygon());
        };
        for (auto line:fixed) stroke(line);
        if (moving) {
            const double length=moving->length();
            for (double i=0;i<length;i+=16)
                stroke({moving->pointAt(i/length),moving->pointAt(qMin(1.,(i+8)/length))});
            const auto b=moving->p2().toPoint();
            mask+=QRect(b-QPoint(10,1),QSize(21,3));
            mask+=QRect(b-QPoint(1,10),QSize(3,21));
        }
        // Keep the native child out of the pointer hotspot, even on snapped
        // points where the crosshair is displaced from the actual mouse.
        if (pointer) mask-=QRect(*pointer-QPoint(3,3),QSize(7,7));
        mask&=viewport;
        if (mask.isEmpty()) { hide(); return; }
        const auto bounds=mask.boundingRect();
        setGeometry(bounds);
        setMask(mask.translated(-bounds.topLeft()));
        if (!isVisible()) show();

        update();
    }
private:
    QColor ink;
    int paints=0;
    void paintEvent(QPaintEvent*) override {
        setProperty("paintCount",++paints);
        QPainter painter(this);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(QRect(QPoint(),size()),ink);
    }
};
