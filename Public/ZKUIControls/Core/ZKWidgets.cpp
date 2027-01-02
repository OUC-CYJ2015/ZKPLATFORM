#include "ZKWidgets.h"
#include "ZKControlFactory.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QJsonObject>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStyle>
#include <QVBoxLayout>
#ifdef ZK_USE_FLUENT_UI
#include <FluentQt/BasicInput.h>
#include <FluentQt/TextFields.h>
#include <FluentQt/Design.h>
#include <FluentQt/DialogsFlyouts.h>
#endif

static QJsonObject catalog(const QString& name)
{
    static const bool registered = [] { Q_INIT_RESOURCE(zkcontrols); return true; }();
    Q_UNUSED(registered)
    QFile file(QStringLiteral(":/zk/controls/") + name);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

namespace {
bool darkMode = false;
struct Binding { QString key; QIcon original; };
QHash<QAction*, Binding> actions;
}

void ZKThemeManager::syncHostTheme(bool dark)
{
    darkMode = dark;
#ifdef ZK_USE_FLUENT_UI
    using Theme = fluent::FluentElement;
    Theme::setTheme(dark ? Theme::Dark : Theme::Light);
#endif
    for (auto* action : actions.keys()) {
        if (actions.contains(action)) {
            const auto binding = actions.value(action);
            action->setIcon(ZKIconManager::icon(binding.key, binding.original));
        }
    }
}

void ZKThemeManager::apply(QWidget& window, bool dark)
{
    syncHostTheme(dark);
    QPalette p = qApp->style()->standardPalette();
    const QColor text(dark ? "#f5f5f5" : "#1a1a1a");
    p.setColor(QPalette::Window, QColor(dark ? "#202020" : "#f3f3f3"));
    p.setColor(QPalette::Base, QColor(dark ? "#2b2b2b" : "#ffffff"));
    p.setColor(QPalette::Button, QColor(dark ? "#383838" : "#fafafa"));
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText}) {
        p.setColor(role, text);
        p.setColor(QPalette::Disabled, role, QColor(dark ? "#999999" : "#777777"));
    }
    p.setColor(QPalette::Highlight, QColor(dark ? "#60cdff" : "#0067c0"));
    p.setColor(QPalette::HighlightedText, dark ? Qt::black : Qt::white);
    window.setPalette(p);
}

QIcon ZKIconManager::icon(const QString& key, const QIcon& fallback)
{
    static const auto names = catalog(QStringLiteral("icons.json"));
    const QString name = names.value(key).toString();
    if (name.isEmpty())
        return fallback;
#ifdef ZK_USE_FLUENT_UI
    if (!Typography::Icons::glyph(name).isEmpty()) {
        QIcon result;
        for (int size : {16, 20, 24, 32}) {
            for (double scale : {1., 1.25, 1.5, 2.}) {
                const int px = qRound(size * scale);
                QPixmap pix(px, px);
                pix.setDevicePixelRatio(scale);
                pix.fill(Qt::transparent);
                QPainter painter(&pix);
                painter.setPen(darkMode ? Qt::white : Qt::black);
                Typography::Icons::paintGlyph(painter, QRectF(0, 0, size, size), name, size);
                painter.end();
                result.addPixmap(pix);
            }
        }
        return result;
    }
#endif
    if (!fallback.isNull())
        return fallback;
    static const QHash<QString, QStyle::StandardPixmap> standard {
        {"file.open", QStyle::SP_DialogOpenButton}, {"file.save", QStyle::SP_DialogSaveButton},
        {"edit.undo", QStyle::SP_ArrowBack}, {"edit.delete", QStyle::SP_TrashIcon},
        {"window.close", QStyle::SP_DialogCloseButton}, {"status.warning", QStyle::SP_MessageBoxWarning}
    };
    return standard.contains(key) ? qApp->style()->standardIcon(standard.value(key)) : QIcon{};
}

bool ZKIconManager::bind(QAction& action, const QString& key)
{
    static const auto mapping = catalog(QStringLiteral("action-icons.json"));
    const auto resolved = key.isEmpty() ? mapping.value(action.objectName()).toString() : key;
    static const auto names = catalog(QStringLiteral("icons.json"));
    if (!names.contains(resolved))
        return false;
    if (!actions.contains(&action)) {
        actions.insert(&action, {resolved, action.icon()});
        QObject::connect(&action, &QObject::destroyed, [a = &action] { actions.remove(a); });
    }
    actions[&action].key = resolved;
    action.setIcon(icon(resolved, actions.value(&action).original));
    return true;
}

namespace ZKControlFactory {
#ifdef ZK_USE_FLUENT_UI
using Check = fluent::basicinput::CheckBox;
using Combo = fluent::basicinput::ComboBox;
using Slider = fluent::basicinput::Slider;
using Edit = fluent::textfields::LineEdit;
#else
using Check = QCheckBox;
using Combo = QComboBox;
using Slider = QSlider;
using Edit = QLineEdit;
#endif
QCheckBox* checkBox(const QString& label, QWidget* parent) { return new Check(label, parent); }
QComboBox* comboBox(QWidget* parent) { return new Combo(parent); }
QSlider* slider(QWidget* parent) { return new Slider(Qt::Horizontal, parent); }
QLineEdit* lineEdit(QWidget* parent) { return new Edit(parent); }
}

ZKDialog::ZKDialog(QWidget* parent, const QString& title, QWidget* content,
                   std::function<QString()> validate) : QDialog(parent)
{
    setWindowTitle(title);
    if (parent) setPalette(parent->palette());
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    auto* area = new QScrollArea(this);
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setWidget(content);
    root->addWidget(area);
    auto* error = new QLabel(this);
    error->setWordWrap(true);
    error->setTextFormat(Qt::PlainText);
    error->hide();
    root->addWidget(error);
    auto* row = new QHBoxLayout;
    row->addStretch();
    using namespace ZKControlFactory;
    auto* ok = button(tr("确定"), this, ButtonRole::Primary);
    ok->setObjectName("zk.accept");
    ok->setDefault(true);
    auto* cancel = button(tr("取消"), this);
    for (auto* b : {ok, cancel}) {
        b->setMinimumSize(88, 32);
        row->addWidget(b);
    }
    root->addLayout(row);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, [this, validate, error] {
        const auto message = validate ? validate() : QString();
        if (message.isEmpty()) accept();
        else {
            error->setText(message);
            error->show();
        }
    });
}

ZKMessageBox::Result ZKMessageBox::ask(QWidget* parent, const QString& title,
                                      const QString& text, const QString& primary,
                                      const QString& secondary)
{
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    const auto cancel = QObject::tr("取消");
#ifdef ZK_USE_FLUENT_UI
    using Dialog = fluent::dialogs_flyouts::ContentDialog;
    Dialog dialog(parent);
    dialog.setTitle(title);
    dialog.setContent(label);
    dialog.setPrimaryButtonText(primary);
    dialog.setSecondaryButtonText(secondary);
    dialog.setCloseButtonText(cancel);
    dialog.setDefaultButton(Dialog::Close);
    const int code = dialog.exec();
    if (code == Dialog::ResultPrimary) return Result::Primary;
    if (code == Dialog::ResultSecondary && !secondary.isEmpty()) return Result::Secondary;
#else
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    if (parent) dialog.setPalette(parent->palette());
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->addWidget(label);
    auto* row = new QHBoxLayout;
    layout->addLayout(row);
    row->addStretch();
    auto add = [&](const QString& caption, int code) {
        auto* b = ZKControlFactory::button(caption, &dialog);
        b->setAutoDefault(false);
        row->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, &dialog, [&dialog, code] { dialog.done(code); });
        return b;
    };
    add(primary, 1);
    if (!secondary.isEmpty()) add(secondary, 2);
    auto* close = add(cancel, 0);
    close->setDefault(true);
    close->setFocus();
    dialog.resize(400, 180);
    const int code = dialog.exec();
    if (code == 1) return Result::Primary;
    if (code == 2) return Result::Secondary;
#endif
    return Result::Cancel;
}
