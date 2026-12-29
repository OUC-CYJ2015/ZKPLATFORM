#include <IZKPlugin.h>

class Fixture final : public QObject, public ZKPluginRuntime::IZKPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ZK_PLUGIN_IID FILE "fixture.json")
    Q_INTERFACES(ZKPluginRuntime::IZKPlugin)
public:
    bool initialize(ZKPluginRuntime::IZKPluginContext& context, QString*) noexcept override
    {
        ready = context.service(QStringLiteral("test"), 1, 0) != nullptr;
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
