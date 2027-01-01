#pragma once
#include "CadGeometry.h"
#include <QSet>
#include <QString>
#include <QVector>
#include <array>
#include <memory>

namespace ZKCad
{
enum class SnapKind : unsigned { Point=1, Endpoint=2, Midpoint=4, Intersection=8, Center=16, Quadrant=32 };
struct SnapPrimitive {
    QString id;
    int layer=0;
    int segment=-1; // -1 for a point, otherwise zero-based polyline segment
    Point3 a,b;     // project-local metres
    bool closes=false; // final segment of a closed polyline
    bool emitEnd=true; // false when the next segment owns this vertex
    SnapKind anchor{}; // Nonzero for analytic points, segment stores the stable feature number.
};

struct SnapQuery {
    quint64 revision=0;
    int width=0, height=0; // logical pixels
    double x=0, y=0, radius=10;
    unsigned kinds=63;
    bool reverseDepth=false;
    // Row-major local-to-clip matrix. Vulkan depth [0,w], y down.
    std::array<double,16> clip{};
    WorkPlane plane;
    QSet<int> hiddenLayers;
    QSet<QString> excludedIds;
    Tolerance tolerance;
};

struct SnapCandidate {
    SnapKind kind;
    QString id, otherId;
    int segment=-1, otherSegment=-1;
    Point3 local, world, uvw;
    double x=0, y=0, pixels=0, depth=0; // smaller depth is nearer
    quint64 revision=0;
    bool atEnd=false; // endpoint b instead of a
};

enum class SnapStatus { Ok, Invalid, Stale };
struct SnapResult {
    SnapStatus status=SnapStatus::Invalid;
    QVector<SnapCandidate> candidates;
    qsizetype tested=0, pairs=0;
};

// Immutable after publication. Rebuild on geometry, visibility or origin changes.
class ZKGEOM_EXPORT SnapIndex
{
public:
    SnapIndex();
    ~SnapIndex();
    SnapIndex(const SnapIndex&)=delete;
    SnapIndex& operator=(const SnapIndex&)=delete;
    [[nodiscard]] bool rebuild(QVector<SnapPrimitive> primitives, quint64 revision,
                               Point3 projectOrigin={});
    [[nodiscard]] SnapResult query(const SnapQuery& request, bool useBvh=true) const;

private:
    struct Data;
    std::unique_ptr<Data> data;
};
}
