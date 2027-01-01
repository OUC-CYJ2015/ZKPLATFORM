#pragma once
#include "CadCommand_p.h"
#include <QStringList>

namespace CadInput {
using Position=ZKApp::ProjectPoint;

// Absolute coordinates use the project CRS. Relative coordinates use the
// last accepted vertex, including after a command-local Backspace.
inline std::optional<Position> parseCoordinates(QString text,Position origin,
                                                std::optional<Position> base)
{
    text=text.trimmed();
    const bool relative=text.startsWith('@');
    if (relative && !base) return {};
    if (relative) text.remove(0,1);
    const bool polar=text.contains('<');
    if (polar && !relative) return {};
    const auto parts=text.split(polar?'<':',');
    if (parts.size()!=2 && (polar || parts.size()!=3)) return {};
    double n[3]={};
    for (int i=0;i<parts.size();++i) {
        bool ok=false;
        n[i]=parts[i].trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(n[i])) return {};
    }
    Position p{n[0],n[1],n[2]};
    if (polar) {
        if (n[0]<=0) return {};
        const double angle=std::remainder(n[1],360.);
        const double radians=angle*(std::acos(-1.)/180.);
        p={std::abs(angle)==90?0:n[0]*std::cos(radians),
           angle==0 || std::abs(angle)==180?0:n[0]*std::sin(radians),0};
    }
    if (relative) p=*base+p;
    else if (parts.size()==2) p.z=origin.z;
    const auto local=p-origin;
    if (!(std::abs(local.x)<=1e12 && std::abs(local.y)<=1e12 && std::abs(local.z)<=1e12))
        return {};
    return p;
}

inline Position orthogonal(Position base,Position target)
{
    const auto delta=target-base;
    return std::abs(delta.x)>=std::abs(delta.y)
        ? Position{target.x,base.y,base.z} : Position{base.x,target.y,base.z};
}
}
