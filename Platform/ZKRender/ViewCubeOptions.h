#pragma once
#include <QString>

namespace ZKRender {
struct ViewCubeOptions {
    QString corner = QStringLiteral("top-right");
    int sizePercent = 0; // zero selects automatic sizing
    float inactiveOpacity = .45f;
    bool snap = true;
    bool fit = true;
    bool upright = true;
    bool compass = true;
};
}
