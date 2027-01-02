#pragma once
#include "ChromeActions_p.h"
#include <QGridLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTabBar>
#include <QTreeWidget>
#include <QScrollArea>

// Local composer only. A draft never triggers a model edit or a network request.
class AgentPane final : public QTabWidget {
    QPlainTextEdit* editor=new QPlainTextEdit;
    QListWidget* drafts=new QListWidget;
    QLabel* context=new QLabel;
    QComboBox* intent=new QComboBox;
    QString projectId;
public:
    explicit AgentPane(QWidget* parent=nullptr):QTabWidget(parent) {
        setObjectName("AgentPane");
        setDocumentMode(true);
        tabBar()->setDrawBase(false);
        auto* chat=new QWidget;
        auto* layout=new QVBoxLayout(chat);
        layout->setContentsMargins(8,6,8,8);
        layout->setSpacing(6);
        auto* top=new QHBoxLayout;
        auto* heading=new QLabel(tr("本次会话 · 未连接模型"));
        heading->setObjectName("agentState");
        top->addWidget(heading,1);
        auto* clear=new QToolButton;
        clear->setText(tr("清空草稿"));
        top->addWidget(clear);
        layout->addLayout(top);
        drafts->setObjectName("agentDrafts");
        drafts->setWordWrap(true);
        drafts->setSpacing(3);
        drafts->setMinimumHeight(36);
        drafts->setToolTip(tr("双击草稿可重新编辑。关闭工程或退出后清空。"));
        layout->addWidget(drafts,1);
        auto* examples=new QWidget;
        auto* presets=new QHBoxLayout(examples);
        presets->setContentsMargins(0,0,0,0);
        presets->setSpacing(4);
        auto preset=[this,presets,examples](QString title,QString prompt,int mode) {
            auto* b=new QToolButton(examples);
            b->setText(title);
            b->setToolTip(prompt);
            presets->addWidget(b);
            connect(b,&QToolButton::clicked,this,[this,prompt,mode]{
                intent->setCurrentIndex(mode);
                editor->setPlainText(prompt);
                editor->setFocus();
                editor->moveCursor(QTextCursor::End);
            });
        };
        preset(tr("解释选区"),tr("说明当前选中构件的类型、图层和关键参数。"),0);
        preset(tr("规划修改"),tr("根据当前选区列出修改步骤和影响范围，先预览再确认。"),1);
        preset(tr("检查参数"),tr("检查选中构件的参数差异，列出需要核对的数值。"),2);
        presets->addStretch();
        layout->addWidget(examples);
        connect(editor,&QPlainTextEdit::textChanged,examples,[this,examples]{
            examples->setVisible(editor->toPlainText().isEmpty());
        });
        auto* box=new QFrame;
        box->setObjectName("composer");
        auto* compose=new QVBoxLayout(box);
        compose->setContentsMargins(7,5,7,6);
        context->setTextFormat(Qt::PlainText);
        context->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        compose->addWidget(context);
        editor->setObjectName("agentInput");
        editor->setPlaceholderText(tr("描述任务，例如检查当前选区的标高差异…"));
        editor->setTabChangesFocus(true);
        editor->setMinimumHeight(52);
        editor->setMaximumHeight(105);
        compose->addWidget(editor);
        auto* bar=new QHBoxLayout;
        intent->addItems({tr("问答"),tr("规划"),tr("审查")});
        bar->addWidget(intent);
        bar->addStretch();
        auto* save=new QPushButton(tr("存草稿"));
        save->setObjectName("saveDraft");
        save->setEnabled(false);
        bar->addWidget(save);
        auto* send=new QToolButton;
        send->setText(tr("发送"));
        send->setObjectName("agentSend");
        send->setEnabled(false);
        send->setToolTip(tr("尚未连接智能体服务"));
        bar->addWidget(send);
        compose->addLayout(bar);
        layout->addWidget(box);
        addTab(chat,tr("对话"));
        auto* tasks=new QTreeWidget;
        tasks->setObjectName("zk.agent.tasks");
        tasks->setHeaderLabel(tr("执行记录"));
        addTab(tasks,tr("任务"));
        connect(editor,&QPlainTextEdit::textChanged,this,[this,save]{
            save->setEnabled(!editor->toPlainText().trimmed().isEmpty());
        });
        connect(save,&QPushButton::clicked,this,[this]{
            const auto text=editor->toPlainText().trimmed();
            auto* item=new QListWidgetItem(intent->currentText()+"  ·  "+context->text()+"\n"+text,drafts);
            item->setData(Qt::UserRole,text);
            item->setData(Qt::UserRole+1,intent->currentIndex());
            drafts->scrollToBottom();
            editor->clear();
        });
        connect(drafts,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem* item){
            if (!editor->toPlainText().isEmpty()) return;
            intent->setCurrentIndex(item->data(Qt::UserRole+1).toInt());
            editor->setPlainText(item->data(Qt::UserRole).toString());
            editor->setFocus();
        });
        connect(clear,&QToolButton::clicked,drafts,&QListWidget::clear);
        setContext({},tr("未打开工程"),0);
    }
    void setContext(const QString& id,const QString& name,int count) {
        if (projectId!=id) {
            drafts->clear();
            editor->clear();
            projectId=id;
        }
        context->setText(tr("%1  ·  已选 %2").arg(name).arg(count));
        context->setToolTip(context->text());
    }
    void focusComposer() {
        setCurrentIndex(0);
        editor->setFocus(Qt::ShortcutFocusReason);
    }
    void applyTheme(const ChromeTokens& t) {
        const QColor fg(t.text), bg(t.panel);
        const auto muted=QColor::fromRgbF((fg.redF()+bg.redF())/2,
            (fg.greenF()+bg.greenF())/2,(fg.blueF()+bg.blueF())/2);
        setStyleSheet(QStringLiteral(
            "QTabWidget::pane {border:0;background:%1;}"
            "QTabBar::tab {background:%1;color:%4;padding:4px 11px;}"
            "QTabBar::tab:selected {border-bottom:2px solid %5;}"
            "QLabel#agentState,QFrame#composer QLabel {color:%5;background:transparent;}"
            "QToolButton {background:%2;color:%4;border:1px solid %3;padding:3px 5px;}"
            "QToolButton:enabled:hover {border-color:%5;}"
            "QPushButton:disabled,QToolButton:disabled {background:%1;color:%6;border:1px solid %3;padding:3px 5px;}"
            "QListWidget#agentDrafts {background:%1;border:0;color:%4;}"
            "QListWidget#agentDrafts::item {background:%2;padding:6px;border-left:2px solid %5;}"
            "QFrame#composer {background:%2;border:1px solid %3;border-radius:2px;}"
            "QPlainTextEdit#agentInput {background:%2;color:%4;border:0;}"
            "QPushButton#saveDraft:enabled {background:%5;color:%1;border:0;padding:4px 7px;}")
            .arg(t.panel,t.bar,t.border,t.text,t.intent,muted.name()));
    }
};

class ToolSets final : public QScrollArea {
public:
    explicit ToolSets(const ActionRegistry& registry) {
        setObjectName("ToolSets");
        setWidgetResizable(true);
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setFixedWidth(88);
        setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Expanding);
        auto* body=new QWidget;
        body->setObjectName("toolBody");
        auto* layout=new QVBoxLayout(body);
        layout->setContentsMargins(3,3,3,3);
        layout->setSpacing(3);
        auto group=[&](QString title,QStringList ids) {
            auto* header=new QToolButton;
            header->setObjectName("toolGroup");
            header->setText(title);
            header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            header->setCheckable(true);
            header->setChecked(true);
            header->setArrowType(Qt::DownArrow);
            header->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            header->setFocusPolicy(Qt::NoFocus);
            layout->addWidget(header);
            auto* grid=new QWidget;
            auto* cells=new QGridLayout(grid);
            cells->setContentsMargins(0,1,0,3);
            cells->setSpacing(2);
            int i=0;
            for (const auto& id:ids) {
                auto* a=registry.get(id);
                if (!a) continue;
                auto* button=new QToolButton;
                button->setDefaultAction(a);
                button->setIconSize({21,21});
                button->setFocusPolicy(Qt::NoFocus);
                button->setFixedSize(30,30);
                cells->addWidget(button,i/2,i%2);
                ++i;
            }
            layout->addWidget(grid);
            connect(header,&QToolButton::toggled,grid,[grid,header](bool open){
                grid->setVisible(open);
                header->setArrowType(open?Qt::DownArrow:Qt::RightArrow);
            });
        };
        group(tr("绘图"),{"cad_line","cad_polyline","cad_circle","cad_rectangle","cad_arcthrough","cad_arccenter"});
        group(tr("修改"),{"path_plan","batch","selection_filter","cad_preview"});
        group(tr("视图"),{"new_plan_viewport","new_3d_viewport","new_section_viewport","fit_scene","zoom_window","fit_selection"});
        group(tr("辅助"),{"snap_toggle","cad_ortho","snap_settings","mouse_navigation"});
        layout->addStretch();
        setWidget(body);
    }
    void applyTheme(const ChromeTokens& t) {
        setStyleSheet(QStringLiteral(
            "QWidget#toolBody {background:%1;border-right:1px solid %3;}"
            "QToolButton {color:%4;background:transparent;border:1px solid transparent;border-radius:2px;}"
            "QToolButton#toolGroup {background:%2;}"
            "QToolButton:hover {background:%2;border-color:%3;}"
            "QToolButton:checked {background:%2;color:%5;}"
            "QToolButton:checked:!hover {border-bottom:1px solid %5;}")
            .arg(t.panel,t.bar,t.border,t.text,t.intent));
    }
};
