#pragma once

#include "SceneLayer.h"
#include "zkrender_global.h"
#include <QColor>
#include <QQuaternion>
#include <memory>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QVariantMap>
#include <QVector>
#include <QVector3D>

namespace ZKRender
{
struct SceneGrid;
enum class Primitive { Point, Polyline, TriangleMesh, Box, Cylinder };

struct SceneObject
{
    QString id;
    QString name;
    SceneLayer layer = SceneLayer::Equipment;
    Primitive primitive = Primitive::Point;
    QVector<QVector3D> vertices; // Single center for Point, Box and Cylinder.
    QVector<quint32> indices;   // TriangleMesh, three indices per triangle.
    QVector3D size{1, 1, 1};   // Box dimensions or cylinder height (z).
    float radius = 0.1f;       // Point, polyline half-width or cylinder radius.
    QColor color{47, 156, 205};
    bool visible = true;
    QVariantMap attributes;
    // Local rotation about the center of Box, Cylinder or Point.
    QQuaternion rotation;
};

// One transient presentation model per render service. GUI thread only.
// The document retains ownership of business objects and persistent IDs.
class ZKRENDER_EXPORT SceneModel final : public QObject
{
    Q_OBJECT
public:
    explicit SceneModel(QObject* parent = nullptr);
    ~SceneModel() override;
    const SceneGrid& grid() const { return *m_grid; }
    bool applyPatch(const QVector<SceneObject>& upserts, const QSet<QString>& removed,
                    const QSet<SceneLayer>& hidden);
    using Objects = QMap<QString, SceneObject>;
    const Objects& objects() const { return m_objects; }
    QString selectedId() const { return m_selected; }
    const QStringList& selectedIds() const { return m_selection; }
    bool adjustDenseSelection(const QString& id, bool add);
    bool setSelection(const QStringList& ids);
    quint64 revision() const { return m_revision; }
    bool layerVisible(SceneLayer layer) const;
    bool visible(const QString& id) const;
    bool replaceAll(const QVector<SceneObject>& objects, const QSet<SceneLayer>& hidden);
    bool insertBatch(const QVector<SceneObject>& objects);
    bool update(const SceneObject& object);
    bool remove(const QString& id);
    bool setLayerVisible(SceneLayer layer, bool visible);
    bool select(const QString& id);
    void clear();

signals:
    void changed();

private:
    void publish();
    std::unique_ptr<SceneGrid> m_grid;
    Objects m_objects;
    QSet<SceneLayer> m_hidden;
    QString m_selected;
    QStringList m_selection;
    quint64 m_revision = 0;
};
}
