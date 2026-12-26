#include "SceneModel.h"
#include <QThread>
#include <cmath>

namespace ZKRender
{
namespace
{
bool managed(SceneLayer layer)
{
    return layer >= SceneLayer::Terrain && layer < SceneLayer::Count;
}

bool valid(const SceneObject& o)
{
    if (o.id.trimmed().isEmpty() || !managed(o.layer) || !o.color.isValid() ||
        o.color.alpha() != 255 || o.vertices.isEmpty()) return false;
    for (const auto& v : o.vertices)
        if (!std::isfinite(v.x()) || !std::isfinite(v.y()) || !std::isfinite(v.z())) return false;
    const auto positive = [](float v) { return std::isfinite(v) && v > 0; };
    const bool center = o.vertices.size() == 1;
    switch (o.primitive) {
    case Primitive::Point: return center && positive(o.radius);
    case Primitive::Box: return center && positive(o.size.x()) && positive(o.size.y()) && positive(o.size.z());
    case Primitive::Cylinder: return center && positive(o.radius) && positive(o.size.z());
    case Primitive::Polyline:
        if (o.vertices.size() < 2 || !positive(o.radius)) return false;
        for (qsizetype i = 1; i < o.vertices.size(); ++i)
            if (o.vertices[i] == o.vertices[i - 1]) return false;
        return true;
    case Primitive::TriangleMesh:
        if (o.indices.isEmpty() || o.indices.size() % 3) return false;
        for (auto i : o.indices) if (i >= o.vertices.size()) return false;
        for (qsizetype i = 0; i < o.indices.size(); i += 3) {
            const auto& a = o.vertices[o.indices[i]];
            if (QVector3D::crossProduct(o.vertices[o.indices[i+1]] - a,
                                        o.vertices[o.indices[i+2]] - a).isNull()) return false;
        }
        return true;
    }
    return false;
}
}

bool SceneModel::layerVisible(SceneLayer layer) const
{
    return managed(layer) && !m_hidden.contains(layer);
}

bool SceneModel::visible(const QString& id) const
{
    auto it = m_objects.constFind(id);
    return it != m_objects.cend() && it->visible && layerVisible(it->layer);
}

void SceneModel::publish()
{
    if (!visible(m_selected)) m_selected.clear();
    ++m_revision;
    emit changed();
}

bool SceneModel::replaceAll(const QVector<SceneObject>& objects, const QSet<SceneLayer>& hidden)
{
    if (QThread::currentThread() != thread()) return false;
    for (auto layer : hidden) if (!managed(layer)) return false;
    Objects next;
    for (const auto& o : objects) {
        if (!valid(o) || next.contains(o.id)) return false;
        next.insert(o.id, o);
    }
    m_objects.swap(next);
    m_hidden = hidden;
    publish();
    return true;
}

bool SceneModel::insertBatch(const QVector<SceneObject>& objects)
{
    if (QThread::currentThread() != thread() || objects.isEmpty()) return false;
    QSet<QString> ids;
    for (const auto& o : objects) {
        if (!valid(o) || ids.contains(o.id) || m_objects.contains(o.id)) return false;
        ids.insert(o.id);
    }
    for (const auto& o : objects) m_objects.insert(o.id, o);
    publish();
    return true;
}

bool SceneModel::update(const SceneObject& o)
{
    if (QThread::currentThread() != thread() || !m_objects.contains(o.id) || !valid(o)) return false;
    m_objects[o.id] = o;
    publish();
    return true;
}

bool SceneModel::remove(const QString& id)
{
    if (QThread::currentThread() != thread() || !m_objects.remove(id)) return false;
    publish();
    return true;
}

bool SceneModel::setLayerVisible(SceneLayer layer, bool enabled)
{
    if (QThread::currentThread() != thread() || !managed(layer)) return false;
    if (enabled == layerVisible(layer)) return true;
    if (enabled) m_hidden.remove(layer);
    else m_hidden.insert(layer);
    publish();
    return true;
}

bool SceneModel::select(const QString& id)
{
    if (QThread::currentThread() != thread() || (!id.isEmpty() && !visible(id))) return false;
    if (m_selected == id) return true;
    m_selected = id;
    publish();
    return true;
}

void SceneModel::clear()
{
    if (QThread::currentThread() != thread() || (m_objects.isEmpty() && m_hidden.isEmpty())) return;
    m_objects.clear();
    m_hidden.clear();
    publish();
}
}
