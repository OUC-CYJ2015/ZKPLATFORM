#pragma once
#include <QCryptographicHash>
#include <QFile>

namespace ZKPluginRuntime
{
inline QByteArray fingerprint(const QString& path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
        return {};
    return hash.result();
}
}
