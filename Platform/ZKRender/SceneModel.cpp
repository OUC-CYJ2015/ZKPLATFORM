#include "SceneGrid_p.h"
#include <QThread>
#include <cmath>
#include <utility>

namespace ZKRender
{
namespace
{
bool managed(SceneLayer layer)
{
    return layer >= SceneLayer::Terrain && layer <= SceneLayer::Helpers;
}

bool sameGeometry(const SceneObject& a, const SceneObject& b)
{
    return a.rotation==b.rotation && a.layer==b.layer && a.visible==b.visible && a.color==b.color &&
           a.primitive==b.primitive && a.vertices==b.vertices && a.indices==b.indices &&
           a.size==b.size && a.radius==b.radius &&
           (a.primitive!=Primitive::Polyline || a.attributes.value("_zkCurve")==b.attributes.value("_zkCurve"));
}

bool valid(const SceneObject& o)
{
    if (o.id.trimmed().isEmpty() || !managed(o.layer) || !o.color.isValid() ||
        o.color.alpha() != 255 || o.vertices.isEmpty()) return false;
    for (const auto& v : o.vertices)
        if (!std::isfinite(v.x()) || !std::isfinite(v.y()) || !std::isfinite(v.z())) return false;
    const auto positive = [](float v) { return std::isfinite(v) && v > 0; };
    if (!std::isfinite(o.rotation.lengthSquared()) || std::abs(o.rotation.lengthSquared()-1.f)>1.e-5f)
        return false;
    if ((o.primitive==Primitive::Polyline || o.primitive==Primitive::TriangleMesh) && !o.rotation.isIdentity())
        return false;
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

SceneModel::SceneModel(QObject* parent) : QObject(parent), m_grid(new SceneGrid) {}
SceneModel::~SceneModel() = default;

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
    m_grid->changedSelectionId.clear();
    m_grid->denseSelection=false;
    m_grid->excluded.clear();
    m_selection.removeIf([this](const QString& id) { return !visible(id); });
    m_selected = m_selection.value(0);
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
    m_grid->reset(m_objects,m_revision+1);
    m_hidden = hidden;
    publish();
    return true;
}

bool SceneModel::insertBatch(const QVector<SceneObject>& objects)
{
    if (QThread::currentThread() != thread() || objects.isEmpty()) return false;
    for (const auto& o : objects) if (m_objects.contains(o.id)) return false;
    return applyPatch(objects,{},m_hidden);
}

bool SceneModel::applyPatch(const QVector<SceneObject>& upserts, const QSet<QString>& removed,
                            const QSet<SceneLayer>& hidden)
{
    if (QThread::currentThread() != thread()) return false;
    for (auto layer : hidden) if (!managed(layer)) return false;
    QSet<QString> seen;
    for (const auto& o : upserts) {
        if (!valid(o) || removed.contains(o.id) || seen.contains(o.id)) return false;
        seen.insert(o.id);
    }
    for (const auto& id : removed) {
        m_grid->erase(id,m_revision+1);
        m_objects.remove(id);
    }
    const bool first = m_objects.isEmpty();
    for (const auto& o : upserts) {
        if (!first) {
            const auto previous = m_objects.constFind(o.id);
            if (previous==m_objects.cend() || !sameGeometry(*previous,o)) m_grid->put(o,m_revision+1);
        }
        m_objects.insert(o.id,o);
    }
    if (first) m_grid->reset(m_objects,m_revision+1);
    m_hidden = hidden;
    publish();
    return true;
}

bool SceneModel::update(const SceneObject& o)
{
    if (QThread::currentThread() != thread() || !m_objects.contains(o.id) || !valid(o)) return false;
    if (!sameGeometry(*m_objects.constFind(o.id),o)) m_grid->put(o,m_revision+1);
    m_objects[o.id] = o;
    publish();
    return true;
}

bool SceneModel::remove(const QString& id)
{
    if (QThread::currentThread() != thread() || !m_objects.contains(id)) return false;
    const auto key = id;
    m_grid->erase(key,m_revision+1);
    m_objects.remove(key);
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
    return setSelection(id.isEmpty() ? QStringList{} : QStringList{id});
}

bool SceneModel::adjustDenseSelection(const QString& id, bool add)
{
    if (QThread::currentThread()!=thread() || !m_grid->denseSelection || !visible(id)) return false;
    if (m_grid->excluded.contains(id)!=add) return true;
    m_grid->changedSelectionId=id;
    if (add) {
        m_grid->excluded.remove(id);
        m_selection.append(id);
    } else {
        m_grid->excluded.insert(id);
        // Qt can advance the list start on front removal. Leave tail room
        // while detaching so restoring the primary does not copy every ID again.
        if (m_selected==id) m_selection.reserve(m_selection.size()+64);
        m_selection.removeOne(id);
        if (m_selection.size()<m_grid->excluded.size()) {
            m_grid->denseSelection=false;
            m_grid->excluded.clear();
        }
    }
    m_selected=m_selection.value(0);
    ++m_revision;
    emit changed();
    return true;
}

bool SceneModel::setSelection(const QStringList& ids)
{
    if (QThread::currentThread() != thread()) return false;
    if (ids==m_selection) return true;
    // Full-volume results already follow map order. Verify every key and
    // visibility in one pass without a hash set or per-ID map search.
    bool orderedAll=ids.size()==m_objects.size();
    if (orderedAll) {
        qsizetype i=0;
        for (const auto& o:std::as_const(m_objects)) {
            if (o.id!=ids.at(i++) || !o.visible || !layerVisible(o.layer)) { orderedAll=false; break; }
        }
    }
    QStringList next=ids;
    if (!orderedAll) {
        next.removeDuplicates();
        for (const auto& id:std::as_const(next))
            if (!visible(id)) return false;
        if (next==m_selection) return true;
    }
    m_grid->changedSelectionId.clear();
    m_grid->denseSelection=!next.isEmpty() && next.size()==m_objects.size();
    m_grid->excluded.clear();
    m_selection=next;
    m_selected=m_selection.value(0);
    ++m_revision;
    emit changed();
    return true;
}

void SceneModel::clear()
{
    if (QThread::currentThread() != thread() || (m_objects.isEmpty() && m_hidden.isEmpty())) return;
    m_objects.clear();
    m_grid->reset(m_objects,m_revision+1);
    m_hidden.clear();
    publish();
}
}
