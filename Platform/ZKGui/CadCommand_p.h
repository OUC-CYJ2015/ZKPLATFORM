#pragma once
#include "ProjectScene.h"
#include <cmath>
#include <optional>

namespace CadInput {
struct Point {
    ZKApp::ProjectPoint world;
    QString source,other;
};
enum class Phase { Idle, First, Next, Complete };
class Command {
public:
    virtual ~Command()=default;
    virtual void begin()=0;
    virtual bool accept(const Point&)=0;
    virtual void cancel()=0;
    virtual Phase phase() const=0;
};

class TwoPoint final : public Command {
public:
    void begin() override { cancel(); state=Phase::First; }
    Phase phase() const override { return state; }
    void cancel() override { state=Phase::Idle; first.reset(); last.reset(); }
    bool accept(const Point& p) override {
        const auto w=p.world;
        if (!std::isfinite(w.x)||!std::isfinite(w.y)||!std::isfinite(w.z)) return false;
        if (state==Phase::First) {
            first=p;
            state=Phase::Next;
            return true;
        }
        if (state!=Phase::Next) return false;
        const auto d=w-first->world;
        const auto length=std::hypot(d.x,d.y,d.z);
        if (!std::isfinite(length)||length<=1e-9) return false;
        last=p;
        state=Phase::Complete;
        return true;
    }
    const std::optional<Point>& anchor() const { return first; }
    const std::optional<Point>& end() const { return last; }
private:
    Phase state=Phase::Idle;
    std::optional<Point> first,last;
};
}
