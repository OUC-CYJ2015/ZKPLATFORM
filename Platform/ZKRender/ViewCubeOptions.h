#pragma once
#include <QString>
#include <QStringList>

namespace ZKRender {
struct ViewCubeOptions {
    QString corner = QStringLiteral("top-right");
    int sizePercent = 0; // zero selects automatic sizing
    float inactiveOpacity = .45f;
    bool snap = true;
    bool fit = true;
    bool upright = true;
    bool compass = true;
    bool showLabels = true;
    QStringList faceLabels; // Optional overrides: left, right, front, back, bottom, top.
};
}
