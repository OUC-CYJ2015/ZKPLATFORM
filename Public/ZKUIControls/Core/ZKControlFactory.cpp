#include "ZKControlFactory.h"
#include <QApplication>
#include <QPushButton>
#ifdef ZK_USE_FLUENT_UI
#include <FluentQt/FluentQt.h>
#include <FluentQt/BasicInput.h>
#endif

namespace ZKControlFactory {
void prepareApplication()
{
#ifdef ZK_USE_FLUENT_UI
    fluent::prepareHighDpiApplication();
#endif
}

bool initialize()
{
    if (!qobject_cast<QApplication*>(QCoreApplication::instance()))
        return false;
#ifdef ZK_USE_FLUENT_UI
    return fluent::initializeResources();
#else
    return true;
#endif
}

bool usesFluent()
{
#ifdef ZK_USE_FLUENT_UI
    return true;
#else
    return false;
#endif
}

QPushButton* button(const QString& text, QWidget* parent, ButtonRole role)
{
#ifdef ZK_USE_FLUENT_UI
    auto* result = new fluent::basicinput::Button(text, parent);
    if (role == ButtonRole::Primary)
        result->setFluentStyle(fluent::basicinput::Button::Accent);
#else
    auto* result = new QPushButton(text, parent);
    result->setDefault(role == ButtonRole::Primary);
#endif
    return result;
}
}
