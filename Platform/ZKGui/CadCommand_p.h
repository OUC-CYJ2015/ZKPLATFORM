#pragma once
#include "CadPrimitive_p.h"
#include <cmath>
#include <optional>

namespace CadInput {
enum class Phase { Idle, First, Next, Complete };
class Command {
public:
    virtual ~Command()=default;
    virtual void begin()=0;
    virtual bool accept(const Point&)=0;
    virtual void cancel()=0;
    virtual Phase phase() const=0;
};


class Path final : public Command {
public:
    void begin() override { begin(Mode::Preview); }
    void begin(Mode mode) { cancel(); kind=mode; state=Phase::First; }
    Phase phase() const override { return state; }
    Mode mode() const { return kind; }
    bool primitive() const { return kind==Mode::Rectangle || kind==Mode::Circle || kind==Mode::ThreePoint; }
    void cancel() override { state=Phase::Idle; points.clear(); }
    bool accept(const Point& p) override {
        if (state!=Phase::First && state!=Phase::Next) return false;
        const auto w=p.world;
        if (!std::isfinite(w.x)||!std::isfinite(w.y)||!std::isfinite(w.z)) return false;
        if (!points.isEmpty()) {
            const auto d=w-points.last().world;
            const auto length=std::hypot(d.x,d.y,d.z);
            if (!std::isfinite(length)||length<=1e-9) return false;
        }
        points.append(p);
        const bool done=kind!=Mode::Polyline && points.size()==(kind==Mode::ThreePoint?3:2);
        if (primitive() && (std::abs(w.z-points.front().world.z)>1e-9 ||
                            (done && !Primitive::solve(kind,points)))) {
            points.removeLast();
            return false;
        }
        state=done?Phase::Complete:Phase::Next;
        return true;
    }
    void back() {
        if (points.isEmpty()) return;
        points.removeLast();
        state=points.isEmpty()?Phase::First:Phase::Next;
    }
    const QVector<Point>& vertices() const { return points; }
    std::optional<ZKApp::ProjectObject> object() const {
        if (kind==Mode::Preview || points.size()<2) return {};
        ZKApp::ProjectObject o;
        o.geometry=ZKApp::GeometryKind::Polyline;
        o.layer=ZKApp::ProjectLayer::Helpers;
        if (primitive()) {
            const auto shape=Primitive::solve(kind,points);
            if (!shape) return {};
            shape->write(o);
            return o;
        }
        o.type=kind==Mode::Line?"cad.line":"cad.polyline";
        o.name=(kind==Mode::Line?QStringLiteral("直线 "):QStringLiteral("连续线 "))+o.id.left(8);
        for (const auto& p:points) o.vertices.append(p.world);
        return o;
    }
private:
    Mode kind=Mode::Preview;
    Phase state=Phase::Idle;
    QVector<Point> points;
};
}
