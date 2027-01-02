#pragma once
#include <QString>
#include <QStringList>
#include <QQuaternion>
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
    bool animate = true;
    int durationMs = 400;
    bool showFrame = true;
    QString frameName = QStringLiteral("WCS");
    QQuaternion frameRotation;
    QStringList frameNames;
    std::function<void(QString)> requestFrame;
    bool showLabels = true;
    QStringList faceLabels; // Optional overrides: left, right, front, back, bottom, top.
};
}
