#pragma once
#include "ILogService.h"
#include "zkplugin_global.h"
#include <QJsonArray>

namespace ZKPluginRuntime
{
class ZKPLUGIN_EXPORT LogService final : public QObject, public ILogService
{
    Q_OBJECT
    Q_INTERFACES(ZKPluginRuntime::ILogService)
public:
    explicit LogService(QObject* parent = nullptr);
    bool write(LogLevel level, const QString& pluginId, const QString& message) noexcept override;
    QJsonArray records() const;

private:
    QJsonArray m_records;
    qint64 m_sequence = 0;
};
}
