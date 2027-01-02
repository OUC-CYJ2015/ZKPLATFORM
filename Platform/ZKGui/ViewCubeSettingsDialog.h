#pragma once

#include <QDialog>

class QCheckBox;
class QComboBox;
class QSlider;
class QLabel;

struct ViewCubeSettingsData
{
    QString screenPosition = QStringLiteral("top-right");
    bool sizeAuto = true;
    int sizePercent = 50;
    float inactiveOpacity = 0.45f;
    bool showUcsMenu = true;
    bool dragCaptureNearest = true;
    bool clickZoomToFit = true;
    bool clickUseViewportContext = true;
    bool clickAlignUcs = true;
    bool keepSceneUpright = true;
    bool showCompassBelow = true;
    bool compassHoverOnly = false;
    QString locale = QStringLiteral("zh-CN");
    QString renderMode = QStringLiteral("text");
};

class ViewCubeSettingsForm : public QWidget
{
public:
    explicit ViewCubeSettingsForm(bool modern, QWidget* parent = nullptr);

    void setSettings(const ViewCubeSettingsData& settings);
    ViewCubeSettingsData settings() const;

private:
    void updateUiState();
    static int opacityToPercent(float opacity);
    static float percentToOpacity(int percent);

private:
    ViewCubeSettingsData m_original;
    QComboBox* m_comboScreenPosition = nullptr;
    QCheckBox* m_checkSizeAuto = nullptr;
    QSlider* m_sliderSize = nullptr;
    QLabel* m_labelSizeValue = nullptr;
    QSlider* m_sliderInactiveOpacity = nullptr;
    QLabel* m_labelOpacityValue = nullptr;
    QCheckBox* m_checkShowUcsMenu = nullptr;
    QCheckBox* m_checkDragCaptureNearest = nullptr;
    QCheckBox* m_checkClickZoomToFit = nullptr;
    QCheckBox* m_checkClickUseViewportContext = nullptr;
    QCheckBox* m_checkClickAlignUcs = nullptr;
    QCheckBox* m_checkKeepSceneUpright = nullptr;
    QCheckBox* m_checkShowCompassBelow = nullptr;
    QCheckBox* m_compassHoverOnly = nullptr;
};

class ViewCubeSettingsDialog : public QDialog
{
public:
    explicit ViewCubeSettingsDialog(QWidget* parent = nullptr);
    void setSettings(const ViewCubeSettingsData& data) { m_form->setSettings(data); }
    ViewCubeSettingsData settings() const { return m_form->settings(); }

    // Write the edited copy back only after explicit acceptance.
    static bool edit(QWidget* parent, ViewCubeSettingsData& data, bool modern);

private:
    ViewCubeSettingsForm* m_form;
};
