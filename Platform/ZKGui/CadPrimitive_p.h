#pragma once
#include "ProjectScene.h"
#include <QJsonArray>
#include <algorithm>
#include <cmath>
#include <optional>

namespace CadInput {
enum class Mode { Preview, Line, Polyline, Rectangle, Circle, ThreePoint, ArcThrough, ArcCenter };
inline bool arc(Mode m) { return m==Mode::ArcThrough || m==Mode::ArcCenter; }
inline bool needsThree(Mode m) { return arc(m) || m==Mode::ThreePoint; }
inline constexpr double turn=6.2831853071795864769;
inline double positiveAngle(double a) { return a<0?a+turn:a; }
struct Point {
    ZKApp::ProjectPoint world;
    QString source,other;
    std::optional<double> radius{};
};

struct Primitive {
    using P=ZKApp::ProjectPoint;
    Mode mode;
    P origin, opposite;
    double radius=0, start=0, sweep=turn;
    P at(double angle) const {
        return {origin.x+radius*std::cos(angle),origin.y+radius*std::sin(angle),origin.z};
    }
    bool contains(double angle) const {
        const double d=std::remainder(angle-start,turn);
        return std::abs(d)<1e-12 || positiveAngle(sweep<0?-d:d)<=std::abs(sweep)+1e-12;
    }

    static std::optional<Primitive> solve(Mode mode,const QVector<Point>& points)
    {
        if (points.size()!=(needsThree(mode)?3:2)) return {};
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
        if (mode==Mode::ThreePoint || mode==Mode::ArcThrough) {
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
        } else if (mode!=Mode::Circle && mode!=Mode::ArcCenter) return {};
        if (!(r>1e-9 && r<=1e12) || !std::isfinite(center.x) || !std::isfinite(center.y)) return {};
        Primitive result{mode,center,{},r};
        if (arc(mode)) {
            const auto first=(mode==Mode::ArcCenter?b:a)-center;
            const auto last=points[2].world-center;
            if (std::hypot(last.x,last.y)<=1e-9) return {};
            result.start=std::atan2(first.y,first.x);
            result.sweep=positiveAngle(std::atan2(last.y,last.x)-result.start);
            if (mode==Mode::ArcThrough) {
                const auto middle=b-center;
                if (positiveAngle(std::atan2(middle.y,middle.x)-result.start)>result.sweep)
                    result.sweep-=turn;
            }
            if (std::abs(result.sweep)<1e-12 || std::abs(result.sweep)>=turn-1e-12) return {};
        }
        return result;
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
        if (!center || !(r>1e-9 && r<=1e12)) return {};
        if (o.type=="cad.arc") {
            const auto a=data.value("startAngle"), s=data.value("sweepAngle");
            if (!a.isDouble() || !s.isDouble() || !std::isfinite(a.toDouble()) ||
                !(std::abs(s.toDouble())>=1e-12 && std::abs(s.toDouble())<turn) ||
                (method!="centerStartEnd" && method!="threePoint")) return {};
            return Primitive{method=="threePoint"?Mode::ArcThrough:Mode::ArcCenter,
                             *center,{},r,a.toDouble(),s.toDouble()};
        }
        if (o.type!="cad.circle" ||
            (method!="centerRadius" && method!="threePoint")) return {};
        return Primitive{method=="threePoint"?Mode::ThreePoint:Mode::Circle,*center,{},r};
    }

    QVector<P> outline(int resolution=128) const
    {
        const auto a=origin,b=opposite;
        if (mode==Mode::Rectangle) return {a,{b.x,a.y,a.z},b,{a.x,b.y,a.z},a};
        QVector<P> result;
        const int count=std::max(2,int(std::ceil(resolution*std::abs(sweep)/turn)));
        result.reserve(count+1);
        for (int i=0;i<count;++i) {
            result.append(at(start+i*(sweep/count)));
        }
        result.append(arc(mode)?at(start+sweep):result.front());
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
            if (arc(mode)) {
                o.type="cad.arc";
                o.name=QStringLiteral("圆弧 ")+o.id.left(8);
                data.insert("startAngle",start);
                data.insert("sweepAngle",sweep);
                data.insert("method",mode==Mode::ArcCenter?"centerStartEnd":"threePoint");
            } else data.insert("method",mode==Mode::Circle?"centerRadius":"threePoint");
        }
        o.attributes.insert("cad",data);
        o.vertices=outline();
    }
};
}
