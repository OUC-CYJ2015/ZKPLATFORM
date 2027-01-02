#include "stdafx.h"
#include "ViewCubeSettingsDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

namespace
{
    constexpr int kMinPercent = 5;
    constexpr int kMaxPercent = 100;
}

ViewCubeSettingsDialog::ViewCubeSettingsDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("ViewCube 设置"));
    setModal(true);
    resize(520, 560);

    QVBoxLayout* rootLayout = new QVBoxLayout(this);

    QGroupBox* displayGroup = new QGroupBox(tr("显示"), this);
    QFormLayout* displayLayout = new QFormLayout(displayGroup);

    m_comboScreenPosition = new QComboBox(displayGroup);
    m_comboScreenPosition->addItem(tr("右上"), QStringLiteral("top-right"));
    m_comboScreenPosition->addItem(tr("左上"), QStringLiteral("top-left"));
    m_comboScreenPosition->addItem(tr("右下"), QStringLiteral("bottom-right"));
    m_comboScreenPosition->addItem(tr("左下"), QStringLiteral("bottom-left"));
    displayLayout->addRow(tr("屏幕位置:"), m_comboScreenPosition);

    m_checkSizeAuto = new QCheckBox(tr("自动"), displayGroup);
    m_sliderSize = new QSlider(Qt::Horizontal, displayGroup);
    m_sliderSize->setRange(kMinPercent, kMaxPercent);
    m_labelSizeValue = new QLabel(displayGroup);
    m_labelSizeValue->setMinimumWidth(48);
    QHBoxLayout* sizeLayout = new QHBoxLayout;
    sizeLayout->addWidget(m_checkSizeAuto);
    sizeLayout->addWidget(m_sliderSize, 1);
    sizeLayout->addWidget(m_labelSizeValue);
    displayLayout->addRow(tr("ViewCube 大小:"), sizeLayout);

    m_sliderInactiveOpacity = new QSlider(Qt::Horizontal, displayGroup);
    m_sliderInactiveOpacity->setRange(kMinPercent, kMaxPercent);
    m_labelOpacityValue = new QLabel(displayGroup);
    m_labelOpacityValue->setMinimumWidth(48);
    QHBoxLayout* opacityLayout = new QHBoxLayout;
    opacityLayout->addWidget(m_sliderInactiveOpacity, 1);
    opacityLayout->addWidget(m_labelOpacityValue);
    displayLayout->addRow(tr("不活动时的不透明度:"), opacityLayout);

    m_checkShowUcsMenu = new QCheckBox(tr("显示 WCS/UCS 导航菜单"), displayGroup);
    displayLayout->addRow(QString(), m_checkShowUcsMenu);

    rootLayout->addWidget(displayGroup);

    QGroupBox* dragGroup = new QGroupBox(tr("在 ViewCube 上拖动时"), this);
    QVBoxLayout* dragLayout = new QVBoxLayout(dragGroup);
    m_checkDragCaptureNearest = new QCheckBox(tr("捕捉到最近的视图"), dragGroup);
    dragLayout->addWidget(m_checkDragCaptureNearest);
    rootLayout->addWidget(dragGroup);

    QGroupBox* clickGroup = new QGroupBox(tr("在 ViewCube 上单击时"), this);
    QVBoxLayout* clickLayout = new QVBoxLayout(clickGroup);
    m_checkClickZoomToFit = new QCheckBox(tr("点击立方体后缩放至全部可见对象"), clickGroup);
    m_checkClickUseViewportContext = new QCheckBox(tr("切换视图时使用视图特场（预留）"), clickGroup);
    m_checkClickAlignUcs = new QCheckBox(tr("将 ViewCube 设置为当前 UCS 的方向（预留）"), clickGroup);
    clickLayout->addWidget(m_checkClickZoomToFit);
    clickLayout->addWidget(m_checkClickUseViewportContext);
    clickLayout->addWidget(m_checkClickAlignUcs);
    rootLayout->addWidget(clickGroup);

    m_checkKeepSceneUpright = new QCheckBox(tr("拖动立方体时保持场景正立"), this);
    m_checkShowCompassBelow = new QCheckBox(tr("显示贴底罗盘"), this);
    rootLayout->addWidget(m_checkKeepSceneUpright);
    rootLayout->addWidget(m_checkShowCompassBelow);
    m_compassHoverOnly = new QCheckBox(tr("仅在鼠标悬停时显示罗盘"), this);
    rootLayout->addWidget(m_compassHoverOnly);
    connect(m_checkShowCompassBelow, &QCheckBox::toggled, m_compassHoverOnly, &QWidget::setEnabled);

    QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton* btnRestore = new QPushButton(tr("恢复默认设置"), this);
    buttonBox->addButton(btnRestore, QDialogButtonBox::ResetRole);
    rootLayout->addWidget(buttonBox);


    m_checkClickUseViewportContext->setEnabled(false);
    m_checkClickAlignUcs->setEnabled(false);
    connect(m_checkSizeAuto, &QCheckBox::toggled, this, [this](bool) {
        updateUiState();
    });
    connect(m_sliderSize, &QSlider::valueChanged, this, [this](int value) {
        m_labelSizeValue->setText(QStringLiteral("%1 %").arg(value));
    });
    connect(m_sliderInactiveOpacity, &QSlider::valueChanged, this, [this](int value) {
        m_labelOpacityValue->setText(QStringLiteral("%1 %").arg(value));
    });
    connect(btnRestore, &QPushButton::clicked, this, [this]() {
        setSettings(ViewCubeSettingsData{});
    });
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    setSettings(ViewCubeSettingsData{});
}

void ViewCubeSettingsDialog::setSettings(const ViewCubeSettingsData& settings)
{
    m_original = settings;
    const int posIndex = m_comboScreenPosition->findData(settings.screenPosition);
    m_comboScreenPosition->setCurrentIndex(posIndex >= 0 ? posIndex : 0);
    m_checkSizeAuto->setChecked(settings.sizeAuto);
    m_sliderSize->setValue(qBound(kMinPercent, settings.sizePercent, kMaxPercent));
    m_sliderInactiveOpacity->setValue(opacityToPercent(settings.inactiveOpacity));
    m_checkShowUcsMenu->setChecked(settings.showUcsMenu);
    m_checkDragCaptureNearest->setChecked(settings.dragCaptureNearest);
    m_checkClickZoomToFit->setChecked(settings.clickZoomToFit);
    m_checkClickUseViewportContext->setChecked(settings.clickUseViewportContext);
    m_checkClickAlignUcs->setChecked(settings.clickAlignUcs);
    m_checkKeepSceneUpright->setChecked(settings.keepSceneUpright);
    m_checkShowCompassBelow->setChecked(settings.showCompassBelow);
    m_compassHoverOnly->setChecked(settings.compassHoverOnly);
    m_compassHoverOnly->setEnabled(settings.showCompassBelow);
    updateUiState();
}

ViewCubeSettingsData ViewCubeSettingsDialog::settings() const
{
    ViewCubeSettingsData out = m_original;
    out.screenPosition = m_comboScreenPosition->currentData().toString();
    out.sizeAuto = m_checkSizeAuto->isChecked();
    out.sizePercent = m_sliderSize->value();
    out.inactiveOpacity = percentToOpacity(m_sliderInactiveOpacity->value());
    out.showUcsMenu = m_checkShowUcsMenu->isChecked();
    out.dragCaptureNearest = m_checkDragCaptureNearest->isChecked();
    out.clickZoomToFit = m_checkClickZoomToFit->isChecked();
    out.clickUseViewportContext = m_checkClickUseViewportContext->isChecked();
    out.clickAlignUcs = m_checkClickAlignUcs->isChecked();
    out.keepSceneUpright = m_checkKeepSceneUpright->isChecked();
    out.compassHoverOnly = m_compassHoverOnly->isChecked();
    out.showCompassBelow = m_checkShowCompassBelow->isChecked();
    return out;
}

void ViewCubeSettingsDialog::updateUiState()
{
    const bool autoSize = m_checkSizeAuto->isChecked();
    m_sliderSize->setEnabled(!autoSize);
    m_labelSizeValue->setEnabled(!autoSize);
}

int ViewCubeSettingsDialog::opacityToPercent(float opacity)
{
    const int percent = qRound(opacity * 100.0f);
    return qBound(kMinPercent, percent, kMaxPercent);
}

float ViewCubeSettingsDialog::percentToOpacity(int percent)
{
    return static_cast<float>(qBound(kMinPercent, percent, kMaxPercent)) / 100.0f;
}
