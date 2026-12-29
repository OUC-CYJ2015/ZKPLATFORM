#include "LogService.h"
#include <QDateTime>
#include <QJsonObject>
#include <QThread>

namespace ZKPluginRuntime
{
LogService::LogService(QObject* parent) : QObject(parent) {}

bool LogService::write(LogLevel level, const QString& pluginId, const QString& message) noexcept
{
    if (QThread::currentThread() != thread() || pluginId.trimmed().isEmpty() ||
        message.trimmed().isEmpty() || level < LogLevel::Debug || level > LogLevel::Error)
        return false;
    if (m_records.size() >= 512)
        m_records.removeFirst();
    m_records.append(QJsonObject{
        {QStringLiteral("seq"), ++m_sequence},
        {QStringLiteral("utc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("pluginId"), pluginId},
        {QStringLiteral("level"), int(level)},
        {QStringLiteral("message"), message}});
    return true;
}

QJsonArray LogService::records() const
{
    return QThread::currentThread() == thread() ? m_records : QJsonArray{};
}
}
