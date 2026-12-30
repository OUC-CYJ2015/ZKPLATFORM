#include <QSet>
#include <QJsonArray>
#include <IPluginDataService.h>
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
    static QString panelId(int i) { return QStringLiteral("sample-pv-%1").arg(i); }
    static const QJsonObject& ownership()
    {
        static const QJsonObject tags{
            {QStringLiteral("pluginId"), QStringLiteral("com.zkun.sample")},
            {QStringLiteral("objectType"), QStringLiteral("pv.module")},
            {QStringLiteral("arrayId"), QStringLiteral("demo-array-001")},
            {QStringLiteral("schemaVersion"), 1}};
        return tags;
    }
    static bool owned(const ObjectData& panel)
    {
        const auto& tags = ownership();
        for (auto it = tags.begin(); it != tags.end(); ++it)
            if (panel.attributes.value(it.key()) != it.value()) return false;
        return true;
    }

    // Keep periodic availability checks bounded even in large mixed projects.
    static QStringList components(IProjectService& project)
    {
        QStringList ids;
        ObjectData panel;
        for (int i = 0; i < 100; ++i)
            if (project.object(panelId(i), panel) && owned(panel)) ids.append(panel.id);
        return ids;
    }

    bool create(IProjectService& project, QString* error)
    {
        const auto document = project.documentId();
        constexpr int rows = 10, columns = 10;
        constexpr double width = 2, height = 1, depth = 0.12, pitchX = 2.4, pitchY = 1.5;
        QJsonArray ids;
        QVector<ObjectEdit> batch;
        for (int i = 0; i < rows * columns; ++i) {
            ObjectData panel;
            panel.id = panelId(i);
            ids.append(panel.id);
            panel.name = QStringLiteral("PV %1").arg(i + 1);
            panel.attributes = ownership();
            panel.geometry = Geometry::Box;
            panel.vertices = {{pitchX * (i % columns), pitchY * (i / columns), 0.5}};
            panel.size = {width, height, depth};
            batch.append({ObjectEdit::Action::Add, panel});
        }
        const QJsonObject data{{"arrayId", ownership().value("arrayId")}, {"rows", rows}, {"columns", columns},
            {"moduleSize", QJsonArray{width, height, depth}}, {"pitch", QJsonArray{pitchX, pitchY}},
            {"objectIds", ids}};
        return pluginDataService(*context)->commit(document, {}, {1, data}, batch, error);
    }

    bool removeArray(IProjectService& project, QString* error)
    {
        const auto document = project.documentId();
        const auto ids = components(project);
        const QSet<QString> targets(ids.cbegin(), ids.cend());
        QVector<ObjectEdit> batch;
        // RemoveSubtree also removes descendants. Reject foreign children before editing.
        const auto all = project.objectIds();
        for (const auto& id : all) {
            ObjectData item;
            if (!project.object(id, item)) return false;
            if (targets.contains(item.parentId)) {
                if (!targets.contains(id)) {
                    if (error) *error = tr("示范组件下存在其他对象，请先解除父子关系。");
                    return false;
                }
            } else if (targets.contains(id)) {
                batch.append({ObjectEdit::Action::RemoveSubtree, item});
            }
        }
        auto* service = pluginDataService(*context);
        PluginDataSnapshot current;
        if (batch.isEmpty() || !service->read(document, current, error)) return false;
        PluginDataSnapshot next;
        if (current.schemaVersion) {
            if (current.schemaVersion != 1 || current.data.value("arrayId") != ownership().value("arrayId") ||
                !current.data.value("objectIds").isArray()) return false;
            QJsonArray remaining;
            for (const auto& ref : current.data.value("objectIds").toArray())
                if (!targets.contains(ref.toString())) remaining.append(ref);
            if (!remaining.isEmpty()) {
                next = current;
                next.data.insert("objectIds", remaining);
            }
        }
        return service->commit(document, current, next, batch, error);
    }

public:
    QVector<RibbonPage> ribbonPages() const override
    {
        const auto button = [](const QString& key, const QString& icon, const QString& shortcut = {}) {
            return RibbonButton{key, QStringLiteral(":/com.zkun.sample/") + icon + QStringLiteral(".svg"), shortcut};
        };
        RibbonPanel model{tr("阵列建模"), {button("create_array", "create"), button("clear_array", "remove")}};
        RibbonPanel selection{tr("选择与定位"), {button("select_all", "select"), button("clear_selection", "clear"),
            button("fit_selection", "fit", "Ctrl+Alt+F")}};
        RibbonPanel display{tr("显示控制"), {button("show_layer", "show"), button("hide_layer", "hide")}};
        return {{tr("光伏示范"), {model, selection, display}}};
    }

    QVector<CommandDescriptor> commands() const override
    {
        return {{"create_array", tr("创建光伏阵列")}, {"clear_array", tr("清除示范阵列")},
                {"select_all", tr("选择全部组件")}, {"clear_selection", tr("清除选择")},
                {"fit_selection", tr("定位选中对象")}, {"show_layer", tr("显示设备层")},
                {"hide_layer", tr("隐藏设备层")}};
    }

    bool enabled(const QString& key) const override
    {
        if (!context) return false;
        auto& project = *projectService(*context);
        if (project.documentId().isEmpty() || renderService(*context)->activeViewId().isEmpty()) return false;
        if (key == "create_array" || key == "clear_array") {
            PluginDataSnapshot current;
            if (!pluginDataService(*context)->read(project.documentId(), current, nullptr)) return false;
            if (current.schemaVersion && (key == "create_array" || current.schemaVersion != 1 ||
                current.data.value("arrayId") != ownership().value("arrayId"))) return false;
        }
        if (key == "create_array") {
            ObjectData existing;
            for (int i = 0; i < 100; ++i)
                if (project.object(panelId(i), existing)) return false;
            return true;
        }
        if (key == "select_all" || key == "clear_array") return !components(project).isEmpty();
        if (key == "fit_selection" || key == "clear_selection")
            return !selectionService(*context)->selectedIds().isEmpty();
        return key == "show_layer" || key == "hide_layer";
    }

    bool run(const QString& key, QString* error) override
    {
        if (!enabled(key)) return false;
        auto& project = *projectService(*context);
        auto* selection = selectionService(*context);
        auto* render = renderService(*context);
        if (key == "create_array") return create(project, error);
        if (key == "clear_array") return removeArray(project, error);
        if (key == "select_all") return selection->select(components(project), SelectionMode::Replace);
        if (key == "clear_selection") return selection->clear();
        if (key == "fit_selection") return render->fitSelection();
        return render->setLayerVisible(Layer::Equipment, key == "show_layer");
    }

    bool initialize(IZKPluginContext& host, QString* error) noexcept override
    {
        if (!pluginDataService(host) || !projectService(host) || !commandService(host) || !selectionService(host) || !renderService(host)) {
            if (error) *error = QStringLiteral("Missing host services");
            return false;
        }
        context = &host;
        return true;
    }

    bool activate(QString* error) noexcept override
    {
        if (context && !projectService(*context)->documentId().isEmpty() &&
            !renderService(*context)->activeViewId().isEmpty()) return true;
        if (error) *error = tr("请先打开工程和三维视口。");
        return false;
    }
    bool deactivate(QString*) noexcept override { return true; }
    bool canUnload(QString*) const noexcept override { return true; }
    void shutdown() noexcept override { context = nullptr; }
};
#include "Sample.moc"
