#pragma once
#include <PluginManager.h>
#include <QCheckBox>
#include <QDialog>
#include <QFileDialog>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace ZKHost
{
class PluginEvents final : public QDialog
{
    ZKPluginRuntime::PluginManager& manager;
    QLineEdit* query = new QLineEdit(this);
    QCheckBox* errors = new QCheckBox(tr("仅异常"),this);
    QTreeWidget* table = new QTreeWidget(this);
    QPlainTextEdit* detail = new QPlainTextEdit(this);
    QLabel* count = new QLabel(this);
    QLabel* result = new QLabel(this);
    QJsonArray events;
    qint64 total = 0;

    void filter()
    {
        table->clear();
        detail->clear();
        const auto text = query->text().trimmed();
        for (auto i = events.size(); i > 0; --i) {
            const auto event = events.at(i-1).toObject();
            const int code = event.value("code").toInt();
            if (errors->isChecked() && !code) continue;
            const auto id = event.value("pluginId").toString();
            const auto stage = event.value("stage").toString();
            const auto message = event.value("detail").toString();
            if (!(id + " " + stage + " " + message).contains(text,Qt::CaseInsensitive)) continue;
            const QStringList columns{QString::number(event.value("seq").toInteger()),
                event.value("utc").toString(), id.isEmpty() ? tr("宿主") : id,
                stage, code ? tr("异常 %1").arg(code) : tr("成功")};
            auto* row = new QTreeWidgetItem(table,columns);
            row->setData(0,Qt::UserRole,columns.join(QStringLiteral("   ")) + "\n" + message);
        }
        count->setText(tr("匹配 %1 条 · 保留 %2 条 · 累计 %3 条")
            .arg(table->topLevelItemCount()).arg(events.size()).arg(total));
        if (auto* first = table->topLevelItem(0)) table->setCurrentItem(first);
        else detail->setPlainText(tr("没有匹配的事件。"));
    }

    void reload()
    {
        const auto snapshot = manager.diagnostics();
        events = snapshot.value("events").toArray();
        total = snapshot.value("eventCount").toInteger();
        filter();
    }

public:
    PluginEvents(QWidget& parent, ZKPluginRuntime::PluginManager& runtime)
        : QDialog(&parent), manager(runtime)
    {
        setWindowTitle(tr("插件运行诊断"));
        resize(900,540);
        auto* layout = new QVBoxLayout(this);
        auto* tools = new QHBoxLayout;
        query->setPlaceholderText(tr("搜索插件 ID、阶段或异常详情"));
        query->setClearButtonEnabled(true);
        tools->addWidget(query,1);
        tools->addWidget(errors);
        auto* refresh = new QPushButton(tr("刷新事件"),this);
        auto* save = new QPushButton(tr("导出 JSON"),this);
        for (auto* action : {refresh,save}) {
            action->setAutoDefault(false);
            tools->addWidget(action);
        }
        layout->addLayout(tools);
        table->setHeaderLabels({tr("序号"),tr("时间 UTC"),tr("插件 ID"),tr("阶段"),tr("结果")});
        table->setRootIsDecorated(false);
        table->setAlternatingRowColors(true);
        table->header()->setStretchLastSection(false);
        table->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table->header()->setSectionResizeMode(2,QHeaderView::Stretch);
        layout->addWidget(table,1);
        layout->addWidget(count);
        detail->setReadOnly(true);
        detail->setMaximumHeight(120);
        layout->addWidget(detail);
        result->setTextFormat(Qt::PlainText);
        result->setWordWrap(true);
        result->setText(tr("导出包含当前完整诊断快照及本机路径，分享前请检查。"));
        layout->addWidget(result);
        connect(table,&QTreeWidget::currentItemChanged,this,[this](QTreeWidgetItem* item) {
            if (item) detail->setPlainText(item->data(0,Qt::UserRole).toString());
        });
        connect(query,&QLineEdit::textChanged,this,[this] { filter(); });
        connect(errors,&QCheckBox::toggled,this,[this] { filter(); });
        connect(refresh,&QPushButton::clicked,this,[this] { reload(); });
        connect(save,&QPushButton::clicked,this,[this] {
            const auto path = QFileDialog::getSaveFileName(this,tr("导出插件诊断"),
                QStringLiteral("plugin-diagnostics.json"),tr("JSON 文件 (*.json)"));
            if (!path.isEmpty()) saveReport(path);
        });
        reload();
    }

    bool saveReport(const QString& path)
    {
        QString error;
        if (!path.endsWith(".json",Qt::CaseInsensitive)) error = tr("请选择 .json 文件。");
        else if (manager.exportDiagnostics(path,&error)) {
            result->setText(tr("诊断已导出到 %1").arg(path));
            return true;
        }
        result->setText(tr("导出失败  %1").arg(error));
        return false;
    }
};
}
