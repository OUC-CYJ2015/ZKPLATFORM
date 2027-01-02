#pragma once
#include "CadPrimitive_p.h"
#include <QStringList>
#include <QObject>

namespace CadProperties {
using namespace CadInput;
using Object=ZKApp::ProjectObject;
using P=ZKApp::ProjectPoint;
struct Field { QString label,value,key; };
inline QString number(double v) { return QString::number(v,'g',17); }
inline QString xyz(P p) { return number(p.x)+","+number(p.y)+","+number(p.z); }
inline bool path(const Object& o) {
    return (o.type=="cad.line" && o.vertices.size()==2) ||
           (o.type=="cad.polyline" && o.vertices.size()>=2);
}
inline QVector<Field> describe(const Object& o)
{
    QVector<Field> rows;
    if (o.geometry!=ZKApp::GeometryKind::Polyline) return rows;
    auto add=[&](QString label,double value,QString key={}) {
        rows.append({label,number(value),key});
    };
    if (path(o)) {
        const bool line=o.type=="cad.line";
        double length=0;
        if (!line) add(QObject::tr("顶点数"),o.vertices.size());
        for (qsizetype i=0;i<o.vertices.size();++i) {
            const auto p=o.vertices[i];
            const auto label=line?(i?QObject::tr("终点"):QObject::tr("起点")):
                QObject::tr("顶点 %1").arg(i+1);
            rows.append({label,xyz(p),QString::number(i)});
            if (i) {
                const auto d=p-o.vertices[i-1];
                length+=std::hypot(d.x,d.y,d.z);
            }
        }
        add(line?QObject::tr("长度 (m)"):QObject::tr("总长 (m)"),length);
        if (line) {
            const auto d=o.vertices.back()-o.vertices.front();
            if (d.x || d.y) add(QObject::tr("方向角 (°)"),positiveAngle(std::atan2(d.y,d.x))*360/turn);
            else rows.append({QObject::tr("方向角 (°)"),QStringLiteral("—"),{}});
        }
        return rows;
    }
    const auto c=Primitive::read(o);
    if (!c) return rows;
    if (c->mode==Mode::Rectangle) {
        const auto d=c->opposite-c->origin;
        rows.append({QObject::tr("基准点"),xyz(c->origin),"origin"});
        add(QObject::tr("宽度 (m)"),std::abs(d.x),"width");
        add(QObject::tr("高度 (m)"),std::abs(d.y),"height");
        add(QObject::tr("周长 (m)"),2*(std::abs(d.x)+std::abs(d.y)));
        add(QObject::tr("面积 (m²)"),std::abs(d.x*d.y));
    } else {
        rows.append({QObject::tr("圆心"),xyz(c->origin),"origin"});
        add(QObject::tr("半径 (m)"),c->radius,"radius");
        if (arc(c->mode)) {
            add(QObject::tr("起始角 (°)"),c->start*360/turn,"start");
            add(QObject::tr("扫掠角 (°)"),c->sweep*360/turn,"sweep");
            rows.append({QObject::tr("终点"),xyz(c->at(c->start+c->sweep)),{}});
            add(QObject::tr("弧长 (m)"),std::abs(c->sweep)*c->radius);
            rows.append({QObject::tr("方向"),c->sweep<0?QObject::tr("顺时针"):QObject::tr("逆时针"),{}});
        } else {
            add(QObject::tr("直径 (m)"),2*c->radius,"diameter");
            add(QObject::tr("周长 (m)"),turn*c->radius);
            add(QObject::tr("面积 (m²)"),turn*.5*c->radius*c->radius);
        }
    }
    return rows;
}

inline std::optional<Object> change(const Object& before,const QString& key,const QString& text)
{
    if (before.geometry!=ZKApp::GeometryKind::Polyline || key.isEmpty()) return {};
    auto o=before;
    auto parse=[](QString s,double& v) {
        bool ok=false;
        v=s.trimmed().toDouble(&ok);
        return ok && std::isfinite(v);
    };
    P p;
    if (path(o) || key=="origin") {
        const auto parts=text.split(',');
        if (parts.size()!=3 || !parse(parts[0],p.x) || !parse(parts[1],p.y) || !parse(parts[2],p.z)) return {};
    }
    if (path(o)) {
        bool ok=false;
        const int i=key.toInt(&ok);
        if (!ok || i<0 || i>=o.vertices.size()) return {};
        for (int j:{i-1,i+1}) if (j>=0 && j<o.vertices.size()) {
            const auto d=p-o.vertices[j];
            if (std::hypot(d.x,d.y,d.z)<=1e-9) return {};
        }
        o.vertices[i]=p;
        return o;
    }
    auto c=Primitive::read(o);
    if (!c) return {};
    const bool rect=c->mode==Mode::Rectangle;
    if (key=="origin") {
        if (p==c->origin) return before;
        if (rect) c->opposite=p+(c->opposite-c->origin);
        c->origin=p;
    } else {
        double n;
        if (!parse(text,n)) return {};
        if (rect) {
            if (!(n>1e-9 && n<=1e12)) return {};
            const auto d=c->opposite-c->origin;
            if (key=="width") c->opposite.x=c->origin.x+std::copysign(n,d.x);
            else if (key=="height") c->opposite.y=c->origin.y+std::copysign(n,d.y);
            else return {};
        } else if (key=="radius" || (key=="diameter" && !arc(c->mode))) {
            c->radius=key=="radius"?n:n*.5;
            if (!(c->radius>1e-9 && c->radius<=1e12)) return {};
        } else if (arc(c->mode) && key=="start") {
            if (n==c->start*360/turn) return before;
            c->start=std::remainder(n,360.)*(turn/360);
        } else if (arc(c->mode) && key=="sweep") {
            if (n==c->sweep*360/turn) return before;
            if (!(std::abs(n)<360 && std::abs(n)*(turn/360)>=1e-12)) return {};
            c->sweep=n*(turn/360);
        } else return {};
    }
    auto data=o.attributes.value("cad").toObject();
    c->write(o);
    o.name=before.name;
    const auto changed=o.attributes.value("cad").toObject();
    for (auto it=changed.begin();it!=changed.end();++it) data.insert(it.key(),it.value());
    o.attributes.insert("cad",data);
    return o;
}
}
