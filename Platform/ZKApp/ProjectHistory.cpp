#include "ZKDocument.h"
#include <QJsonDocument>
#include <QJsonArray>

namespace ZKApp
{
namespace
{
ProjectScene metadata(const ProjectScene& scene)
{
    ProjectScene result;
    result.origin = scene.origin;
    result.crs = scene.crs;
    result.hidden = scene.hidden;
    result.pluginData = scene.pluginData;
    return result;
}

// Logical payload estimate, including shared values on both sides of an edit.
qint64 weight(const ProjectScene& part)
{
    qint64 bytes = sizeof(ProjectScene) + 2*part.crs.size() + 64*part.hidden.size();
    if (!part.pluginData.isEmpty())
        bytes += 2*QJsonDocument(part.pluginData).toJson(QJsonDocument::Compact).size();
    for (const auto& o : part.objects) {
        bytes += sizeof(ProjectObject) + sizeof(QString) + 128;
        bytes += 2*(2*o.id.size()+o.name.size()+o.parentId.size()+o.type.size()+o.color.size());
        bytes += o.vertices.size()*sizeof(ProjectPoint) + o.indices.size()*sizeof(quint32);
        if (!o.attributes.isEmpty())
            bytes += 2*QJsonDocument(o.attributes).toJson(QJsonDocument::Compact).size();
    }
    return bytes;
}

SceneChange describe(const ProjectScene& from, const ProjectScene& to)
{
    SceneChange change;
    change.reset = !(from.origin==to.origin) || from.crs!=to.crs;
    change.layersChanged = from.hidden!=to.hidden;
    for (const auto& o : from.objects)
        if (!to.objects.contains(o.id)) change.removed.insert(o.id);
    for (const auto& o : to.objects)
        (from.objects.contains(o.id) ? change.modified : change.added).insert(o.id);
    return change;
}
}

void ZKDocument::writeObject(const QString& id, const ProjectObject* value)
{
    auto old = m_scene.objects.constFind(id);
    const bool relink = old==m_scene.objects.cend() || !value || old->parentId!=value->parentId;
    if (relink && old!=m_scene.objects.cend() && !old->parentId.isEmpty()) {
        auto children = m_children.find(old->parentId);
        children->remove(id);
        if (children->isEmpty()) m_children.erase(children);
    }
    if (!value) {
        m_scene.objects.remove(id);
        return;
    }
    m_scene.objects.insert(id,*value);
    if (relink && !value->parentId.isEmpty()) m_children[value->parentId].insert(id);
}

void ZKDocument::replay(const ProjectScene& from, const ProjectScene& to)
{
    for (const auto& o : from.objects)
        if (!to.objects.contains(o.id)) writeObject(o.id,nullptr);
    for (const auto& o : to.objects) writeObject(o.id,&o);
    m_scene.origin = to.origin;
    m_scene.crs = to.crs;
    m_scene.hidden = to.hidden;
    m_scene.pluginData = to.pluginData;
    m_change = describe(from,to);
}

// Both sides are checked so removing an ownership tag or replaying history
// in reverse cannot bypass protection. Metadata is complete even for deltas.
bool ZKDocument::permits(const Delta& delta, QString* error) const
{
    if (!m_activeSchemas) return true;
    auto deny = [&](const QString& owner) {
        if (error) *error = tr("插件未激活或数据版本过高，分区和关联对象只读 %1").arg(owner);
        return false;
    };
    const auto check = [&](const ProjectScene& side, const ProjectScene& other) {
        for (auto it = side.pluginData.begin(); it != side.pluginData.end(); ++it) {
            const auto entry = it.value().toObject();
            if (m_activeSchemas->value(it.key()) >= entry.value("schemaVersion").toInt()) continue;
            if (it.value() != other.pluginData.value(it.key())) return deny(it.key());
            if (side.objects.isEmpty() && other.objects.isEmpty()) continue;
            const auto refs = entry.value("data").toObject().value("objectIds").toArray();
            for (const auto& ref : refs) {
                const auto id = ref.toString();
                if (side.objects.contains(id) || other.objects.contains(id)) return deny(it.key());
            }
        }
        for (const auto& object : side.objects) {
            const auto owner = object.attributes.value("pluginId").toString();
            if (!owner.isEmpty() && (!m_activeSchemas->contains(owner) ||
                m_activeSchemas->value(owner) < side.pluginData.value(owner).toObject().value("schemaVersion").toInt()))
                return deny(owner);
        }
        return true;
    };
    return check(delta.before,delta.after) && check(delta.after,delta.before);
}

bool ZKDocument::applyScene(const ProjectScene& next, QString* error)
{
    if (!next.valid(error)) return false;
    Delta delta{metadata(m_scene),metadata(next)};
    for (const auto& o : scene().objects) {
        auto it = next.objects.constFind(o.id);
        if (it==next.objects.cend() || !(*it==o)) delta.before.objects.insert(o.id,o);
    }
    for (const auto& o : next.objects) {
        auto it = delta.before.objects.constFind(o.id);
        if (it!=delta.before.objects.cend() || !m_scene.objects.contains(o.id))
            delta.after.objects.insert(o.id,o);
    }
    if (delta.before.objects.isEmpty() && delta.after.objects.isEmpty() &&
        next.origin==m_scene.origin && next.crs==m_scene.crs && next.hidden==m_scene.hidden &&
        next.pluginData==m_scene.pluginData) return true;
    if (!permits(delta,error)) return false;
    replay(delta.before,delta.after);
    record(std::move(delta));
    return true;
}

bool ZKDocument::canModifyObject(const QString& id) const
{
    const auto it=m_scene.objects.constFind(id);
    if (it==m_scene.objects.cend()) return false;
    if (!m_activeSchemas) return true;
    Delta check{metadata(m_scene),metadata(m_scene)};
    check.before.objects.insert(id,*it);
    return permits(check);
}

bool ZKDocument::updateObject(const ProjectObject& object)
{
    auto it = m_scene.objects.constFind(object.id);
    if (it==m_scene.objects.cend() || it->parentId!=object.parentId) return false;
    ProjectEdit edit;
    edit.update(object);
    return commit(edit);
}

bool ZKDocument::commit(const ProjectEdit& edit, QString* error)
{
    Delta delta{metadata(m_scene),metadata(m_scene)};
    QSet<QString> touched;
    auto remember = [&](const QString& id) {
        if (touched.contains(id)) return;
        touched.insert(id);
        auto it = m_scene.objects.constFind(id);
        if (it!=m_scene.objects.cend()) delta.before.objects.insert(id,*it);
    };
    // No signals or event processing until all commands and parent links validate.
    auto rollback = [&](const QString& reason) {
        for (const auto& id : std::as_const(touched)) {
            auto it = delta.before.objects.constFind(id);
            writeObject(id,it==delta.before.objects.cend() ? nullptr : &*it);
        }
        if (error) *error = reason;
        return false;
    };
    for (const auto& op : edit.operations) {
        if (auto w = std::get_if<ProjectEdit::Write>(&op)) {
            const auto& o = w->object;
            if (o.id.trimmed().isEmpty() || m_scene.objects.contains(o.id)==w->insert)
                return rollback(tr("对象 ID 无效、重复或缺失 %1").arg(o.id));
            remember(o.id);
            writeObject(o.id,&o);
            if (!m_scene.canUpdate(o)) return rollback(tr("对象几何无效 %1").arg(o.id));
        } else if (auto r = std::get_if<ProjectEdit::Remove>(&op)) {
            if (!m_scene.objects.contains(r->id)) return rollback(tr("对象不存在 %1").arg(r->id));
            QStringList pending{r->id};
            while (!pending.isEmpty()) {
                const auto id = pending.takeLast();
                if (!m_scene.objects.contains(id)) continue;
                remember(id);
                pending.append(m_children.value(id).values());
                writeObject(id,nullptr);
            }
        } else if (auto data = std::get_if<ProjectEdit::PluginData>(&op)) {
            if (data->entry.isEmpty()) delta.after.pluginData.remove(data->owner);
            else {
                if (!ProjectScene::validPluginData({{data->owner, data->entry}}))
                    return rollback(tr("无效插件数据 %1").arg(data->owner));
                delta.after.pluginData.insert(data->owner, data->entry);
            }
        } else {
            const auto& l = std::get<ProjectEdit::Layer>(op);
            if (l.layer<ProjectLayer::Terrain || l.layer>ProjectLayer::Helpers)
                return rollback(tr("未知图层"));
            if (l.visible) delta.after.hidden.remove(l.layer);
            else delta.after.hidden.insert(l.layer);
        }
    }
    // Allow forward references within a transaction. Unchanged chains are already valid.
    QSet<QString> checked;
    for (const auto& key : std::as_const(touched)) {
        auto it = m_scene.objects.constFind(key);
        if (it==m_scene.objects.cend()) continue;
        auto old = delta.before.objects.constFind(key);
        if (old!=delta.before.objects.cend() && old->parentId==it->parentId) continue;
        QSet<QString> path;
        auto id = key;
        while (!id.isEmpty() && !checked.contains(id)) {
            auto parent = m_scene.objects.constFind(id);
            if (parent==m_scene.objects.cend() || path.contains(id))
                return rollback(tr("父对象缺失或循环引用 %1").arg(id));
            path.insert(id);
            id = parent->parentId;
        }
        checked.unite(path);
    }
    QSet<QString> unchanged;
    for (const auto& id : std::as_const(touched)) {
        auto it = m_scene.objects.constFind(id);
        if (it==m_scene.objects.cend()) continue;
        auto old = delta.before.objects.constFind(id);
        if (old!=delta.before.objects.cend() && *old==*it) { delta.before.objects.remove(id); unchanged.insert(id); }
        else delta.after.objects.insert(id,*it);
    }
    if (delta.before.objects.isEmpty() && delta.after.objects.isEmpty() &&
        delta.after.hidden==m_scene.hidden && delta.after.pluginData==m_scene.pluginData) return true;
    touched.subtract(unchanged);
    QString denial;
    if (!permits(delta,&denial)) return rollback(denial);
    m_scene.pluginData = delta.after.pluginData;
    m_scene.hidden = delta.after.hidden;
    m_change = describe(delta.before,delta.after);
    record(std::move(delta));
    return true;
}

void ZKDocument::record(Delta delta)
{
    if (m_saved>m_cursor) m_saved = -1;
    while (m_cursor < m_history.size()) m_bytes -= m_history.takeLast().bytes;
    delta.bytes = weight(delta.before)+weight(delta.after)+sizeof(qint64);
    m_bytes += delta.bytes;
    m_history.append(std::move(delta));
    ++m_cursor;
    trimHistory();
    notifyScene();
}

void ZKDocument::trimHistory()
{
    while (m_history.size()>100 || m_bytes>m_budget) {
        if (m_cursor > 0) {
            m_bytes -= m_history.takeFirst().bytes;
            --m_cursor;
            if (m_saved>=0) --m_saved;
        } else {
            m_bytes -= m_history.takeLast().bytes;
            if (m_saved>m_history.size()) m_saved = -1;
        }
    }
}

void ZKDocument::setHistoryBudget(qint64 bytes)
{
    m_budget = bytes<0 ? 0 : bytes;
    trimHistory();
    emit changed();
}

void ZKDocument::clearHistory()
{
    m_saved = m_saved==m_cursor ? 0 : -1;
    m_cursor = 0;
    m_history.clear();
    m_bytes = 0;
    emit changed();
}

bool ZKDocument::undo()
{
    if (!canUndo()) return false;
    const auto& delta = m_history.at(--m_cursor);
    replay(delta.after,delta.before);
    notifyScene();
    return true;
}

bool ZKDocument::redo()
{
    if (!canRedo()) return false;
    const auto& delta = m_history.at(m_cursor++);
    replay(delta.before,delta.after);
    notifyScene();
    return true;
}
}
