#pragma once
#include <ICommandService.h>
#include <IPluginDataSchema.h>
#include <IRenderService.h>
#include <ISelectionService.h>
#include <ServiceRegistry.h>
#include <CommandService.h>
#include <ZKDocument.h>
#include <SceneModel.h>
#include <QPointer>
#include <functional>

namespace ZKHost
{
namespace SDK = ZKPluginRuntime;

// Owned by the host. Document and viewport lifetimes are independent of plugin lifetimes.
class PluginHostServices final : public QObject, public SDK::IProjectService,
    public SDK::ICommandService, public SDK::ISelectionService, public SDK::IRenderService
{
    Q_OBJECT
    Q_INTERFACES(ZKPluginRuntime::IProjectService ZKPluginRuntime::ICommandService
                 ZKPluginRuntime::ISelectionService ZKPluginRuntime::IRenderService)
public:
    PluginHostServices(ZKApp::DocumentManager& documents, ZKApp::CommandService& commands,
                       ZKRender::SceneModel& scene);
    bool publish(SDK::ServiceRegistry& registry, QString* error = nullptr);
    void withdraw(SDK::ServiceRegistry& registry);

    QString projectId() const noexcept override;
    QString documentId() const noexcept override;
    QStringList objectIds() const noexcept override;
    bool object(const QString&, SDK::ObjectData&) const noexcept override;
    bool commit(const QString&, const QVector<SDK::ObjectEdit>&, QString*) noexcept override;
    bool canUndo() const noexcept override;
    bool canRedo() const noexcept override;
    bool undo(const QString&) noexcept override;
    bool redo(const QString&) noexcept override;
    bool isRegistered(const QString&) const noexcept override;
    bool execute(const QString&, QString*) noexcept override;
    QStringList selectedIds() const noexcept override;
    bool select(const QStringList&, SDK::SelectionMode) noexcept override;
    bool clear() noexcept override;
    QString activeViewId() const noexcept override;
    bool fitScene() noexcept override;
    bool fitSelection() noexcept override;
    bool refresh() noexcept override;
    bool setLayerVisible(SDK::Layer, bool) noexcept override;

    // The host updates this binding on active viewport changes.
    template<class View>
    void bindView(const QString& id, View* view)
    {
        m_view = view;
        m_id = id;
        m_ready = [view] { return view->isReady(); };
        m_fit = [view](bool selection) { return selection ? view->fitSelection() : view->fitScene(); };
        m_refresh = [view] { return view->refreshScene(); };
        m_layer = [view](ZKRender::SceneLayer layer, bool visible) {
            return view->setLayerVisible(layer, visible);
        };
    }

private:
    friend class PluginDataScope;
    bool transforming = false;
    bool submit(const QString& handle, const QVector<SDK::ObjectEdit>& edits, QString* error,
                const QString& owner, const QJsonObject& entry) noexcept;
    bool local() const noexcept;
    ZKApp::ZKDocument* document() const noexcept;
    QPointer<ZKApp::DocumentManager> m_documents;
    QPointer<ZKApp::CommandService> m_commands;
    QPointer<ZKRender::SceneModel> m_scene;
    QPointer<QObject> m_view;
    QString m_id;
    std::function<bool()> m_ready, m_refresh;
    std::function<bool(bool)> m_fit;
    std::function<bool(ZKRender::SceneLayer, bool)> m_layer;
};

class PluginDataScope final : public QObject, public SDK::IZKPluginContext, public SDK::IPluginDataService, public SDK::IPluginDataSchema
{
    Q_OBJECT
    Q_INTERFACES(ZKPluginRuntime::IPluginDataService ZKPluginRuntime::IPluginDataSchema)
    const QString id;
    SDK::IZKPluginContext& common;
    PluginHostServices& host;
    SDK::PluginDataDescriptor schema;
    bool active = false, sealed = false, migrating = false;
public:
    PluginDataScope(const QString& owner, SDK::IZKPluginContext& parentContext, PluginHostServices& services)
        : id(owner), common(parentContext), host(services) {}
    int currentSchema() const { return schema.current; }
    void setActive(bool value) { active = value; sealed = true; }
    bool declareSchema(SDK::PluginDataDescriptor descriptor, QString* error) noexcept override;
    SDK::PluginDataStatus status(const QString& document) const noexcept override;
    bool migrate(const QString& document, const SDK::PluginDataSnapshot& expected,
                 const SDK::IPluginDataMigrator& migrator, QString* error) noexcept override;
    QString owner() const noexcept override { return id; }
    QObject* service(const QString& name, int major, int minor) const noexcept override;
    bool read(const QString& document, SDK::PluginDataSnapshot& out, QString* error) const noexcept override;
    bool commit(const QString& document, const SDK::PluginDataSnapshot& expected,
                const SDK::PluginDataSnapshot& next, const QVector<SDK::ObjectEdit>& edits,
                QString* error) noexcept override;
};
}
