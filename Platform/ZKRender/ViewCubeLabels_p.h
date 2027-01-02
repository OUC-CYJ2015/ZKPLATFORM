#pragma once
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <array>
#include <cmath>

namespace ZKRender {
// One entry per visible face. Keep downsampled images for small raster windows.
class ViewCubeLabels
{
    struct Entry {
        QString text;
        QFont font;
        QColor ink;
        QSizeF extent;
        std::array<QImage,5> levels;

        const QImage& texture(const QString& value, QFont faceFont, QColor color, qreal pixels)
        {
            faceFont.setPixelSize(256);
            faceFont.setWeight(QFont::DemiBold);
            faceFont.setLetterSpacing(QFont::PercentageSpacing,106);
            if (text!=value || font!=faceFont || ink!=color) {
                text=value;
                font=faceFont;
                ink=color;
                QPainterPath path;
                path.addText(0,0,font,text);
                const QRectF bounds=path.boundingRect();
                levels={};
                levels[0]=QImage(512,512,QImage::Format_ARGB32_Premultiplied);
                levels[0].fill(Qt::transparent);
                if (!bounds.isEmpty()) {
                    QPainter raster(&levels[0]);
                    raster.setRenderHint(QPainter::Antialiasing);
                    raster.translate(256,256);
                    const qreal scale=qMin(490./bounds.width(),300./bounds.height());
                    extent=bounds.size()*(scale/512.);
                    raster.scale(scale,scale);
                    raster.translate(-bounds.center());
                    raster.fillPath(path,ink);
                }
            }
            size_t i=0;
            while (i+1<levels.size() && levels[i].width()>=2*pixels) {
                if (levels[i+1].isNull())
                    levels[i+1]=levels[i].scaledToWidth(levels[i].width()/2,Qt::SmoothTransformation);
                ++i;
            }
            return levels[i];
        }
    };
    std::array<Entry,6> entries;
public:
    static QString label(int face,bool english)
    {
        static const char* const zh[]={"左","右","前","后","下","上"};
        static const char* const en[]={"LEFT","RIGHT","FRONT","BACK","BOTTOM","TOP"};
        return QString::fromUtf8(english?en[face]:zh[face]);
    }

    // The projected quad already contains all foreshortening. Only rotate
    // its UVs by whole quarter turns so both glyph axes follow real edges.
    static QTransform faceAxes(QPointF u,QPointF v,double side,double visibility)
    {
        if (visibility>.99999) return QTransform::fromScale(side,side);
        const double a=std::hypot(u.x(),u.y()), b=std::hypot(v.x(),v.y());
        if (qAbs(u.y())*b>qAbs(v.y())*a+1.e-6*side*side) std::swap(u,v);
        if (u.x()<0) u=-u;
        if (u.x()*v.y()-u.y()*v.x()<0) v=-v;
        return QTransform(u.x(),u.y(),v.x(),v.y(),0.,0.);
    }

    void draw(QPainter& painter,int face,const QPolygonF& cell,qreal side,
              const QString& text,QColor ink)
    {
        if (text.isEmpty() || side<=0 || cell.size()!=4) return;
        const QPointF u=cell[1]-cell[0], v=cell[3]-cell[0];
        const qreal det=u.x()*v.y()-u.y()*v.x();
        const qreal visibility=qAbs(det)/(side*side);
        if (visibility<=.16) return;

        const auto axes=faceAxes(u,v,side,visibility);
        const QPointF center=(cell[0]+cell[2])*.5;
        const qreal pixels=side*painter.device()->devicePixelRatioF();
        const auto& image=entries[face].texture(text,painter.font(),ink,pixels);
        painter.save();
        painter.setOpacity(painter.opacity()*qMin(1.,(visibility-.16)/.24));
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        // Text stays inside the face hotspot, including during arbitrary rolls.
        painter.translate(center);
        painter.setWorldTransform(axes,true);
        const QSizeF extent=entries[face].extent;
        double span=qMax(extent.width(),extent.height());
        if (visibility>.99999) {
            // Bound upright text in the rotated square, including 45° roll.
            const double a=qAbs(u.x())/side, b=qAbs(u.y())/side;
            span=qMax(a*extent.width()+b*extent.height(),b*extent.width()+a*extent.height());
        }
        const qreal half=.48/qMax(.8,span);
        painter.drawImage(QRectF(-half,-half,2*half,2*half),image);
        painter.restore();
    }
};
}
