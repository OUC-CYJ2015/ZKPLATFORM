#include "ZKWidgets.h"
#include <QAction>
#include <QToolButton>
#include "ZKControlFactory.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

int main(int argc, char** argv)
{
    namespace ui = ZKControlFactory;
    ui::prepareApplication();
    QApplication app(argc, argv);
    if (!ui::initialize()) {
        qCritical("Control resources failed to initialize");
        return 2;
    }

    QWidget window;
    window.setWindowTitle(QObject::tr("ZKPLATFORM · 控件展示中心"));
    window.resize(680, 420);
    auto* root = new QVBoxLayout(&window);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(16);
    auto* heading = new QLabel(QObject::tr("控件展示中心"), &window);
    auto font = heading->font();
    font.setPointSize(18);
    font.setBold(true);
    heading->setFont(font);
    root->addWidget(heading);
    auto* backend = new QLabel(&window);
    root->addWidget(backend);
    auto* tabs = new QTabWidget(&window);
    root->addWidget(tabs);

    auto* buttons = new QWidget;
    tabs->addTab(buttons, QObject::tr("按钮与状态"));
    auto* layout = new QVBoxLayout(buttons);
    layout->setContentsMargins(24, 24, 24, 24);
    auto* enabled = ui::checkBox(QObject::tr("启用主按钮"), buttons);
    enabled->setChecked(true);
    layout->addWidget(enabled);
    auto* row = new QHBoxLayout;
    auto* primary = ui::button(QObject::tr("执行示例"), buttons, ui::ButtonRole::Primary);
    auto* reset = ui::button(QObject::tr("重置"), buttons);
    row->addWidget(primary);
    row->addWidget(reset);
    row->addStretch();
    layout->addLayout(row);
    auto* status = new QLabel(buttons);
    layout->addWidget(status);
    layout->addStretch();
    int count = 0;
    auto update = [&] { status->setText(QObject::tr("已执行 %1 次").arg(count)); };
    update();
    QObject::connect(enabled, &QCheckBox::toggled, primary, &QWidget::setEnabled);
    QObject::connect(primary, &QPushButton::clicked, &window, [&] { ++count; update(); });
    QObject::connect(reset, &QPushButton::clicked, &window, [&] {
        enabled->setChecked(true);
        count = 0;
        update();
    });

    auto* inputs = new QWidget;
    tabs->addTab(inputs, QObject::tr("输入与选择"));
    auto* form = new QFormLayout(inputs);
    form->setContentsMargins(24, 24, 24, 24);
    auto* name = ui::lineEdit(inputs);
    name->setText(QObject::tr("工程总览"));
    form->addRow(QObject::tr("视图名称"), name);
    auto* position = ui::comboBox(inputs);
    position->addItems({QObject::tr("右上"), QObject::tr("左上"), QObject::tr("右下"), QObject::tr("左下")});
    form->addRow(QObject::tr("屏幕位置"), position);
    auto* slider = ui::slider(inputs);
    slider->setRange(5, 100);
    auto* value = new QLabel(inputs);
    QObject::connect(slider, &QSlider::valueChanged, value, [value](int n) {
        value->setText(QString::number(n) + QStringLiteral("%"));
    });
    slider->setValue(80);
    form->addRow(QObject::tr("不透明度"), slider);
    form->addRow(QObject::tr("当前值"), value);

    auto* dark = ui::checkBox(QObject::tr("深色主题"), &window);
    root->insertWidget(2, dark);
    QObject::connect(dark, &QCheckBox::toggled, &window, [&](bool on) {
        ZKThemeManager::apply(window, on);
    });
    auto* dialogs = new QWidget;
    tabs->addTab(dialogs, QObject::tr("弹窗与图标"));
    auto* examples = new QVBoxLayout(dialogs);
    auto* tools = new QHBoxLayout;
    examples->addLayout(tools);
    bool mapped = true;
    for (const auto& item : {qMakePair("open_project", QObject::tr("打开")),
                             qMakePair("save_project", QObject::tr("保存")),
                             qMakePair("undo", QObject::tr("撤销"))}) {
        auto* action = new QAction(item.second, dialogs);
        action->setObjectName(QStringLiteral("zk.action.") + QString::fromLatin1(item.first));
        mapped &= ZKIconManager::bind(*action) && !action->icon().isNull();
        auto* tool = new QToolButton(dialogs);
        tool->setDefaultAction(action);
        tool->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        tools->addWidget(tool);
    }
    tools->addStretch();
    auto* edit = ui::button(QObject::tr("编辑视图名称"), dialogs);
    auto* confirm = ui::button(QObject::tr("模拟工程关闭"), dialogs);
    auto* result = new QLabel(dialogs);
    result->setTextFormat(Qt::PlainText);
    examples->addWidget(edit);
    examples->addWidget(confirm);
    examples->addWidget(result);
    examples->addStretch();
    QObject::connect(edit, &QPushButton::clicked, &window, [&] {
        auto* field = ui::lineEdit(nullptr);
        field->setText(name->text());
        auto* body = new QWidget;
        auto* fields = new QFormLayout(body);
        fields->addRow(QObject::tr("视图名称"), field);
        ZKDialog dialog(&window, QObject::tr("编辑视图"), body, [field] {
            return field->text().trimmed().isEmpty() ? QObject::tr("请输入视图名称") : QString();
        });
        dialog.resize(420, 220);
        if (dialog.exec() == QDialog::Accepted) {
            name->setText(field->text().trimmed());
            result->setText(name->text());
        }
    });
    QObject::connect(confirm, &QPushButton::clicked, &window, [&] {
        using namespace ZKMessageBox;
        auto choice = ask(&window, QObject::tr("工程已修改"), QObject::tr("是否保存当前工程的修改？"),
                          QObject::tr("保存"), QObject::tr("放弃"));
        result->setText(choice == Result::Primary ? QObject::tr("选择保存") :
                        choice == Result::Secondary ? QObject::tr("选择放弃") : QObject::tr("已取消"));
    });
    ZKThemeManager::apply(window, false);
    auto showBackend = [&] {
        backend->setText(QObject::tr("按钮实现  %1     /     Qt %2     /     缩放 %3%")
            .arg(ui::usesFluent() ? QStringLiteral("Fluent-Qt") : QStringLiteral("Qt Widgets"),
                 QString::fromLatin1(qVersion())).arg(qRound(window.devicePixelRatioF() * 100)));
    };
    window.show();
    showBackend();
    if (app.arguments().value(1) == QStringLiteral("--smoke")) {
        QTimer::singleShot(0, &window, [&] {
            primary->click();
            enabled->setChecked(false);
            primary->click();
            bool ok = count == 1 && !primary->isEnabled() &&
                      ui::usesFluent() == (app.arguments().value(2) == QStringLiteral("1"));
            reset->click();
            tabs->setCurrentIndex(1);
            slider->setValue(5);
            dark->setChecked(true);
            ok &= mapped && window.palette().color(QPalette::Window).lightness() < 100;
            auto* action = window.findChild<QAction*>("zk.action.save_project");
            ok &= action && !action->icon().pixmap(20).isNull();
            dark->setChecked(false);
            auto* field = ui::lineEdit(nullptr);
            ZKDialog dialog(&window, "Validation", field, [field] {
                return field->text().isEmpty() ? QStringLiteral("Required") : QString();
            });
            dialog.show();
            auto* accept = dialog.findChild<QPushButton*>("zk.accept");
            accept->click();
            ok &= dialog.isVisible();
            field->setText("valid");
            accept->click();
            ok &= dialog.result() == QDialog::Accepted;
            for (int code : {0, 1, 2}) {
                QTimer::singleShot(100, &window, [&, code] {
                    for (auto* d : window.findChildren<QDialog*>()) {
                        if (!d->isVisible()) continue;
                        if (!code) { d->reject(); return; }
                        for (auto* b : d->findChildren<QPushButton*>()) {
                            if (b->text() == (code == 1 ? "Save" : "Discard")) {
                                b->click();
                                return;
                            }
                        }
                        d->reject();
                    }
                });
                using namespace ZKMessageBox;
                auto answer = ask(&window, "Test", "Continue?", "Save", "Discard");
                ok &= answer == (code == 0 ? Result::Cancel :
                                 code == 1 ? Result::Primary : Result::Secondary);
            }
            app.exit(ok && primary->isEnabled() && count == 0 &&
                     value->text() == QStringLiteral("5%") ? 0 : 3);
        });
    }
    return app.exec();
}
