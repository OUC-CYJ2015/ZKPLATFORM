#pragma once
#include "FramePlugins.h"
#include "PluginEvents.h"
#include <QTimer>
#include <QScopedValueRollback>
#include <ZKRibbonBar.h>
#include <ZKRibbonPanel.h>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSplitter>
#include <QStandardItemModel>
#include <QStyle>
#include <QTreeView>
#include <QVBoxLayout>

namespace ZKHost
{
class PluginListModel final : public QStandardItemModel
{
    struct Row {
        QString key, name, version, status, details;
        bool enable = false, pause = false;
        QString notice;
    };
    QVector<Row> rows;
public:
    enum Role { Key = Qt::UserRole + 1, Details, Enable, Pause };
    static QStringList states()
    {
        return {tr("未加载"), tr("已加载"), tr("已启用"), tr("已暂停"), tr("缺失插件"), tr("扫描异常")};
    }

    void snapshot(const QJsonObject& data, const FramePlugins* host = nullptr)
    {
        rows.clear();
        const auto names = states();
        auto* docs = host ? host->documentManager() : nullptr;
        const auto* doc = docs ? docs->currentDocument() : nullptr;
        QMap<QString,QSet<QString>> linked;
        if (doc) {
            for (const auto& obj : doc->scene().objects) {
                const auto owner = obj.attributes.value("pluginId").toString();
                if (!owner.isEmpty()) linked[owner].insert(obj.id);
            }
            const auto& partitions = doc->scene().pluginData;
            for (auto it = partitions.begin(); it != partitions.end(); ++it) {
                auto& ids = linked[it.key()];
                const auto refs = it.value().toObject().value("data").toObject().value("objectIds").toArray();
                for (const auto& ref : refs)
                    if (ref.isString() && !ref.toString().isEmpty()) ids.insert(ref.toString());
            }
        }
        auto describe = [&](Row& row, bool absent) {
            if (!linked.contains(row.key)) return;
            const int version = doc->scene().pluginData.value(row.key).toObject().value("schemaVersion").toInt();
            const int supported = host->activeSchema(row.key);
            const auto ids = linked.take(row.key);
            int count = 0;
            for (const auto& id : ids) if (doc->scene().objects.contains(id)) ++count;
            row.details += tr("\n\n工程数据版本  %1\n关联对象  %2    缺失引用  %3")
                .arg(version ? QString::number(version) : tr("无分区")).arg(count).arg(ids.size()-count);
            if (!supported || version > supported) {
                row.notice += tr("  只读");
                row.details += tr("\n工程数据受保护。") + (absent ? tr("请安装兼容插件，刷新并启用。") :
                    supported ? tr("请升级插件以支持此数据版本。") : tr("请启用兼容插件。"));
            } else if (version && version < supported)
                row.details += tr("\n旧版分区，请检查插件提供的迁移操作。");
        };
        const auto plugins = data.value("plugins").toArray();
        for (const auto& value : plugins) {
            const auto p = value.toObject();
            auto field = [&](const char* key) { return p.value(QLatin1String(key)).toString(); };
            const auto id = field("pluginId");
            const auto name = field("displayName");
            const auto disk = field("diskVersion");
            const auto live = field("residentVersion");
            const auto status = names.value(p.value("state").toInt(), tr("未知"));
            QStringList lines{tr("插件 ID  ") + id, tr("发布方  ") + field("provider"),
                tr("运行状态  ") + status, tr("驻留版本  ") + (live.isEmpty() ? tr("未驻留") : live),
                tr("磁盘版本  ") + (disk.isEmpty() ? tr("未发现") : disk),
                tr("来源路径") + "\n" + field("sourcePath")};
            if (!field("diskPath").isEmpty() && field("diskPath") != field("sourcePath"))
                lines << tr("磁盘路径") + "\n" + field("diskPath");
            const auto list = [&](const char* key) {
                QStringList result;
                const auto values = p.value(QLatin1String(key)).toArray();
                for (const auto& v : values) result.append(v.toString());
                return result.join(QStringLiteral("、"));
            };
            const auto deps = list("dependencies");
            lines << tr("依赖  ") + (deps.isEmpty() ? tr("无") : deps);
            if (!list("requiredBy").isEmpty()) lines << tr("停用前请先停用  ") + list("requiredBy");
            const auto problem = field("dependencyError");
            QString notice;
            if (!problem.isEmpty()) {
                notice = tr("依赖异常");
                lines << tr("请检查依赖是否缺失、版本不足或存在循环依赖。") << problem;
            }
            const auto restart = ZKPluginRuntime::RestartAction(p.value("restart").toInt());
            if (restart != ZKPluginRuntime::RestartAction::None) {
                notice = restart == ZKPluginRuntime::RestartAction::Remove ? tr("待移除") : tr("待更新");
                lines << (restart == ZKPluginRuntime::RestartAction::Remove ?
                    tr("文件已移除，重启后释放驻留库。") : field("reason") == "candidate-rejected" ?
                    tr("候选包已被拒绝，请修复后刷新并重启。") : tr("文件已变化，重启后重新检查并加载新版本。"));
                lines << field("reason");
            } else if (!live.isEmpty()) lines << tr("库已驻留，停用只移除操作入口，无需重启。");
            Row row{id, name.isEmpty() ? id : name, live.isEmpty() ? disk : live, status,
                    lines.join("\n\n"), p.value("canActivate").toBool(), p.value("canPause").toBool(), notice};
            describe(row,false);
            rows.append(row);
        }
        for (const auto& id : linked.keys()) {
            Row row{id,id,QStringLiteral("—"),tr("缺失插件"),tr("未发现可用插件  ") + id};
            describe(row,true);
            rows.append(row);
        }
        const auto issues = data.value("issues").toArray();
        for (const auto& value : issues) {
            const auto issue = value.toObject();
            const auto path = issue.value("path").toString();
            rows.append(Row{path, QFileInfo(path).fileName(), QStringLiteral("—"), names.last(),
                tr("扫描异常（%1）").arg(issue.value("code").toInt()) + "\n\n" +
                (issue.value("code").toInt() == int(ZKPluginRuntime::PluginError::AbiMismatch) ?
                    tr("接口或构建版本不兼容，请安装与宿主匹配的插件。\n") : QString()) +
                issue.value("detail").toString() + "\n\n" + path});
        }
    }

    int display(const QString& query, const QString& state, const QString& selected)
    {
        clear();
        setHorizontalHeaderLabels({tr("插件名称"), tr("版本"), tr("状态")});
        int current = 0;
        for (const auto& row : std::as_const(rows)) {
            if (!state.isEmpty() && state != row.status) continue;
            if (!row.name.contains(query, Qt::CaseInsensitive) &&
                !row.key.contains(query, Qt::CaseInsensitive)) continue;
            auto* item = new QStandardItem(row.name);
            item->setData(row.key, Key);
            item->setData(row.details, Details);
            item->setToolTip(row.key);
            item->setData(row.enable, Enable);
            item->setData(row.pause, Pause);
            if (row.key == selected) current = rowCount();
            appendRow({item, new QStandardItem(row.version), new QStandardItem((row.status + " " + row.notice).simplified())});
        }
        return current;
    }
    int total() const { return int(rows.size()); }
};

class PluginBrowser final : public QDialog
{
    ZKPluginRuntime::PluginManager& manager;
    FramePlugins* host;
    PluginListModel model;
    QPushButton* enable = new QPushButton(tr("启用"),this);
    QPushButton* pause = new QPushButton(tr("停用"),this);
    QComboBox* startup = nullptr;
    QLabel* message = new QLabel(this);
    QMetaObject::Connection sceneConnection;
    QTimer changes;
    bool busy = false;

    void toggle(bool activate)
    {
        const auto idx = table->currentIndex().siblingAtColumn(0);
        if (busy || !idx.data(activate ? PluginListModel::Enable : PluginListModel::Pause).toBool()) return;
        QScopedValueRollback<bool> guard(busy,true);
        const auto id = idx.data(PluginListModel::Key).toString();
        QString error;
        const bool ok = activate ? manager.activate(id,&error) : manager.pause(id,&error);
        updateSnapshot();
        message->setText(ok ? (activate ? tr("已启用  ") : tr("已停用  ")) + id :
            tr("操作失败  %1  %2").arg(id,error));
        message->show();
    }
    void watch(ZKApp::ZKDocument* doc)
    {
        disconnect(sceneConnection);
        if (doc) sceneConnection = connect(doc,&ZKApp::ZKDocument::sceneChanged,this,[this] {
            if (isVisible()) changes.start();
        });
        if (isVisible()) changes.start();
    }
    QTreeView* table = new QTreeView(this);
    QPlainTextEdit* details = new QPlainTextEdit(this);
    QLineEdit* search = new QLineEdit(this);
    QComboBox* state = new QComboBox(this);
    QLabel* summary = new QLabel(this);

    void filter()
    {
        const auto selected = table->currentIndex().siblingAtColumn(0).data(PluginListModel::Key).toString();
        startup->setEnabled(false);
        startup->setCurrentIndex(0);
        enable->setEnabled(false);
        pause->setEnabled(false);
        const auto row = model.display(search->text().trimmed(), state->currentIndex() ? state->currentText() : QString(), selected);
        table->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        for (int i : {1,2}) table->header()->setSectionResizeMode(i, QHeaderView::ResizeToContents);
        summary->setText(tr("显示 %1 / %2 条记录").arg(model.rowCount()).arg(model.total()));
        if (model.rowCount()) table->setCurrentIndex(model.index(row,0));
        else details->setPlainText(model.total() ? tr("没有匹配的记录，请调整搜索条件。") : tr("当前目录未发现插件。"));
    }
public:
    PluginBrowser(QWidget& parent, ZKPluginRuntime::PluginManager& runtime, FramePlugins* frame = nullptr)
        : QDialog(&parent), manager(runtime), host(frame)
    {
        setObjectName("zk.plugin.browser");
        setWindowTitle(tr("插件管理"));
        resize(860, 510);
        auto* layout = new QVBoxLayout(this);
        auto* tools = new QHBoxLayout;
        search->setPlaceholderText(tr("搜索插件名称、ID 或异常路径"));
        search->setClearButtonEnabled(true);
        state->addItem(tr("全部状态"));
        state->addItems(PluginListModel::states());
        auto* refresh = new QPushButton(style()->standardIcon(QStyle::SP_BrowserReload), tr("刷新"), this);
        refresh->setObjectName("zk.plugin.refresh");
        refresh->setAutoDefault(false);
        tools->addWidget(search,1);
        tools->addWidget(state);
        tools->addWidget(refresh);
        auto* events = new QPushButton(tr("运行诊断"),this);
        events->setAutoDefault(false);
        tools->addWidget(events);
        connect(events,&QPushButton::clicked,this,[this] {
            PluginEvents dialog(*this,manager);
            dialog.exec();
        });
        layout->addLayout(tools);
        if (host && !host->startupWarnings().isEmpty()) {
            auto* warning = new QPlainTextEdit(this);
            warning->setReadOnly(true);
            warning->setMaximumHeight(76);
            warning->setPlainText(host->startupWarnings().join("\n"));
            layout->addWidget(warning);
        }
        auto* split = new QSplitter(this);
        table->setModel(&model);
        table->setRootIsDecorated(false);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setAlternatingRowColors(true);
        table->header()->setStretchLastSection(false);
        details->setReadOnly(true);
        split->addWidget(table);
        split->addWidget(details);
        split->setChildrenCollapsible(false);
        split->setSizes({490,330});
        layout->addWidget(split,1);
        message->setTextFormat(Qt::PlainText);
        message->setWordWrap(true);
        message->hide();
        layout->addWidget(message);
        auto* footer = new QHBoxLayout;
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close,this);
        footer->addWidget(summary,1);
        startup = new QComboBox(this);
        startup->setObjectName("zk.plugin.startup");
        startup->addItems({tr("跟随清单"),tr("启用"),tr("停用")});
        startup->setToolTip(tr("仅影响下次普通启动，示范和冒烟模式不读写偏好。"));
        footer->addWidget(new QLabel(tr("下次启动"),this));
        footer->addWidget(startup);
        connect(startup,&QComboBox::activated,this,[this](int index) {
            const auto id = table->currentIndex().siblingAtColumn(0).data(PluginListModel::Key).toString();
            const bool ok = host && host->setStartup(id,FramePlugins::Startup(index));
            if (!ok) updateSnapshot();
            message->setText(ok ? tr("已保存 %1 的下次启动设置。").arg(id) : tr("启动设置保存失败，请检查配置目录权限。"));
            message->show();
        });
        buttons->button(QDialogButtonBox::Close)->setText(tr("关闭"));
        enable->setObjectName("zk.plugin.enable");
        pause->setObjectName("zk.plugin.pause");
        for (auto* button : {enable,pause}) {
            button->setAutoDefault(false);
            footer->addWidget(button);
        }
        footer->addWidget(buttons);
        connect(enable,&QPushButton::clicked,this,[this] { toggle(true); });
        connect(pause,&QPushButton::clicked,this,[this] { toggle(false); });
        changes.setSingleShot(true);
        changes.setInterval(120);
        connect(&changes,&QTimer::timeout,this,[this] { if (isVisible()) updateSnapshot(); });
        if (host && host->documentManager()) {
            connect(host->documentManager(),&ZKApp::DocumentManager::documentActivated,this,&PluginBrowser::watch);
            watch(host->documentManager()->currentDocument());
        }
        layout->addLayout(footer);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(table->selectionModel(),&QItemSelectionModel::currentChanged,this,[this](const QModelIndex& idx) {
            const auto id = idx.siblingAtColumn(0).data(PluginListModel::Key).toString();
            const bool editable = host && host->configurable() && manager.status(id).discovered;
            startup->setEnabled(editable);
            startup->setCurrentIndex(editable ? host->startup(id) : FramePlugins::Manifest);
            enable->setEnabled(idx.siblingAtColumn(0).data(PluginListModel::Enable).toBool());
            pause->setEnabled(idx.siblingAtColumn(0).data(PluginListModel::Pause).toBool());
            details->setPlainText(idx.siblingAtColumn(0).data(PluginListModel::Details).toString());
        });
        connect(search,&QLineEdit::textChanged,this,[this] { filter(); });
        connect(state,&QComboBox::currentIndexChanged,this,[this] { filter(); });
        connect(refresh,&QPushButton::clicked,this,[this] { manager.refresh(); message->hide(); updateSnapshot(); });
        updateSnapshot();
    }
    void updateSnapshot() { model.snapshot(manager.diagnostics(),host); filter(); }
};

// The session owns the connection and destroys the dialog before the manager.
class PluginBrowserEntry final : public QObject
{
    QPointer<PluginBrowser> browser;
public:
    PluginBrowserEntry(ZKRibbonBar& bar, QWidget& window, FramePlugins& runtime)
    {
        auto* page = bar.findChild<ZKRibbonCategory*>("zk.ribbon.view");
        if (!page) return;
        auto* panel = page->addPanel(tr("扩展"));
        auto* action = new QAction(window.style()->standardIcon(QStyle::SP_FileDialogDetailedView),
                                   tr("插件管理"), panel);
        action->setObjectName("zk.action.plugin_manager");
        panel->addLargeAction(action);
        connect(action,&QAction::triggered,this,[this,&window,&runtime] {
            if (!browser) browser = new PluginBrowser(window,runtime.manager,&runtime);
            else browser->updateSnapshot();
            browser->show();
            browser->raise();
            browser->activateWindow();
        });
    }
    ~PluginBrowserEntry() override { delete browser.data(); }
};
}
