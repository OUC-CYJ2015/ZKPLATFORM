#pragma once
#include <QObject>
#include <QVector>

namespace ZKPluginRuntime
{
// The command title comes from IPluginCommands. Keys are local to the same entry.
struct RibbonButton
{
    QString key;
    QString icon;     // Qt resource path, or empty for the host default
    QString shortcut; // QKeySequence PortableText
    bool large = true;
};
struct RibbonPanel
{
    QString title;
    QVector<RibbonButton> buttons;
};
struct RibbonPage
{
    QString title;
    QVector<RibbonPanel> panels;
};

class IPluginRibbon
{
public:
    virtual QVector<RibbonPage> ribbonPages() const = 0;
protected:
    virtual ~IPluginRibbon() = default;
};
}
Q_DECLARE_INTERFACE(ZKPluginRuntime::IPluginRibbon, "com.zkun.platform.IPluginRibbon/1.0")
