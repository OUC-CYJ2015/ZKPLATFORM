#pragma once
#include <QString>
#include <QStringList>
#include <QQuaternion>
#include <QJsonObject>
#include <functional>

namespace ZKRender {
struct ViewCubeOptions {
    QString corner = QStringLiteral("top-right");
    int sizePercent = 0; // zero selects automatic sizing
    float inactiveOpacity = .45f;
    bool snap = true;
    bool fit = true;
    bool upright = true;
    bool compass = true;
    bool compassHoverOnly = false;
    bool animate = true;
    int durationMs = 400;
    bool showFrame = true;
    QString frameName = QStringLiteral("WCS");
    QQuaternion frameRotation;
    QStringList frameNames;
    std::function<void(QString)> requestFrame;
    QJsonObject homeState;
    std::function<void(bool)> saveHome, setParallel, setCompass, projectionChanged;
    std::function<bool()> parallel;
    std::function<void()> settings;
    std::function<void(QQuaternion)> defineFrame;
    bool showLabels = true;
    QStringList faceLabels; // Optional overrides: left, right, front, back, bottom, top.
};
}
