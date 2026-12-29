#pragma once
#include "FramePlugins.h"
#include <ProjectDocumentService.h>
#include <RenderViewWidget.h>
#include <ZKMainWindow.h>
#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QTimer>
#include <QJsonDocument>
#include <QSaveFile>

namespace ZKHost
{
// Construct after the window, destroy before the application services.
class FramePluginSession
{
    ZKMainWindow& window;
    FrameRibbon ribbon;
    FramePlugins runtime;
    QPointer<RenderViewWidget> view;
    QTimer poll;
    QString document, firstView, secondView, failure;
    enum class Stage { Create, Activate, FirstFrame, Switch, SecondFrame };
    Stage stage = Stage::Create;
    quint64 frame = 0;
    int ticks = 0;
    bool smoke = false, passed = false;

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
        return ok;
    }

    void step()
    {
        auto& host = runtime.services;
        auto& manager = runtime.manager;
        const auto sample = runtime.sample();
        const auto fit = sample + QStringLiteral(".fit_selection");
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
            if (!manager.activate(sample, &error) || host.objectIds().size() != 100 ||
                host.selectedIds().size() != 100) return fail(QStringLiteral("Sample activation: ") + error);
            if (!smoke) {
                poll.stop();
                return;
            }
            if (!trigger(fit)) return fail(QStringLiteral("First command: ") + error);
            frame = view->completedFrames();
            return;
        }
        if (stage == Stage::FirstFrame) {
            if (active != firstView) return fail(QStringLiteral("Unexpected viewport change"));
            if (view->completedFrames() <= frame) return;
            if (!manager.pause(sample, &error) || host.isRegistered(fit) || window.findChild<QAction*>(fit) || host.objectIds().size() != 100 ||
                !host.undo(document) || !host.objectIds().isEmpty() ||
                !host.redo(document) || host.objectIds().size() != 100)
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
            using SDK::Layer;
            if (!host.setLayerVisible(Layer::Equipment, false) ||
                view->isLayerVisible(ZKRender::SceneLayer::Equipment) ||
                !host.setLayerVisible(Layer::Equipment, true) ||
                !view->isLayerVisible(ZKRender::SceneLayer::Equipment) ||
                !manager.activate(sample, &error) || !trigger(fit) || host.selectedIds().size() != 100 ||
                host.objectIds().size() != 100) return fail(QStringLiteral("Second view: ") + error);
            frame = view->completedFrames();
            return;
        }
        if (active != secondView || view->completedFrames() <= frame) return;
        poll.stop();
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
            *w.projectDocumentService(), *w.commandService(), *w.renderScene(), &ribbon)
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
        const bool demo = smoke || args.contains(QStringLiteral("--plugin-demo"));
        const bool ready = runtime.start(demo);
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
        const bool ok = passed && clean && runtime.manager.loadedIds().isEmpty() &&
                        !window.findChild<QAction*>(runtime.sample() + QStringLiteral(".fit_selection")) &&
                        !runtime.services.isRegistered(runtime.sample() + QStringLiteral(".fit_selection")) &&
                        status.resident && status.state == SDK::PluginState::Unloaded;
        auto report = runtime.manager.diagnostics();
        report.insert(QStringLiteral("smokePassed"), ok);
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
