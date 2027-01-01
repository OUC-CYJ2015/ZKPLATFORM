#pragma once
#include <QRasterWindow>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

class CadPreview final : public QRasterWindow {
public:
    explicit CadPreview(QWindow* parent):QRasterWindow(parent) {
        setObjectName("zk.cad.preview");
        setFlags(Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus|Qt::FramelessWindowHint);
        auto f=format();
        f.setAlphaBufferSize(0);
        setFormat(f);
    }
    void display(QPointF a,QPointF b) {
        const QRect viewport(QPoint(),parent()->size());
        QPainterPath line;
        line.moveTo(a);
        line.lineTo(b);
        QPainterPathStroker pen;
        pen.setWidth(2);
        pen.setDashPattern(Qt::DashLine);
        QRegion mask(pen.createStroke(line).toFillPolygon().toPolygon(),Qt::WindingFill);
        mask+=QRect(b.toPoint()-QPoint(5,0),QSize(11,1));
        mask+=QRect(b.toPoint()-QPoint(0,5),QSize(1,11));
        mask&=viewport;
        if (mask.isEmpty()) { hide(); return; }
        const auto bounds=mask.boundingRect();
        setGeometry(bounds);
        setMask(mask.translated(-bounds.topLeft()));
        show();
        update();
    }
private:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.fillRect(QRect(QPoint(),size()),QColor("#ffbf38"));
    }
};
