#include "ProjectScene.h"
#include <QVector3D>
#include <QJsonArray>
#include <QRegularExpression>
#include <cmath>

namespace ZKApp
{
namespace
{
bool finitePoint(ProjectPoint p)
{
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}

bool validLayer(ProjectLayer l)
{
    return l >= ProjectLayer::Terrain && l <= ProjectLayer::Helpers;
}

bool validJson(const QJsonValue& value)
{
    if (value.isDouble()) return std::isfinite(value.toDouble());
    if (value.isArray()) {
        for (const auto& v : value.toArray()) if (!validJson(v)) return false;
    }
    if (value.isObject()) {
        for (const auto& v : value.toObject()) if (!validJson(v)) return false;
    }
    return !value.isUndefined();
}

bool validGeometry(const ProjectScene& scene, const ProjectObject& o)
{
    static const QRegularExpression rgb(QStringLiteral("^#[0-9a-fA-F]{6}\\z"));
    auto positive = [](double x) { return x > 0 && x <= 1e12 && float(x) > 0; };
    if (o.type.trimmed().isEmpty() || !validLayer(o.layer) || !rgb.match(o.color).hasMatch() ||
        !positive(o.radius) || !positive(o.size.x) || !positive(o.size.y) || !positive(o.size.z) ||
        !validJson(o.attributes) || o.vertices.isEmpty()) return false;
    QVector<QVector3D> points;
    points.reserve(o.vertices.size());
    for (auto world : o.vertices) {
        auto p = scene.local(world);
        if (!finitePoint(p) || std::abs(p.x)>1e12 || std::abs(p.y)>1e12 || std::abs(p.z)>1e12) return false;
        points.append(QVector3D(float(p.x),float(p.y),float(p.z)));
    }
    if (o.geometry != GeometryKind::TriangleMesh && !o.indices.isEmpty()) return false;
    switch (o.geometry) {
    case GeometryKind::Point:
    case GeometryKind::Box:
    case GeometryKind::Cylinder: return points.size() == 1;
    case GeometryKind::Polyline:
        for (qsizetype i=1; i<points.size(); ++i) if (points[i] == points[i-1]) return false;
        return points.size() >= 2;
    case GeometryKind::TriangleMesh:
        if (o.indices.isEmpty() || o.indices.size()%3) return false;
        for (auto i : o.indices) if (i >= points.size()) return false;
        for (qsizetype i=0; i<o.indices.size(); i+=3) {
            const auto a = points[o.indices[i]];
            if (QVector3D::crossProduct(points[o.indices[i+1]]-a,points[o.indices[i+2]]-a).isNull()) return false;
        }
        return true;
    }
    return false;
}
}

bool ProjectScene::canUpdate(const ProjectObject& object) const
{
    auto current = objects.constFind(object.id);
    return current!=objects.cend() && current->parentId==object.parentId && validGeometry(*this,object);
}

bool ProjectScene::validPluginData(const QJsonObject& namespaces)
{
    static const QRegularExpression id(QStringLiteral(R"(\A[a-z][a-z0-9-]*(?:\.[a-z][a-z0-9-]*)+\z)"));
    for (auto it = namespaces.begin(); it != namespaces.end(); ++it) {
        const auto entry = it.value().toObject();
        if (!id.match(it.key()).hasMatch() || entry.value("schemaVersion").toInt() <= 0 ||
            !entry.value("data").isObject() || !validJson(entry)) return false;
    }
    return true;
}

bool ProjectScene::valid(QString* error) const
{
    auto fail = [error](QString msg) { if (error) *error = msg; return false; };
    if (!validPluginData(pluginData)) return fail(QStringLiteral("插件工程数据无效"));
    if (!finitePoint(origin) || crs.trimmed().isEmpty()) return fail(QStringLiteral("工程坐标系或原点无效"));
    for (auto l : hidden) if (!validLayer(l)) return fail(QStringLiteral("未知图层"));
    QSet<QString> checked;
    for (auto it=objects.cbegin(); it!=objects.cend(); ++it) {
        if (it.key().trimmed().isEmpty() || it.key()!=it->id || !validGeometry(*this,*it))
            return fail(QStringLiteral("无效对象或几何数据 %1").arg(it.key()));
        QSet<QString> path;
        auto id = it.key();
        while (!id.isEmpty() && !checked.contains(id)) {
            auto parent = objects.constFind(id);
            if (parent == objects.cend() || path.contains(id))
                return fail(QStringLiteral("父对象缺失或循环引用 %1").arg(id));
            path.insert(id);
            id = parent->parentId;
        }
        checked.unite(path);
    }
    return true;
}

bool ProjectScene::removeSubtree(const QString& id)
{
    if (!objects.contains(id)) return false;
    QMultiMap<QString,QString> children;
    for (const auto& o : std::as_const(objects)) children.insert(o.parentId,o.id);
    QStringList pending{id};
    while (!pending.isEmpty()) {
        const auto key = pending.takeLast();
        if (objects.remove(key)) pending.append(children.values(key));
    }
    return true;
}
}
