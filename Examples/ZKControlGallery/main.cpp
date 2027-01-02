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
    auto* enabled = new QCheckBox(QObject::tr("启用主按钮"), buttons);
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
    tabs->addTab(inputs, QObject::tr("输入与选择 · Qt 基线"));
    auto* form = new QFormLayout(inputs);
    form->setContentsMargins(24, 24, 24, 24);
    form->addRow(QObject::tr("视图名称"), new QLineEdit(QObject::tr("工程总览"), inputs));
    auto* position = new QComboBox(inputs);
    position->addItems({QObject::tr("右上"), QObject::tr("左上"), QObject::tr("右下"), QObject::tr("左下")});
    form->addRow(QObject::tr("屏幕位置"), position);
    auto* slider = new QSlider(Qt::Horizontal, inputs);
    slider->setRange(5, 100);
    auto* value = new QLabel(inputs);
    QObject::connect(slider, &QSlider::valueChanged, value, [value](int n) {
        value->setText(QString::number(n) + QStringLiteral("%"));
    });
    slider->setValue(80);
    form->addRow(QObject::tr("不透明度"), slider);
    form->addRow(QObject::tr("当前值"), value);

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
            app.exit(ok && primary->isEnabled() && count == 0 &&
                     value->text() == QStringLiteral("5%") ? 0 : 3);
        });
    }
    return app.exec();
}
