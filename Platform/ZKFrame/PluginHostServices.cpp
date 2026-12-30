#include "PluginHostServices.h"
#include <QThread>

namespace ZKHost
{
namespace
{
QStringList serviceIds()
{
    using namespace SDK::Services;
    return {project(), command(), selection(), render()};
}

template<class To, class From>
To convert(const From& input)
{
    To out;
    out.id = input.id;
    out.name = input.name;
    out.parentId = input.parentId;
    out.type = input.type;
    out.geometry = static_cast<decltype(out.geometry)>(input.geometry);
    out.layer = static_cast<decltype(out.layer)>(input.layer);
    out.vertices.reserve(input.vertices.size());
    for (const auto& p : input.vertices)
        out.vertices.push_back({p.x, p.y, p.z});
    out.indices = input.indices;
    out.size = {input.size.x, input.size.y, input.size.z};
    out.radius = input.radius;
    out.color = input.color;
    out.visible = input.visible;
    out.attributes = input.attributes;
    return out;
}
}

PluginHostServices::PluginHostServices(ZKApp::DocumentManager& docs,
    ZKApp::CommandService& commands, ZKRender::SceneModel& scene)
    : m_documents(&docs), m_commands(&commands), m_scene(&scene) {}

bool PluginHostServices::publish(SDK::ServiceRegistry& registry, QString* error)
{
    QStringList added;
    for (const auto& id : serviceIds()) {
        if (!registry.registerService(id, 1, 0, this, error)) {
            for (const auto& key : added)
                registry.unregisterService(key, 1, this);
            return false;
        }
        added.append(id);
    }
    return true;
}

void PluginHostServices::withdraw(SDK::ServiceRegistry& registry)
{
    for (const auto& id : serviceIds())
        registry.unregisterService(id, 1, this);
}

bool PluginHostServices::local() const noexcept { return QThread::currentThread() == thread(); }
ZKApp::ZKDocument* PluginHostServices::document() const noexcept
{
    return local() && m_documents ? m_documents->currentDocument() : nullptr;
}
QString PluginHostServices::projectId() const noexcept
{
    auto* doc = document();
    return doc ? doc->projectId() : QString{};
}
QString PluginHostServices::documentId() const noexcept
{
    auto* doc = document();
    return doc ? doc->id() : QString{};
}
QStringList PluginHostServices::objectIds() const noexcept
{
    auto* doc = document();
    return doc ? doc->scene().objects.keys() : QStringList{};
}
bool PluginHostServices::object(const QString& id, SDK::ObjectData& out) const noexcept
{
    // A caller may refresh a record in place with object(out.id, out).
    if (auto* doc = document()) {
        const auto& objects = doc->scene().objects;
        const auto it = objects.constFind(id);
        if (it != objects.cend()) {
            out = convert<SDK::ObjectData>(*it);
            return true;
        }
    }
    out = {};
    return false;
}
bool PluginHostServices::commit(const QString& handle, const QVector<SDK::ObjectEdit>& edits,
                                QString* error) noexcept
{
    return submit(handle, edits, error, {}, {});
}

bool PluginHostServices::submit(const QString& handle, const QVector<SDK::ObjectEdit>& edits,
                               QString* error, const QString& owner, const QJsonObject& entry) noexcept
{
    if (error) error->clear();
    const auto reject = [error](const QString& reason) {
        if (error) *error = reason;
        return false;
    };
    auto* doc = document();
    if (!doc || doc->id() != handle) return reject(QStringLiteral("No matching document"));
    if (edits.isEmpty() && owner.isEmpty()) return reject(QStringLiteral("Empty edit"));
    ZKApp::ProjectEdit batch;
    for (const auto& edit : edits) {
        const auto& o = edit.object;
        using Action = SDK::ObjectEdit::Action;
        if (edit.action == Action::RemoveSubtree) {
            batch.removeSubtree(o.id);
            continue;
        }
        if (o.geometry < SDK::Geometry::Point || o.geometry > SDK::Geometry::Cylinder ||
            o.layer < SDK::Layer::Terrain || o.layer > SDK::Layer::Helpers)
            return reject(QStringLiteral("Unsupported geometry or layer"));
        auto value = convert<ZKApp::ProjectObject>(o);
        if (edit.action == Action::Add) batch.add(value);
        else if (edit.action == Action::Update) batch.update(value);
        else return reject(QStringLiteral("Unsupported edit"));
    }
    if (!owner.isEmpty()) batch.setPluginData(owner, entry);
    return doc->commit(batch, error);
}

bool PluginHostServices::canUndo() const noexcept { return document() && document()->canUndo(); }
bool PluginHostServices::canRedo() const noexcept { return document() && document()->canRedo(); }
bool PluginHostServices::undo(const QString& handle) noexcept
{
    auto* doc = document();
    return doc && handle == doc->id() && doc->undo();
}
bool PluginHostServices::redo(const QString& handle) noexcept
{
    auto* doc = document();
    return doc && handle == doc->id() && doc->redo();
}

bool PluginHostServices::isRegistered(const QString& id) const noexcept
{
    return local() && m_commands && m_commands->isRegistered(id);
}
bool PluginHostServices::execute(const QString& id, QString* error) noexcept
{
    if (!local() || !m_commands) {
        if (error) *error = QStringLiteral("Command service unavailable");
        return false;
    }
    try {
        return m_commands->executeQuiet(id, error);
    } catch (...) {
        if (error) *error = QStringLiteral("Command handler threw an exception");
        return false;
    }
}

QStringList PluginHostServices::selectedIds() const noexcept
{
    return local() && m_scene ? m_scene->selectedIds() : QStringList{};
}
bool PluginHostServices::select(const QStringList& ids, SDK::SelectionMode mode) noexcept
{
    if (!local() || !m_scene) return false;
    auto next = m_scene->selectedIds();
    switch (mode) {
    case SDK::SelectionMode::Replace: next = ids; break;
    case SDK::SelectionMode::Add: next.append(ids); break;
    case SDK::SelectionMode::Remove: {
        const QSet<QString> removed(ids.cbegin(), ids.cend());
        next.removeIf([&](const QString& id) { return removed.contains(id); });
        break;
    }
    default: return false;
    }
    return m_scene->setSelection(next);
}
bool PluginHostServices::clear() noexcept { return select({}, SDK::SelectionMode::Replace); }

QString PluginHostServices::activeViewId() const noexcept
{
    return local() && m_view && m_view->thread() == thread() && m_ready() ? m_id : QString{};
}
bool PluginHostServices::fitScene() noexcept { return !activeViewId().isEmpty() && m_fit(false); }
bool PluginHostServices::fitSelection() noexcept
{
    return !selectedIds().isEmpty() && refresh() && m_fit(true);
}
bool PluginHostServices::refresh() noexcept { return !activeViewId().isEmpty() && m_refresh(); }
bool PluginHostServices::setLayerVisible(SDK::Layer layer, bool visible) noexcept
{
    using L = ZKRender::SceneLayer;
    if (activeViewId().isEmpty()) return false;
    switch (layer) {
    case SDK::Layer::Terrain: return m_layer(L::Terrain, visible);
    case SDK::Layer::Buildings: return m_layer(L::Buildings, visible);
    case SDK::Layer::Equipment: return m_layer(L::Equipment, visible);
    case SDK::Layer::Analysis: return m_layer(L::Analysis, visible);
    case SDK::Layer::Helpers: return m_layer(L::Helpers, visible);
    }
    return false;
}

QObject* PluginDataScope::service(const QString& name, int major, int minor) const noexcept
{
    if (!host.local()) return nullptr;
    if (name == SDK::Services::pluginData())
        return major == 1 && minor == 0 ? const_cast<PluginDataScope*>(this) : nullptr;
    return common.service(name, major, minor);
}

bool PluginDataScope::read(const QString& document, SDK::PluginDataSnapshot& out, QString* error) const noexcept
{
    out = {};
    if (error) error->clear();
    auto* doc = host.document();
    if (!doc || doc->id() != document || !active) {
        if (error) *error = QStringLiteral("Inactive plugin or stale document");
        return false;
    }
    const auto entry = doc->scene().pluginData.value(id).toObject();
    out.schemaVersion = entry.value("schemaVersion").toInt();
    out.data = entry.value("data").toObject();
    return true;
}

bool PluginDataScope::commit(const QString& document, const SDK::PluginDataSnapshot& expected,
                             const SDK::PluginDataSnapshot& next, const QVector<SDK::ObjectEdit>& edits,
                             QString* error) noexcept
{
    SDK::PluginDataSnapshot current;
    if (!read(document, current, error)) return false;
    if (current.schemaVersion != expected.schemaVersion || current.data != expected.data) {
        if (error) *error = QStringLiteral("Stale plugin data");
        return false;
    }
    if (next.schemaVersion < 0 || (!next.schemaVersion && !next.data.isEmpty()) ||
        (current.schemaVersion && next.schemaVersion && current.schemaVersion != next.schemaVersion)) {
        if (error) *error = QStringLiteral("Invalid or incompatible plugin schema");
        return false;
    }
    QJsonObject entry;
    if (next.schemaVersion) {
        entry = host.document()->scene().pluginData.value(id).toObject();
        entry.insert("schemaVersion", next.schemaVersion);
        entry.insert("data", next.data);
    }
    return host.submit(document, edits, error, id, entry);
}
}
