#pragma once
#include "FramePlugins.h"
#include "PluginBrowser.h"
#include <ProjectDocumentService.h>
#include <RenderViewWidget.h>
#include <ZKMainWindow.h>
#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonArray>
#include <QSaveFile>
#include <QStandardPaths>

namespace ZKHost
{
// Construct after the window, destroy before the application services.
class FramePluginSession
{
    ZKMainWindow& window;
    FrameRibbon ribbon;
    FramePlugins runtime;
    PluginBrowserEntry browserEntry;
    QPointer<RenderViewWidget> view, originalView;
    QStringList executed;
    QJsonObject arraySnapshot;
    QTimer poll;
    QString document, firstView, secondView, failure;
    enum class Stage { Create, Activate, FirstFrame, Switch, SecondFrame };
    Stage stage = Stage::Create;
    quint64 frame = 0;
    int ticks = 0;
    bool smoke = false, passed = false, emptyDemo = false;

    void fail(const QString& reason)
    {
        poll.stop();
        failure = reason;
        qCritical() << "Plugin demo failed" << reason;
        window.setStatusText(reason);
        if (smoke) QCoreApplication::exit(2);
    }

    bool trigger(const QString& id)
    {
        ribbon.refresh();
        auto* action = window.findChild<QAction*>(id);
        if (!action || !action->isEnabled()) return false;
        bool ok = false;
        auto watch = QObject::connect(window.commandService(), &ZKApp::CommandService::commandFinished,
            &poll, [&](const QString& key, bool success) { if (key == id) ok = success; });
        action->trigger();
        QObject::disconnect(watch);
        if (ok && !executed.contains(id)) executed.append(id);
        return ok;
    }

    QJsonObject sampleData() const
    {
        const auto* doc = window.projectDocumentService()->currentProject();
        return doc ? doc->scene().pluginData.value(runtime.sample()).toObject() : QJsonObject{};
    }

    void step()
    {
        auto& host = runtime.services;
        auto& manager = runtime.manager;
        const auto sample = runtime.sample();
        const auto fit = sample + QStringLiteral(".fit_selection");
        const auto create = sample + QStringLiteral(".create_array");
        const auto selectAll = sample + QStringLiteral(".select_all");
        QString error;
        if (++ticks > 450) return fail(QStringLiteral("Viewport timeout"));
        if (stage == Stage::Create) {
            stage = Stage::Activate;
            if (!host.documentId().isEmpty() || !host.execute(QStringLiteral("new_project"), &error))
                return fail(QStringLiteral("Expected empty session: ") + error);
            document = host.documentId();
            if (document.isEmpty()) return fail(QStringLiteral("Missing new document"));
            return;
        }
        if (host.documentId() != document) return fail(QStringLiteral("Project changed"));
        const auto active = host.activeViewId();
        if (active.isEmpty() || !view || !view->completedFrames()) return;
        if (stage == Stage::Activate) {
            stage = Stage::FirstFrame;
            firstView = active;
            originalView = view;
            if (!manager.activate(sample, &error) || !host.objectIds().isEmpty())
                return fail(QStringLiteral("Expected an empty demo project: ") + error);
            if (!emptyDemo && (!trigger(create) || host.objectIds().size() != 100 ||
                !trigger(selectAll) || host.selectedIds().size() != 100 || !trigger(fit)))
                return fail(QStringLiteral("Create, select or fit failed"));
            if (!smoke) {
                poll.stop();
                return;
            }
            arraySnapshot = sampleData();
            auto data = arraySnapshot.value("data").toObject();
            const auto refs = data.value("objectIds").toArray();
            auto remaining = host.objectIds();
            for (const auto& ref : refs)
                if (!remaining.removeOne(ref.toString())) return fail(QStringLiteral("Unknown or duplicate array reference"));
            if (arraySnapshot.value("schemaVersion") != 2 || data.value("lengthUnit") != "m" || data.value("rows") != 10 ||
                data.value("columns") != 10 || !remaining.isEmpty())
                return fail(QStringLiteral("Missing array parameters"));
            if (window.commandService()->isEnabled(create) ||
                !trigger(sample + QStringLiteral(".clear_selection")) || !host.selectedIds().isEmpty() ||
                window.commandService()->isEnabled(fit) || !trigger(selectAll) || !trigger(fit))
                return fail(QStringLiteral("Selection or duplicate guard failed"));
            frame = view->completedFrames();
            return;
        }
        if (stage == Stage::FirstFrame) {
            if (active != firstView) return fail(QStringLiteral("Unexpected viewport change"));
            if (view->completedFrames() <= frame) return;
            if (!manager.pause(sample, &error) || host.isRegistered(fit) || window.findChild<QAction*>(fit) || host.objectIds().size() != 100 ||
                sampleData() != arraySnapshot || host.undo(document) || host.objectIds().size() != 100 ||
                sampleData() != arraySnapshot)
                return fail(QStringLiteral("Pause or history: ") + error);
            auto* action = window.findChild<QAction*>(QStringLiteral("zk.action.new_3d_viewport"));
            if (!action || !action->isEnabled()) return fail(QStringLiteral("No viewport action"));
            stage = Stage::Switch;
            action->trigger();
            return;
        }
        if (active == firstView) return;
        if (stage == Stage::Switch) {
            secondView = active;
            stage = Stage::SecondFrame;
            if (!manager.activate(sample, &error) || !trigger(sample + QStringLiteral(".hide_layer")) ||
                !originalView || !originalView->isLayerVisible(ZKRender::SceneLayer::Equipment) ||
                view->isLayerVisible(ZKRender::SceneLayer::Equipment) ||
                !trigger(sample + QStringLiteral(".show_layer")) ||
                !view->isLayerVisible(ZKRender::SceneLayer::Equipment) ||
                !trigger(selectAll) || !trigger(fit) || host.selectedIds().size() != 100 ||
                host.objectIds().size() != 100) return fail(QStringLiteral("Second view: ") + error);
            frame = view->completedFrames();
            return;
        }
        if (active != secondView || view->completedFrames() <= frame) return;
        poll.stop();
        if (!trigger(sample + QStringLiteral(".clear_array")) || !host.objectIds().isEmpty() ||
            !sampleData().isEmpty() || !host.undo(document) || host.objectIds().size() != 100 ||
            sampleData() != arraySnapshot || !host.redo(document) || !host.objectIds().isEmpty() ||
            !sampleData().isEmpty() || !host.undo(document) || host.objectIds().size() != 100 ||
            sampleData() != arraySnapshot)
            return fail(QStringLiteral("Clear or restore failed"));
        if (!host.execute(QStringLiteral("close_project"), &error) ||
            !host.documentId().isEmpty() || !host.activeViewId().isEmpty() ||
            !host.selectedIds().isEmpty() || window.commandService()->isEnabled(fit)) return fail(QStringLiteral("Close project: ") + error);
        passed = true;
        QCoreApplication::exit(0);
    }

public:
    explicit FramePluginSession(ZKMainWindow& w)
        : window(w), ribbon(*w.ribbonBar(), w, *w.commandService()),
          runtime(QCoreApplication::applicationDirPath() + QStringLiteral("/Plugins"),
            *w.projectDocumentService(), *w.commandService(), *w.renderScene(), &ribbon),
          browserEntry(*w.ribbonBar(), w, runtime)
    {
        window.setHostHooks([this](const QString& id, RenderViewWidget* current) {
            view = current;
            runtime.services.bindView(id, current);
        }, [this] {
            if (runtime.stop()) return true;
            window.setStatusText(QStringLiteral("Plugin shutdown blocked"));
            return false;
        });
        const auto args = QCoreApplication::arguments();
        smoke = args.contains(QStringLiteral("--plugin-smoke"));
        emptyDemo = !smoke && args.contains(QStringLiteral("--plugin-empty"));
        const bool demo = smoke || emptyDemo || args.contains(QStringLiteral("--plugin-demo"));
        const auto config = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        const bool ready = runtime.start(demo, config.isEmpty() ? QString() :
            QDir(config).filePath(QStringLiteral("plugin-startup.ini")));
        if (demo) {
            QObject::connect(&poll, &QTimer::timeout, &poll, [this, ready] {
                if (!ready) return fail(QStringLiteral("Sample plugin unavailable"));
                step();
            });
            poll.start(100);
        }
    }
    bool finish()
    {
        poll.stop();
        const bool clean = runtime.stop();
        if (!smoke) return clean;
        const auto status = runtime.manager.status(runtime.sample());
        bool removed = true;
        for (const auto& id : executed)
            removed = removed && !window.findChild<QAction*>(id) && !runtime.services.isRegistered(id);
        const auto upgrade = runtime.sample() + QStringLiteral(".upgrade_array");
        removed = removed && !window.findChild<QAction*>(upgrade) && !runtime.services.isRegistered(upgrade);
        const bool ok = passed && clean && removed && executed.size() == 7 && runtime.manager.loadedIds().isEmpty() &&
                        !window.findChild<QAction*>(runtime.sample() + QStringLiteral(".fit_selection")) &&
                        !runtime.services.isRegistered(runtime.sample() + QStringLiteral(".fit_selection")) &&
                        status.resident && status.state == SDK::PluginState::Unloaded;
        auto report = runtime.manager.diagnostics();
        report.insert(QStringLiteral("smokePassed"), ok);
        report.insert(QStringLiteral("executedCommands"), QJsonArray::fromStringList(executed));
        report.insert(QStringLiteral("commandsRemoved"), removed);
        report.insert(QStringLiteral("arraySchemaVersion"), arraySnapshot.value("schemaVersion"));
        report.insert(QStringLiteral("arrayReferences"), arraySnapshot.value("data").toObject().value("objectIds").toArray().size());
        report.insert(QStringLiteral("failure"), failure);
        report.insert(QStringLiteral("firstView"), firstView);
        report.insert(QStringLiteral("secondView"), secondView);
        QSaveFile output(QDir::current().filePath(QStringLiteral("plugin-smoke.json")));
        const auto data = QJsonDocument(report).toJson();
        if (!output.open(QIODevice::WriteOnly) || output.write(data) != data.size() || !output.commit()) {
            qWarning() << output.errorString();
            return false;
        }
        return ok;
    }
    ~FramePluginSession() { window.setHostHooks({}, {}); }
};
}
