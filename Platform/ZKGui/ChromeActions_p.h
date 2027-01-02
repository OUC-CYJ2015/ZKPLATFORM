#pragma once
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMap>
#include <QMouseEvent>
#include <QPointer>
#include <QSettings>
#include <QShortcut>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>

enum class SelectionKind { None=0, Component=1, Route=2, Pipe=4, Pier=8, Issue=16 };

class ActionRegistry {
public:
    struct Command {
        QString id, category;
        QPointer<QAction> action; // Live icon, shortcut, translation and enabled state
        int contextMask;
    };
    QMap<QString,Command> commands;

    explicit ActionRegistry(QMainWindow* window) {
        for (auto* a : window->findChildren<QAction*>()) {
            if (!a->objectName().startsWith("zk.action.")) continue;
            const auto id = a->objectName().mid(10);
            auto category = QStringLiteral("视图 camera");
            int mask = 0;
            if (id.startsWith("cad_") || id.startsWith("snap_")) category="建模 绘制 draw 捕捉";
            if (id.contains("project") || id=="undo" || id=="redo" || id=="save_as") category="工程 file";
            if (id.startsWith("theme")) category="主题 theme";
            if (id=="batch") category="批处理 重命名 rename";
            if (id=="fit_selection" || id=="batch") mask=31;
            if (id=="cad_preview") mask=2|4;
            if (id=="path_plan") { mask=2; category="改线 移动 复制 删除 预览"; }
            if (id=="new_section_viewport") mask=8|16;
            commands.insert(id,{id,category,a,mask});
            if (!window->actions().contains(a)) window->addAction(a);
        }
    }
    QAction* get(const QString& id) const { return commands.value(id).action; }
};

class CommandRouter {
public:
    static void search(QWidget* owner, const ActionRegistry& registry, const QString& query={}) {
        QDialog dialog(owner);
        dialog.setWindowTitle(QObject::tr("命令检索"));
        auto* layout=new QVBoxLayout(&dialog);
        auto* input=new QLineEdit;
        input->setText(query);
        input->setPlaceholderText(QObject::tr("输入命令、类别或快捷键"));
        auto* results=new QListWidget;
        layout->addWidget(input);
        layout->addWidget(results);
        dialog.resize(490,380);
        auto refresh=[&] {
            results->clear();
            for (const auto& cmd : registry.commands) {
                auto* a=cmd.action.data();
                if (!a || !a->isVisible()) continue;
                auto label=a->text()+"   "+a->shortcut().toString();
                auto haystack=label+" "+cmd.category+" "+cmd.id;
                bool match=true;
                for (const auto& term : input->text().split(' ',Qt::SkipEmptyParts))
                    match &= haystack.contains(term,Qt::CaseInsensitive);
                if (!match) continue;
                auto* item=new QListWidgetItem(a->icon(),label,results);
                item->setData(Qt::UserRole,cmd.id);
                if (!a->isEnabled()) item->setFlags(Qt::NoItemFlags);
                else if (!results->currentItem()) results->setCurrentItem(item);
            }
        };
        QObject::connect(input,&QLineEdit::textChanged,&dialog,refresh);
        QObject::connect(input,&QLineEdit::returnPressed,&dialog,&QDialog::accept);
        QObject::connect(results,&QListWidget::itemActivated,&dialog,&QDialog::accept);
        refresh();
        if (dialog.exec() && results->currentItem()) {
            auto* a=registry.get(results->currentItem()->data(Qt::UserRole).toString());
            if (a && a->isEnabled()) a->trigger();
        }
    }
};

struct ChromeTokens {
    QString canvas,panel,bar,border,text,intent,added,modified,conflict;
    static ChromeTokens forMode(bool dark) {
        if (dark) return {"#15191f","#20252c","#292f37","#414a55","#e6eaf0","#74cbe6","#52c498","#efba60","#ef7575"};
        return {"#e6eaf0","#f2f4f7","#fafbfc","#bec7d1","#202733","#006b89","#00734b","#915500","#b12534"};
    }
};

inline QString chromeOverride(const QString& key, const QStringList& allowed,
                              const QSettings& policy=QSettings("AiRoad","zCloud_V2026")) {
    const auto prefix="--"+key+"=";
    for (const auto& arg : QCoreApplication::arguments())
        if (arg.startsWith(prefix) && allowed.contains(arg.mid(prefix.size()))) return arg.mid(prefix.size());
    const auto value=policy.value("policy/"+key).toString();
    return allowed.contains(value) ? value : QString();
}
