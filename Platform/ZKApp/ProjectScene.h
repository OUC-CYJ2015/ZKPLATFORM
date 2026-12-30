#pragma once
#include "zkapp_global.h"
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QVector>
#include <QUuid>

namespace ZKApp
{
struct ProjectPoint
{
    double x = 0, y = 0, z = 0;
    bool operator==(ProjectPoint p) const { return x==p.x && y==p.y && z==p.z; }
    ProjectPoint operator-(ProjectPoint p) const { return {x-p.x,y-p.y,z-p.z}; }
    ProjectPoint operator+(ProjectPoint p) const { return {x+p.x,y+p.y,z+p.z}; }
};

enum class GeometryKind { Point, Polyline, TriangleMesh, Box, Cylinder };
enum class ProjectLayer { Terrain, Buildings, Equipment, Analysis, Helpers };

struct ProjectObject
{
    QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString name, parentId;
    QString type = QStringLiteral("generic");
    GeometryKind geometry = GeometryKind::Point;
    ProjectLayer layer = ProjectLayer::Equipment;
    QVector<ProjectPoint> vertices;
    QVector<quint32> indices;
    ProjectPoint size{1,1,1};
    double radius = 0.1;
    QString color = QStringLiteral("#2f9ccd");
    bool visible = true;
    QJsonObject attributes;
    bool operator==(const ProjectObject& b) const
    {
        return id==b.id && name==b.name && parentId==b.parentId && type==b.type &&
               geometry==b.geometry && layer==b.layer && size==b.size && radius==b.radius &&
               color==b.color && visible==b.visible && attributes==b.attributes &&
               indices==b.indices && vertices==b.vertices;
    }
};

struct SceneChange
{
    QSet<QString> added, modified, removed;
    bool reset = false;
    bool layersChanged = false;
};

struct ZKAPP_EXPORT ProjectScene
{
    QString crs = QStringLiteral("LOCAL");
    ProjectPoint origin;
    QMap<QString,ProjectObject> objects;
    QSet<ProjectLayer> hidden;
    QJsonObject pluginData;
    static bool validPluginData(const QJsonObject& namespaces);
    ProjectPoint local(ProjectPoint world) const { return world - origin; }
    ProjectPoint world(ProjectPoint localPoint) const { return localPoint + origin; }
    bool canUpdate(const ProjectObject& object) const;
    bool valid(QString* error = nullptr) const;
    bool removeSubtree(const QString& id);
};
}
