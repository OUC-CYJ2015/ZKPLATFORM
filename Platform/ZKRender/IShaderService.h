#pragma once

#include "zkrender_global.h"
#include <QString>
#include <QStringList>

class ZKRENDER_EXPORT IShaderService
{
public:
    virtual ~IShaderService() = default;

    virtual void registerProfile(const QString& profileId, const QString& description) = 0;
    virtual QStringList profiles() const = 0;
};
