#pragma once
#include "SceneTriangles_p.h"
#include <QRectF>
#include <algorithm>

namespace ZKRender
{
struct SelectionFilter
{
    // Empty sets accept all. Visibility is always checked independently.
    QSet<Primitive> types;
    QSet<SceneLayer> layers;
    QString objectType;
    bool accepts(const SceneObject& o) const
    {
        return (objectType.isEmpty() || o.attributes.value("objectType").toString()==objectType) &&
               (types.isEmpty() || types.contains(o.primitive)) &&
               (layers.isEmpty() || layers.contains(o.layer));
    }
};

struct ClipVertex { double x,y,z,w; };

// Vulkan homogeneous coordinates. Each positive half-space includes its boundary.
// Clipping the triangle also detects a selection entirely inside a large face.
class SelectionVolume
{
    double left,right,top,bottom;
    double distance(const ClipVertex& p,int plane) const
    {
        switch (plane) {
        case 0: return p.z;
        case 1: return p.w-p.z;
        case 2: return p.x-left*p.w;
        case 3: return right*p.w-p.x;
        case 4: return p.y-top*p.w;
        default: return bottom*p.w-p.y;
        }
    }
public:
    SelectionVolume(QRectF area,QSize size)
        : left(2*area.left()/size.width()-1),right(2*area.right()/size.width()-1),
          top(2*area.top()/size.height()-1),bottom(2*area.bottom()/size.height()-1) {}

    bool contains(const ClipVertex& p) const
    {
        if (!(p.w>0)) return false;
        for (int i=0;i<6;++i) if (!(distance(p,i)>=-1e-12*p.w)) return false;
        return true;
    }

    bool intersects(ClipVertex a,ClipVertex b,ClipVertex c,double* nearest=nullptr,bool reverse=false) const
    {
        // A convex polygon gains at most one vertex per clipping plane.
        ClipVertex first[10]{a,b,c},second[10];
        ClipVertex* src=first;
        ClipVertex* dst=second;
        int count=3;
        for (int i=0;i<6;++i) {
            int n=0;
            auto prev=src[count-1];
            auto d0=distance(prev,i)+1e-12*prev.w;
            for (int j=0;j<count;++j) {
                auto cur=src[j];
                const auto d1=distance(cur,i)+1e-12*cur.w;
                if ((d0>=0)!=(d1>=0)) {
                    const double t=d0/(d0-d1);
                    dst[n++]={prev.x+t*(cur.x-prev.x),prev.y+t*(cur.y-prev.y),
                              prev.z+t*(cur.z-prev.z),prev.w+t*(cur.w-prev.w)};
                }
                if (d1>=0) dst[n++]=cur;
                prev=cur;
                d0=d1;
            }
            if (!n) return false;
            std::swap(src,dst);
            count=n;
        }
        bool hit=false;
        for (int i=0;i<count;++i) {
            if (!(src[i].w>0)) continue;
            hit=true;
            if (!nearest) return true;
            const double z=src[i].z/src[i].w;
            *nearest=(std::min)(*nearest,reverse ? 1-z : z);
        }
        return hit;
    }

    template<class Project>
    bool matches(const SceneObject& o,bool crossing,const Project& project) const
    {
        bool hit=!crossing;
        visitTriangles(o,[&](const QVector3D& a,const QVector3D& b,const QVector3D& c) {
            if (hit==crossing) return;
            if (crossing) hit=intersects(project(a),project(b),project(c));
            else hit=contains(project(a)) && contains(project(b)) && contains(project(c));
        });
        return hit;
    }
};

template<class Visible,class Project>
QStringList rectangleHits(const SceneModel& scene,const SelectionFilter& filter,QRectF area,
                          QSize size,bool crossing,Visible visible,Project project)
{
    QStringList ids;
    if (size.isEmpty() || area.isEmpty()) return ids;
    const SelectionVolume volume(area,size);
    for (const auto& obj : scene.objects()) {
        if (obj.visible && scene.layerVisible(obj.layer) && visible(obj.layer) &&
            filter.accepts(obj) && volume.matches(obj,crossing,project))
            ids.append(obj.id);
    }
    return ids; // SceneModel::Objects is ordered by persistent ID.
}

// A zero-area clip volume gives the nearest eligible surface even when a
// filtered-out object is in front. Unfiltered clicks keep the existing BVH.
template<class Visible,class Project>
QString filteredHit(const SceneModel& scene,const SelectionFilter& filter,QPointF point,
                    QSize size,Visible visible,Project project,bool reverse)
{
    if (size.isEmpty()) return {};
    SelectionVolume volume(QRectF(point,QSizeF(0,0)),size);
    QString id;
    double best=2;
    for (const auto& obj : scene.objects()) {
        if (!obj.visible || !scene.layerVisible(obj.layer) || !visible(obj.layer) || !filter.accepts(obj)) continue;
        double depth=2;
        visitTriangles(obj,[&](const QVector3D& a,const QVector3D& b,const QVector3D& c) {
            volume.intersects(project(a),project(b),project(c),&depth,reverse);
        });
        if (depth<best) { id=obj.id; best=depth; }
    }
    return id;
}
}
