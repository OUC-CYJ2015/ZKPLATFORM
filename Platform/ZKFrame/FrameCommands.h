#pragma once
#include "FrameRibbon.h"
#include <IPluginCommands.h>
#include <QRegularExpression>
#include <utility>

namespace ZKHost
{
class FrameCommands final : public ZKPluginRuntime::ICommandHost
{
    ZKApp::CommandService& service;
    QSet<QString> staged;
    FrameRibbon* ribbon;
public:
    explicit FrameCommands(ZKApp::CommandService& commands, FrameRibbon* ui = nullptr) : service(commands), ribbon(ui) {}

    ~FrameCommands() override
    {
        // Forced application exit may bypass a rejected close event.
        for (const auto& owner : staged.values()) remove(owner);
    }
    bool stage(const QString& owner, ZKPluginRuntime::IPluginCommands& provider, QString* error) override
    {
        static const QRegularExpression valid(QStringLiteral("\\A[a-z][a-z0-9_]{0,63}\\z"));
        QVector<ZKApp::CommandService::Contribution> batch;
        try {
            const auto items = provider.commands();
            for (const auto& item : items) {
                const auto key = item.key;
                if (!valid.match(key).hasMatch()) {
                    if (error) *error = QStringLiteral("Invalid command key: ") + key;
                    return false;
                }
                batch.append({owner + QLatin1Char('.') + key, item.title,
                    [&provider, key](QString* reason) { return provider.run(key, reason); },
                    [&provider, key] { return provider.enabled(key); }});
            }
        } catch (...) {
            if (error) *error = QStringLiteral("Command enumeration failed: ") + owner;
            return false;
        }
        if (!service.stageCommands(owner, batch, error)) return false;
        if (ribbon) {
            auto* layout = dynamic_cast<ZKPluginRuntime::IPluginRibbon*>(&provider);
            if (layout && !ribbon->stage(owner, *layout, error)) {
                service.removeCommands(owner);
                return false;
            }
        }
        staged.insert(owner);
        return true;
    }
    void enable(const QString& owner) override
    {
        if (service.setCommandsActive(owner, true) && ribbon) ribbon->enable(owner);
    }
    bool suspend(const QString& owner) override
    {
        if (!service.setCommandsActive(owner, false)) return false;
        if (ribbon) ribbon->suspend(owner);
        return true;
    }
    void remove(const QString& owner) override
    {
        if (ribbon) ribbon->remove(owner);
        if (service.removeCommands(owner)) staged.remove(owner);
    }
};
}
