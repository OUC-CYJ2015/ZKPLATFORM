#ifndef ZKCOLORMENU_H
#define ZKCOLORMENU_H
#include <QMenu>
#include "ZKColorWidgetsGlobal.h"
class QWidgetAction;
class ZKColorPaletteGridWidget;
class ZKColorGridWidget;
class ZKColorToolButton;
/**
 * \if ENGLISH
 * @brief Standard color menu
 * \endif
 *
 * \if CHINESE
 * @brief 标准颜色菜单
 * \endif
 */
class ZKRIBBON_EXPORT ZKColorMenu : public QMenu
{
    Q_OBJECT
    ZK_COLOR_WIDGETS_DECLARE_PRIVATE(ZKColorMenu)
public:
    /// Constructor for ZKColorMenu
    explicit ZKColorMenu(QWidget* parent = nullptr);
    /// Constructor for ZKColorMenu with title
    explicit ZKColorMenu(const QString& title, QWidget* parent = nullptr);
    /// Destructor for ZKColorMenu
    ~ZKColorMenu();
    /// Quick bind to color button
    void bindToColorToolButton(ZKColorToolButton* btn);
    /// Get theme colors palette action
    QWidgetAction* themeColorsPaletteAction() const;
    /// Get custom colors widget action
    QWidgetAction* getCustomColorsWidgetAction() const;
    /// Get custom color action
    QAction* customColorAction() const;
    /// Get theme colors palette widget
    ZKColorPaletteGridWidget* colorPaletteGridWidget() const;
    /// Get custom colors widget
    ZKColorGridWidget* customColorsWidget() const;
    /// Enable none color action, disabled by default
    void enableNoneColorAction(bool on = true);
    /// Get none color action, returns nullptr until enableNoneColorAction(true) is called
    QAction* noneColorAction() const;
public Q_SLOTS:
    /// Helper slot function to emit selectedColor signal and hide menu
    void emitSelectedColor(const QColor& c);
Q_SIGNALS:
    /**
     * \if ENGLISH
     * @brief Signal emitted when a color is selected
     * @param c Selected color
     * \endif
     *
     * \if CHINESE
     * @brief 选择了颜色触发的信号
     * @param c 选中的颜色
     * \endif
     */
    void selectedColor(const QColor& c);
private Q_SLOTS:
    void onCustomColorActionTriggered(bool on);
    void onNoneColorActionTriggered(bool on);

private:
    void init(const QList< QColor >& themeCls);
};

#endif  // ZKCOLORMENU_H
