#pragma once
#include <PluginManager.h>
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
    };
    QVector<Row> rows;
public:
    enum Role { Key = Qt::UserRole + 1, Details };
    static QStringList states()
    {
        return {tr("未加载"), tr("已加载"), tr("已启用"), tr("已暂停"), tr("扫描异常")};
    }

    void snapshot(const QJsonObject& data)
    {
        rows.clear();
        const auto names = states();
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
            if (!field("reason").isEmpty()) lines << field("reason");
            rows.append(Row{id, name.isEmpty() ? id : name, live.isEmpty() ? disk : live,
                            status, lines.join("\n\n")});
        }
        const auto issues = data.value("issues").toArray();
        for (const auto& value : issues) {
            const auto issue = value.toObject();
            const auto path = issue.value("path").toString();
            rows.append(Row{path, QFileInfo(path).fileName(), QStringLiteral("—"), names.last(),
                tr("扫描异常（%1）").arg(issue.value("code").toInt()) + "\n\n" +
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
            if (row.key == selected) current = rowCount();
            appendRow({item, new QStandardItem(row.version), new QStandardItem(row.status)});
        }
        return current;
    }
    int total() const { return int(rows.size()); }
};

class PluginBrowser final : public QDialog
{
    ZKPluginRuntime::PluginManager& manager;
    PluginListModel model;
    QTreeView* table = new QTreeView(this);
    QPlainTextEdit* details = new QPlainTextEdit(this);
    QLineEdit* search = new QLineEdit(this);
    QComboBox* state = new QComboBox(this);
    QLabel* summary = new QLabel(this);

    void filter()
    {
        const auto selected = table->currentIndex().siblingAtColumn(0).data(PluginListModel::Key).toString();
        const auto row = model.display(search->text().trimmed(), state->currentIndex() ? state->currentText() : QString(), selected);
        table->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        for (int i : {1,2}) table->header()->setSectionResizeMode(i, QHeaderView::ResizeToContents);
        summary->setText(tr("显示 %1 / %2 条记录").arg(model.rowCount()).arg(model.total()));
        if (model.rowCount()) table->setCurrentIndex(model.index(row,0));
        else details->setPlainText(model.total() ? tr("没有匹配的记录，请调整搜索条件。") : tr("当前目录未发现插件。"));
    }
public:
    PluginBrowser(QWidget& parent, ZKPluginRuntime::PluginManager& runtime)
        : QDialog(&parent), manager(runtime)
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
        layout->addLayout(tools);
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
        auto* footer = new QHBoxLayout;
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close,this);
        footer->addWidget(summary,1);
        footer->addWidget(buttons);
        layout->addLayout(footer);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(table->selectionModel(),&QItemSelectionModel::currentChanged,this,[this](const QModelIndex& idx) {
            details->setPlainText(idx.siblingAtColumn(0).data(PluginListModel::Details).toString());
        });
        connect(search,&QLineEdit::textChanged,this,[this] { filter(); });
        connect(state,&QComboBox::currentIndexChanged,this,[this] { filter(); });
        connect(refresh,&QPushButton::clicked,this,[this] { manager.refresh(); updateSnapshot(); });
        updateSnapshot();
    }
    void updateSnapshot() { model.snapshot(manager.diagnostics()); filter(); }
};

// The session owns the connection and destroys the dialog before the manager.
class PluginBrowserEntry final : public QObject
{
    QPointer<PluginBrowser> browser;
public:
    PluginBrowserEntry(ZKRibbonBar& bar, QWidget& window, ZKPluginRuntime::PluginManager& manager)
    {
        auto* page = bar.findChild<ZKRibbonCategory*>("zk.ribbon.file");
        if (!page) return;
        auto* panel = page->addPanel(tr("扩展"));
        auto* action = new QAction(window.style()->standardIcon(QStyle::SP_FileDialogDetailedView),
                                   tr("插件管理"), panel);
        action->setObjectName("zk.action.plugin_manager");
        panel->addLargeAction(action);
        connect(action,&QAction::triggered,this,[this,&window,&manager] {
            if (!browser) browser = new PluginBrowser(window,manager);
            else browser->updateSnapshot();
            browser->show();
            browser->raise();
            browser->activateWindow();
        });
    }
    ~PluginBrowserEntry() override { delete browser.data(); }
};
}
