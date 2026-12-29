#include <ICommandService.h>
#include <IRenderService.h>
#include <ISelectionService.h>
#include <IZKPlugin.h>
#include <ILogService.h>

class Fixture final : public QObject, public ZKPluginRuntime::IZKPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ZK_PLUGIN_IID FILE "fixture.json")
    Q_INTERFACES(ZKPluginRuntime::IZKPlugin)
public:
    bool initialize(ZKPluginRuntime::IZKPluginContext& context, QString*) noexcept override
    {
        ready = context.service(QStringLiteral("test"), 1, 0) != nullptr;
        if (!ready) {
            auto* log = ZKPluginRuntime::logService(context);
            ready = log && log->write(ZKPluginRuntime::LogLevel::Info,
                QStringLiteral("com.zkun.test.contract"), QStringLiteral("fixture initialized"));
        }
        if (!ready) {
            using namespace ZKPluginRuntime;
            auto* project = projectService(context);
            auto* commands = commandService(context);
            auto* selection = selectionService(context);
            auto* render = renderService(context);
            ready = project && commands && selection && render &&
                commands->execute(QStringLiteral("host.test"), nullptr) &&
                selection->select(project->objectIds(), SelectionMode::Replace) &&
                render->fitSelection();
        }
        return ready;
    }
    bool activate(QString*) noexcept override { return active = ready; }
    bool deactivate(QString*) noexcept override { active = false; return true; }
    bool canUnload(QString*) const noexcept override { return !active; }
    void shutdown() noexcept override { ready = false; }

private:
    bool ready = false;
    bool active = false;
};

#include "Fixture.moc"
