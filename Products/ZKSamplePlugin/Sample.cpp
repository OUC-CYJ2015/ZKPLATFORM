#include <ICommandService.h>
#include <IPluginCommands.h>
#include <IPluginRibbon.h>
#include <IRenderService.h>
#include <ISelectionService.h>

using namespace ZKPluginRuntime;

class Sample final : public QObject, public IZKPlugin, public IPluginCommands, public IPluginRibbon
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ZK_PLUGIN_IID FILE "sample.json")
    Q_INTERFACES(ZKPluginRuntime::IZKPlugin ZKPluginRuntime::IPluginCommands ZKPluginRuntime::IPluginRibbon)

    IZKPluginContext* context = nullptr;
    QString document;
public:
    QVector<RibbonPage> ribbonPages() const override
    {
        RibbonButton fit{QStringLiteral("fit_selection"), QStringLiteral(":/com.zkun.sample/fit.svg"), QStringLiteral("Ctrl+Alt+F")};
        RibbonPanel panel{tr("视图操作"), {fit}};
        return {{tr("光伏示范"), {panel}}};
    }

    QVector<CommandDescriptor> commands() const override
    {
        return {{QStringLiteral("fit_selection"), tr("定位选中对象")}};
    }
    bool enabled(const QString& key) const override
    {
        return key == QStringLiteral("fit_selection") && context && !document.isEmpty() &&
            projectService(*context)->documentId() == document &&
            !renderService(*context)->activeViewId().isEmpty() &&
            !selectionService(*context)->selectedIds().isEmpty();
    }
    bool run(const QString& key, QString*) override
    {
        return enabled(key) && renderService(*context)->fitSelection();
    }

    bool initialize(IZKPluginContext& host, QString* error) noexcept override
    {
        if (!projectService(host) || !commandService(host) || !selectionService(host) || !renderService(host)) {
            if (error) *error = QStringLiteral("Missing host services");
            return false;
        }
        context = &host;
        return true;
    }

    bool activate(QString* error) noexcept override
    {
        auto* project = projectService(*context);
        auto* render = renderService(*context);
        const auto handle = project->documentId();
        if (handle.isEmpty() || render->activeViewId().isEmpty() ||
            (!document.isEmpty() && document != handle) ||
            (document.isEmpty() && !project->objectIds().isEmpty())) {
            if (error) *error = QStringLiteral("Expected a fresh demo project and ready 3D view");
            return false;
        }
        QStringList ids;
        QVector<ObjectEdit> batch;
        for (int i = 0; i < 100; ++i) {
            ObjectData panel;
            panel.id = QStringLiteral("sample-pv-%1").arg(i);
            panel.name = QStringLiteral("PV %1").arg(i + 1);
            panel.geometry = Geometry::Box;
            panel.vertices = {{2.4 * (i % 10), 1.5 * (i / 10), 0.5}};
            panel.size = {2, 1, 0.12};
            ids.append(panel.id);
            batch.append({ObjectEdit::Action::Add, panel});
        }
        if (document.isEmpty() && !project->commit(handle, batch, error)) return false;
        document = handle;
        if (!selectionService(*context)->select(ids, SelectionMode::Replace) || !render->fitSelection()) {
            if (error) *error = QStringLiteral("Cannot select or frame demo array");
            return false;
        }
        return true;
    }
    bool deactivate(QString*) noexcept override { return true; }
    bool canUnload(QString*) const noexcept override { return true; }
    void shutdown() noexcept override { document.clear(); context = nullptr; }
};
#include "Sample.moc"
