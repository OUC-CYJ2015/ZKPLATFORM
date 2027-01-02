#pragma once

#include "Navigation_p.h"
#include <array>
#include <algorithm>
#include <QQuaternion>
#include <QPolygonF>
#include <QLineF>
#include <QtMath>
#include <cmath>

namespace ZKRender {
// Coordinates in the same orthographic overlay as Nav::tiles. The camera's
// local +Z points towards the observer; screen Y increases downwards.
struct ViewCubeCompass
{
    static constexpr double half=.201;
    static constexpr double radius=(1.4142135623730951+.20)*half;
    static constexpr double drop=half+.028;
    static constexpr double gap=.014;
    QQuaternion pose;
    static constexpr double badge=.045;
    double w,det,depthE,depthN;
    QPointF cube,center,east,north,up;

    ViewCubeCompass(QQuaternion local,double width) : pose(local.normalized()),w(width),cube(.5*w,.525*w)
    {
        const auto inv=pose.conjugated();
        auto project=[&](QVector3D v) {
            const auto p=inv.rotatedVector(v);
            return QPointF(p.x(),-p.y());
        };
        const auto back=pose.rotatedVector({0,0,1});
        depthE=back.x();
        depthN=back.y();
        east=project({1,0,0});
        north=project({0,1,0});
        up=project({0,0,1});
        center=cube-up*(w*drop);
        det=cross(east,north);
    }
    QList<Nav::Tile> tiles() const { return Nav::tiles(pose,cube,w*half); }

    // Projected box = sum of the three projected axis segments. Walking
    // its six edges in angular order also covers edge-on and polar views.
    QPolygonF silhouette() const {
        std::array<QPointF,3> axes{east,north,up};
        for (auto& v:axes)
            if (v.y()<0 || (v.y()==0 && v.x()<0)) v=-v;
        std::sort(axes.begin(),axes.end(),[](auto a,auto b){
            return std::atan2(a.y(),a.x())<std::atan2(b.y(),b.x());
        });
        QPointF p=cube-(axes[0]+axes[1]+axes[2])*(w*half);
        QPolygonF result;
        result<<p;
        for (double sign:{1.,-1.}) for (auto v:axes) {
            p+=v*(sign*2*w*half);
            result<<p;
        }
        return result;
    }
    static double cross(QPointF a,QPointF b) { return a.x()*b.y()-a.y()*b.x(); }
    static double length(QPointF v) { return std::hypot(v.x(),v.y()); }
    QPointF direction(double angle) const {
        return east*std::sin(angle)+north*std::cos(angle);
    }
    QPointF at(double angle,double scale=1.) const {
        return center+direction(angle)*(w*radius*scale);
    }
    QPolygonF outline() const {
        QPolygonF points;
        points.reserve(97);
        for (int i=0;i<=96;++i) points<<at(qDegreesToRadians(i*3.75));
        return points;
    }
    // Test the six supporting lines of the projected cube. A hidden badge
    // must never intercept a face click, even when the ring is edge-on.
    double clearance(QPointF pos) const {
        double best=-w;
        for (const auto axis:{east,north,up}) {
            const auto len=length(axis);
            if (len<1.e-6) continue;
            const double bound=w*half*(qAbs(cross(axis,east))+qAbs(cross(axis,north))+qAbs(cross(axis,up)));
            best=qMax(best,(qAbs(cross(axis,pos-cube))-bound)/len);
        }
        return best/w;
    }
    QPointF marker(int i) const {
        const auto v=direction(qDegreesToRadians(i*90.));
        // Place the screen-facing badge along the outward normal of the
        // ellipse, with a bounded offset even at very low elevations.
        const auto tangent=direction(qDegreesToRadians((i+1)*90.));
        QPointF normal(-tangent.y(),tangent.x());
        if (QPointF::dotProduct(normal,v)<0) normal=-normal;
        const auto a=qDegreesToRadians(i*90.);
        const auto depth=depthE*std::sin(a)+depthN*std::cos(a);
        // At grazing incidence the two anchors collapse. Keep the near
        // badge outside the bottom edge and let the far badge be occluded.
        const auto blend=qBound(0.,qAbs(det)/.35,1.);
        const auto low=v-up*depth;
        const auto shift=blend*normal/qMax(.001,length(normal))+
                         (1.-blend)*low/qMax(.001,length(low));
        // Shorten the leader when roll brings a badge near the window edge.
        // Preserve its direction rather than clamping individual coordinates.
        const auto anchor=center+w*radius*v;
        const auto step=shift*(.075*w);
        const double room=w*.449;
        const auto delta=anchor-cube;
        double factor=1.;
        for (const auto axis:{QPointF(1,0),QPointF(0,1)}) {
            const auto span=QPointF::dotProduct(step,axis);
            if (qAbs(span)>1.e-6)
                factor=qMin(factor,(std::copysign(room,span)-QPointF::dotProduct(delta,axis))/span);
        }
        return anchor+step*factor;
    }
    double opacity(int i) const {
        const auto p=marker(i);
        double alpha=qBound(0.,(clearance(p)-badge-.009)/.025,1.);
        for (int j=0;j<4;++j)
            if (i!=j) alpha=qMin(alpha,qBound(0.,(length(p-marker(j))/w-2*badge-.01)/.04,1.));
        return alpha;
    }
    bool hit(QPointF point) const {
        if (clearance(point)<gap) return false;
        const auto poly=outline();
        for (int i=1;i<poly.size();++i) {
            const auto d=poly[i]-poly[i-1],a=point-poly[i-1];
            const double t=qBound(0.,QPointF::dotProduct(a,d)/qMax(1.e-9,QPointF::dotProduct(d,d)),1.);
            if (length(a-d*t)<=qMax(3.,.029*w)) return true;
        }
        return false;
    }
    // Always invert the frozen press pose, never the moving tick frame.
    QPointF dragVector(QPointF pos) const {
        if (qAbs(det)<.12) return {};
        const auto a=(pos-center)/(w*radius*det);
        return {cross(a,north),-cross(east,a)};
    }
    double edgeDrag(QPointF delta) const {
        const QPointF axis(-up.y(),up.x());
        return -qRadiansToDegrees(QPointF::dotProduct(delta,axis)/(w*radius*qMax(.001,length(axis))));
    }
};
}
