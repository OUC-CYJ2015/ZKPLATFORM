#pragma once
#include <QString>

namespace ZKPluginRuntime::Services
{
// Logical IDs are independent of Qt interface IIDs. Reserved IDs do not imply availability.
inline QString log()       { return QStringLiteral("com.zkun.platform.log"); }
inline QString pluginData() { return QStringLiteral("com.zkun.platform.pluginData"); }
inline QString pluginDataSchema() { return QStringLiteral("com.zkun.platform.pluginDataSchema"); }
inline QString project()   { return QStringLiteral("com.zkun.platform.project"); }
inline QString command()   { return QStringLiteral("com.zkun.platform.command"); }
inline QString selection() { return QStringLiteral("com.zkun.platform.selection"); }
inline QString render()    { return QStringLiteral("com.zkun.platform.render"); }
inline QString geometry()  { return QStringLiteral("com.zkun.platform.geometry"); }
inline QString task()      { return QStringLiteral("com.zkun.platform.task"); }
}
