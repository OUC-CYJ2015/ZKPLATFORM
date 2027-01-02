#pragma once

#include <QQuaternion>
#include <QPolygonF>
#include <QtMath>
#include <cmath>

namespace ZKRender::Nav
{
// Camera axes in world coordinates. X east, Y north, Z up.
// Local +Z points from the pivot towards the observer.
inline QQuaternion basis(QVector3D back, QVector3D up)
{
    back.normalize();
    const auto right = QVector3D::crossProduct(up,back).normalized();
    return QQuaternion::fromAxes(right,QVector3D::crossProduct(back,right),back).normalized();
}

inline QQuaternion standard(QVector3D back)
{
    if (back.isNull()) return {};
    const bool pole = back.x()==0 && back.y()==0;
    return basis(back,pole ? QVector3D(0,back.z()>0 ? 1 : -1,0) : QVector3D(0,0,1));
}

inline QVector3D nearest(QVector3D back)
{
    float best = -2;
    QVector3D result;
    for (int x=-1;x<=1;++x)
        for (int y=-1;y<=1;++y)
            for (int z=-1;z<=1;++z) {
                QVector3D d(x,y,z);
                if (d.isNull()) continue;
                const float score = QVector3D::dotProduct(back,d.normalized());
                if (score>best) { best=score; result=d; }
            }
    return result;
}

inline QQuaternion orbit(QQuaternion start, QPointF delta, bool upright)
{
    const auto yaw = QQuaternion::fromAxisAndAngle(0,0,1,float(-delta.x()));
    float pitch = float(-delta.y());
    if (upright) {
        const auto back = start.rotatedVector({0,0,1});
        if (qAbs(back.z())<.99999f) start=standard(back);
        const float elevation = qRadiansToDegrees(qAsin(qBound(-1.f,back.z(),1.f)));
        pitch = qBound(elevation-90.f,pitch,elevation+90.f);
    }
    return (yaw*start*QQuaternion::fromAxisAndAngle(1,0,0,pitch)).normalized();
}

inline QQuaternion interpolate(QQuaternion start, QQuaternion end, float t)
{
    t=qBound(0.f,t,1.f);
    return QQuaternion::slerp(start,end,t*t*(3-2*t)).normalized();
}

struct Tile {
    QPolygonF polygon;
    QVector3D direction;
    int face;
    bool label;
};

// Paint and hit-test the very same projected cells in logical pixels.
inline QList<Tile> tiles(QQuaternion pose, QPointF center, double radius)
{
    QList<Tile> result;
    const auto inv=pose.conjugated();
    constexpr double cuts[]={-1.,-.60,.60,1.};
    for (int axis=0;axis<3;++axis) for (int sign : {-1,1}) {
        QVector3D n;
        n[axis]=float(sign);
        if (inv.rotatedVector(n).z()<1.e-5f) continue;
        const int a=(axis+1)%3, b=(axis+2)%3;
        for (int i=0;i<3;++i) for (int j=0;j<3;++j) {
            auto project=[&](int u,int v) {
                auto p=n;
                p[a]=float(cuts[u]); p[b]=float(cuts[v]);
                p=inv.rotatedVector(p);
                return center+QPointF(p.x(),-p.y())*radius;
            };
            auto d=n;
            d[a]=float(i-1); d[b]=float(j-1);
            result.append(Tile{{project(i,j),project(i+1,j),project(i+1,j+1),project(i,j+1)},
                               d,axis*2+(sign>0),i==1 && j==1});
        }
    }
    return result;
}

inline QVector3D hit(const QList<Tile>& cells,QPointF point)
{
    QVector3D best;
    for (const auto& cell:cells) {
        if (cell.direction.lengthSquared()<=best.lengthSquared()) continue;
        bool contains=cell.polygon.containsPoint(point,Qt::OddEvenFill);
        for (int i=0;!contains && i<cell.polygon.size();++i) {
            const auto a=cell.polygon[i], edge=cell.polygon[(i+1)%cell.polygon.size()]-a;
            const auto len=QPointF::dotProduct(edge,edge);
            if (len<1.e-8) continue;
            const auto delta=point-a-edge*qBound(0.,QPointF::dotProduct(point-a,edge)/len,1.);
            contains=QPointF::dotProduct(delta,delta)<=.25;
        }
        if (contains) best=cell.direction;
    }
    return best;
}
}
