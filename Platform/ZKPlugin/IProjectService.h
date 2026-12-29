#pragma once
#include "IZKPlugin.h"
#include "PlatformServices.h"
#include <QJsonObject>
#include <QStringList>
#include <QVector>

namespace ZKPluginRuntime
{
enum class Geometry { Point, Polyline, TriangleMesh, Box, Cylinder };
enum class Layer { Terrain, Buildings, Equipment, Analysis, Helpers };
struct Point3 { double x = 0, y = 0, z = 0; };

struct ObjectData
{
    QString id, name, parentId, type = QStringLiteral("generic");
    Geometry geometry = Geometry::Point;
    Layer layer = Layer::Equipment;
    QVector<Point3> vertices;
    QVector<quint32> indices;
    Point3 size{1, 1, 1};
    double radius = 0.1;
    QString color = QStringLiteral("#2f9ccd");
    bool visible = true;
    QJsonObject attributes;
};
struct ObjectEdit
{
    enum class Action { Add, Update, RemoveSubtree };
    Action action;
    ObjectData object;
};

class IProjectService
{
public:
    virtual QString projectId() const noexcept = 0;
    virtual QString documentId() const noexcept = 0;
    virtual QStringList objectIds() const noexcept = 0;
    virtual bool object(const QString& id, ObjectData& out) const noexcept = 0;
    virtual bool commit(const QString& document, const QVector<ObjectEdit>& edits, QString* error) noexcept = 0;
    virtual bool canUndo() const noexcept = 0;
    virtual bool canRedo() const noexcept = 0;
    virtual bool undo(const QString& document) noexcept = 0;
    virtual bool redo(const QString& document) noexcept = 0;
protected:
    virtual ~IProjectService() = default;
};
}

Q_DECLARE_INTERFACE(ZKPluginRuntime::IProjectService, "com.zkun.platform.IProjectService/1.0")
namespace ZKPluginRuntime
{
inline IProjectService* projectService(const IZKPluginContext& context) noexcept
{
    return qobject_cast<IProjectService*>(context.service(Services::project(), 1, 0));
}
}
