#pragma once
#include <CommandService.h>
#include <IPluginRibbon.h>
#include <ZKRibbonBar.h>
#include <ZKRibbonPanel.h>
#include <QAction>
#include <QPointer>
#include <QShortcut>
#include <QStyle>
#include <QTimer>
#include <QDebug>

namespace ZKHost
{
// Owned by the frame session. All actions and pages belong to the host.
class FrameRibbon final : public QObject
{
    struct Layout {
        QVector<ZKPluginRuntime::RibbonPage> pages;
        QList<QPointer<ZKRibbonCategory>> tabs;
        QList<QPointer<QAction>> actions;
        bool active = false;
    };
    QMap<QString, Layout> layouts;
    ZKRibbonBar& bar;
    QWidget& window;
    ZKApp::CommandService& commands;
    QTimer timer;

    bool conflict(const QKeySequence& key) const
    {
        auto overlaps = [&](const QKeySequence& other) {
            return !other.isEmpty() && (key.matches(other) != QKeySequence::NoMatch ||
                                       other.matches(key) != QKeySequence::NoMatch);
        };
        auto actions = window.findChildren<QAction*>();
        actions.append(window.actions());
        for (auto* action : actions)
            for (const auto& shortcut : action->shortcuts())
                if (overlaps(shortcut)) return true;
        for (auto* shortcut : window.findChildren<QShortcut*>())
            for (const auto& other : shortcut->keys())
                if (overlaps(other)) return true;
        return false;
    }

    void build(const QString& owner, Layout& layout)
    {
        for (const auto& page : layout.pages) {
            auto* tab = bar.addCategoryPage(page.title);
            layout.tabs.append(tab);
            tab->setObjectName(owner + QStringLiteral(".page.") + QString::number(layout.tabs.size()));
            for (const auto& group : page.panels) {
                auto* panel = tab->addPanel(group.title);
                for (const auto& button : group.buttons) {
                    const auto id = owner + QLatin1Char('.') + button.key;
                    QIcon icon;
                    if (!button.icon.isEmpty()) icon = QIcon(button.icon);
                    if (icon.isNull() || icon.pixmap(32, 32).isNull()) icon = window.style()->standardIcon(QStyle::SP_TitleBarMaxButton);
                    auto* action = new QAction(icon, commands.titleOf(id), tab);
                    action->setObjectName(id);
                    action->setEnabled(false);
                    layout.actions.append(action);
                    if (!button.shortcut.isEmpty()) {
                        const auto key = QKeySequence::fromString(button.shortcut, QKeySequence::PortableText);
                        if (key.toString(QKeySequence::PortableText).isEmpty() || conflict(key))
                            qWarning() << "Ribbon shortcut rejected" << id << button.shortcut;
                        else action->setShortcut(key);
                    }
                    window.addAction(action);
                    connect(action, &QAction::triggered, this, [this, id] {
                        commands.execute(id);
                        refresh();
                    });
                    if (button.large) panel->addLargeAction(action);
                    else panel->addSmallAction(action);
                }
            }
        }
    }

public:
    FrameRibbon(ZKRibbonBar& ribbon, QWidget& host, ZKApp::CommandService& service)
        : bar(ribbon), window(host), commands(service)
    {
        connect(&timer, &QTimer::timeout, this, &FrameRibbon::refresh);
        connect(&commands, &ZKApp::CommandService::commandFinished, this, [this] { refresh(); },
                Qt::QueuedConnection);
    }
    ~FrameRibbon() override
    {
        for (const auto& owner : layouts.keys()) remove(owner);
    }
    bool stage(const QString& owner, const ZKPluginRuntime::IPluginRibbon& provider, QString* error)
    {
        Layout layout;
        auto reject = [&] {
            if (error) *error = QStringLiteral("Invalid Ribbon layout: ") + owner;
            return false;
        };
        try { layout.pages = provider.ribbonPages(); }
        catch (...) { return reject(); }
        QSet<QString> keys, titles;
        if (layouts.contains(owner) || layout.pages.isEmpty()) return reject();
        for (const auto& page : layout.pages) {
            if (page.title.trimmed().isEmpty() || page.panels.isEmpty() ||
                titles.contains(page.title) || bar.categoryByName(page.title)) return reject();
            titles.insert(page.title);
            for (const auto& panel : page.panels) {
                if (panel.title.trimmed().isEmpty() || panel.buttons.isEmpty()) return reject();
                for (const auto& button : panel.buttons) {
                    if (keys.contains(button.key) ||
                        commands.ownerOf(owner + QLatin1Char('.') + button.key) != owner ||
                        (!button.icon.isEmpty() && !button.icon.startsWith(QStringLiteral(":/"))))
                        return reject();
                    keys.insert(button.key);
                }
            }
        }
        layouts.insert(owner, layout);
        return true;
    }
    void enable(const QString& owner)
    {
        auto it = layouts.find(owner);
        if (it == layouts.end()) return;
        if (it->tabs.isEmpty()) build(owner, *it);
        it->active = true;
        timer.start(150);
        refresh();
    }
    void refresh()
    {
        const auto snapshot = layouts;
        for (const auto& layout : snapshot) {
            if (!layout.active) continue;
            for (auto action : layout.actions) {
                if (!action) continue;
                const bool enabled = commands.isEnabled(action->objectName());
                if (action) action->setEnabled(enabled);
            }
        }
    }
    void suspend(const QString& owner)
    {
        auto it = layouts.find(owner);
        if (it == layouts.end()) return;
        it->active = false;
        for (auto action : it->actions) if (action) action->setEnabled(false);
    }
    void remove(const QString& owner)
    {
        const auto layout = layouts.take(owner);
        if (layouts.isEmpty()) timer.stop();
        for (auto action : layout.actions) {
            if (!action) continue;
            action->disconnect(this);
            action->setEnabled(false);
            action->setShortcuts(QList<QKeySequence>{});
            window.removeAction(action);
        }
        for (auto tab : layout.tabs) {
            if (!tab) continue;
            bar.removeCategory(tab);
            delete tab.data();
        }
    }
};
}
