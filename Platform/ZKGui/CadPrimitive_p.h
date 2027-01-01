#pragma once
#include "ProjectScene.h"
#include <QJsonArray>
#include <algorithm>
#include <cmath>
#include <optional>

namespace CadInput {
enum class Mode { Preview, Line, Polyline, Rectangle, Circle, ThreePoint };
struct Point {
    ZKApp::ProjectPoint world;
    QString source,other;
    std::optional<double> radius{};
};

struct Primitive {
    using P=ZKApp::ProjectPoint;
    Mode mode;
    P origin, opposite;
    double radius=0;

    static std::optional<Primitive> solve(Mode mode,const QVector<Point>& points)
    {
        if (points.size()!=(mode==Mode::ThreePoint?3:2)) return {};
        const P a=points.first().world, b=points[1].world;
        for (const auto& p:points)
            if (!std::isfinite(p.world.x) || !std::isfinite(p.world.y) ||
                !std::isfinite(p.world.z) || std::abs(p.world.z-a.z)>1e-9) return {};
        const P u=b-a;
        if (mode==Mode::Rectangle) {
            if (std::abs(u.x)<=1e-9 || std::abs(u.y)<=1e-9) return {};
            return Primitive{mode,a,{b.x,b.y,a.z}};
        }
        P center=a;
        double r=points[1].radius.value_or(std::hypot(u.x,u.y));
        if (mode==Mode::ThreePoint) {
            // Translate before squaring so a large CRS offset does not dominate.
            const P v=points[2].world-a;
            const double det=u.x*v.y-u.y*v.x;
            const double uu=u.x*u.x+u.y*u.y, vv=v.x*v.x+v.y*v.y;
            const P w=v-u;
            const double scale=std::max({uu,vv,w.x*w.x+w.y*w.y});
            if (std::abs(det)<=1e-12*scale) return {};
            const P offset{(uu*v.y-vv*u.y)/(2*det),(vv*u.x-uu*v.x)/(2*det),0};
            center=a+offset;
            r=std::hypot(offset.x,offset.y);
        } else if (mode!=Mode::Circle) return {};
        if (!(r>1e-9 && r<=1e12) || !std::isfinite(center.x) || !std::isfinite(center.y)) return {};
        return Primitive{mode,center,{},r};
    }

    // Recover the analytic definition without using any display vertex.
    static std::optional<Primitive> read(const ZKApp::ProjectObject& o)
    {
        const auto data=o.attributes.value("cad").toObject();
        if (data.value("version").toInt()!=1 ||
            data.value("normal").toArray()!=QJsonArray{0,0,1}) return {};
        auto point=[&](QString key)->std::optional<P> {
            const auto a=data.value(key).toArray();
            if (a.size()!=3) return {};
            for (const auto& n:a)
                if (!n.isDouble() || !std::isfinite(n.toDouble())) return {};
            return P{a[0].toDouble(),a[1].toDouble(),a[2].toDouble()};
        };
        if (o.type=="cad.rectangle") {
            const auto a=point("first"), b=point("opposite");
            if (!a || !b) return {};
            return solve(Mode::Rectangle,{{*a,{},{}},{*b,{},{}}});
        }
        const auto center=point("center");
        const double r=data.value("radius").toDouble();
        const auto method=data.value("method").toString();
        if (o.type!="cad.circle" || !center || !(r>1e-9 && r<=1e12) ||
            (method!="centerRadius" && method!="threePoint")) return {};
        return Primitive{method=="threePoint"?Mode::ThreePoint:Mode::Circle,*center,{},r};
    }

    QVector<P> outline() const
    {
        const auto a=origin,b=opposite;
        if (mode==Mode::Rectangle) return {a,{b.x,a.y,a.z},b,{a.x,b.y,a.z},a};
        QVector<P> result;
        constexpr int count=128;
        result.reserve(count+1);
        for (int i=0;i<count;++i) {
            const double t=i*(2*std::acos(-1.)/count);
            result.append({a.x+radius*std::cos(t),a.y+radius*std::sin(t),a.z});
        }
        result.append(result.front());
        return result;
    }

    void write(ZKApp::ProjectObject& o) const
    {
        const bool rect=mode==Mode::Rectangle;
        o.type=rect?"cad.rectangle":"cad.circle";
        o.name=(rect?QStringLiteral("矩形 "):QStringLiteral("圆 "))+o.id.left(8);
        auto xyz=[](P p){return QJsonArray{p.x,p.y,p.z};};
        QJsonObject data{{"version",1},{"normal",QJsonArray{0,0,1}}};
        if (rect) {
            data.insert("first",xyz(origin));
            data.insert("opposite",xyz(opposite));
        } else {
            data.insert("center",xyz(origin));
            data.insert("radius",radius);
            data.insert("method",mode==Mode::Circle?"centerRadius":"threePoint");
        }
        o.attributes.insert("cad",data);
        o.vertices=outline();
    }
};
}
