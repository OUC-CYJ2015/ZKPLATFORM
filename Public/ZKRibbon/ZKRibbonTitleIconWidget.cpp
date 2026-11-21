// ZKRibbonTitleIconWidget.cpp
#include "ZKRibbonTitleIconWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QApplication>
#include <QStyle>
#include <QScreen>
#include <QWindow>
#include <QAction>
#include <QDebug>
/**
 * @brief ZKRibbonTitleIconWidget::ZKRibbonTitleIconWidget
 * 构造函数，初始化标题栏图标控件
 * @param parent 父窗口部件
 */
ZKRibbonTitleIconWidget::ZKRibbonTitleIconWidget(QWidget* parent)
    : QWidget(parent), m_widget(nullptr), m_iconSize(16, 16), mPadding(1)
{
    setCursor(Qt::ArrowCursor);
    createContextMenu();
}

/**
 * @brief ZKRibbonTitleIconWidget::setWidget
 * 设置关联的窗口对象，使用QPointer确保安全性
 * @param window 要关联的窗口
 */
void ZKRibbonTitleIconWidget::setWidget(QWidget* window)
{
    m_widget = window;
}

/**
 * @brief 关联的窗口对象
 * @return
 */
QWidget* ZKRibbonTitleIconWidget::widget() const
{
    return m_widget.data();
}

/**
 * @brief ZKRibbonTitleIconWidget::setIcon
 * 设置显示的图标
 * @param icon 要显示的图标
 */
void ZKRibbonTitleIconWidget::setIcon(const QIcon& icon)
{
    m_icon = icon;
    update();
}

/**
 * @brief 图标
 * @return
 */
QIcon ZKRibbonTitleIconWidget::icon() const
{
    return m_icon;
}

/**
 * @brief ZKRibbonTitleIconWidget::setIconSize
 * 设置图标大小
 * @param size 图标尺寸
 */
void ZKRibbonTitleIconWidget::setIconSize(const QSize& size)
{
    m_iconSize = size;
    update();
}

/**
 * @brief 图标大小
 * @return
 */
QSize ZKRibbonTitleIconWidget::iconSize() const
{
    return m_iconSize;
}

/**
 * @brief 内边距
 * @return
 */
int ZKRibbonTitleIconWidget::padding() const
{
    return mPadding;
}

/**
 * @brief 设置内边距
 * @param v
 */
void ZKRibbonTitleIconWidget::setPadding(int v)
{
    mPadding = v;
}

QSize ZKRibbonTitleIconWidget::sizeHint() const
{
    return QSize(m_iconSize.width() + mPadding, m_iconSize.height() + mPadding);
}

void ZKRibbonTitleIconWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    // 绘制图标
    if (!m_icon.isNull()) {
        QSize iconSize = m_iconSize.scaled(rect().size(), Qt::KeepAspectRatio);
        iconSize.setWidth(iconSize.width() - 2 * padding());
        iconSize.setHeight(iconSize.height() - 2 * padding());
        iconSize       = iconSize.expandedTo(QSize(8, 8));
        QRect iconRect = QRect(
            (width() - iconSize.width()) / 2, (height() - iconSize.height()) / 2, iconSize.width(), iconSize.height());
        m_icon.paint(&painter, iconRect);
    }
}

void ZKRibbonTitleIconWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_widget) {
        if (m_contextMenu) {
            QPoint menuPos = mapToGlobal(QPoint(0, height()));
            m_contextMenu->popup(menuPos);
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void ZKRibbonTitleIconWidget::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_contextMenu && m_widget) {
        QPoint menuPos = event->globalPos();
        m_contextMenu->popup(menuPos);
        event->accept();
        return;
    }
    QWidget::contextMenuEvent(event);
}

/**
 * @brief 创建上下文菜单，包含标准的窗口控制选项
 */
void ZKRibbonTitleIconWidget::createContextMenu()
{
    m_contextMenu = new QMenu(this);
    setupMenuActions();
}

/**
 * @brief 设置菜单动作，包括还原、移动、大小、最小化、最大化和关闭操作
 */
void ZKRibbonTitleIconWidget::setupMenuActions()
{
    // 还原菜单项
    QAction* restoreAction = new QAction(tr("Restore(R)"), this);  // cn:还原
    restoreAction->setIcon(style()->standardIcon(QStyle::SP_TitleBarNormalButton));
    connect(restoreAction, &QAction::triggered, this, &ZKRibbonTitleIconWidget::onRestore);

    // 移动菜单项
    QAction* moveAction = new QAction(tr("Move(M)"), this);  // cn:移动
    connect(moveAction, &QAction::triggered, this, &ZKRibbonTitleIconWidget::onMove);

    // 大小菜单项
    QAction* sizeAction = new QAction(tr("Size(S)"), this);  // cn:大小
    connect(sizeAction, &QAction::triggered, this, &ZKRibbonTitleIconWidget::onSize);

    // 分隔线
    m_contextMenu->addSeparator();

    // 最小化菜单项
    QAction* minimizeAction = new QAction(tr("Minimize(N)"), this);  // cn:最小化
    minimizeAction->setIcon(style()->standardIcon(QStyle::SP_TitleBarMinButton));
    connect(minimizeAction, &QAction::triggered, this, &ZKRibbonTitleIconWidget::onMinimize);

    // 最大化菜单项
    QAction* maximizeAction = new QAction(tr("Maximize(X)"), this);  // cn:最小化
    maximizeAction->setIcon(style()->standardIcon(QStyle::SP_TitleBarMaxButton));
    connect(maximizeAction, &QAction::triggered, this, &ZKRibbonTitleIconWidget::onMaximize);

    // 分隔线
    m_contextMenu->addSeparator();

    // 关闭菜单项
    QAction* closeAction = new QAction(tr("Close(C)"), this);  // cn:关闭
    closeAction->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
    connect(closeAction, &QAction::triggered, this, &ZKRibbonTitleIconWidget::onClose);

    // 添加到菜单
    m_contextMenu->addAction(restoreAction);
    m_contextMenu->addAction(moveAction);
    m_contextMenu->addAction(sizeAction);
    m_contextMenu->addAction(minimizeAction);
    m_contextMenu->addAction(maximizeAction);
    m_contextMenu->addAction(closeAction);
}

/**
 * @brief ZKRibbonTitleIconWidget::onRestore
 * 还原窗口到正常大小
 */
void ZKRibbonTitleIconWidget::onRestore()
{
    if (m_widget) {
        m_widget->showNormal();
    }
}

/**
 * @brief ZKRibbonTitleIconWidget::onMove
 * 启动窗口移动模式
 */
void ZKRibbonTitleIconWidget::onMove()
{
    if (m_widget) {
        // 在实际应用中，这里可以触发窗口移动逻辑
        // 或者通过其他方式实现移动功能
        m_widget->setFocus();
    }
}

/**
 * @brief ZKRibbonTitleIconWidget::onSize
 * 启动窗口大小调整模式
 */
void ZKRibbonTitleIconWidget::onSize()
{
    if (m_widget) {
        // 在实际应用中，这里可以触发窗口大小调整逻辑
        // 或者通过其他方式实现大小调整功能
        m_widget->setFocus();
    }
}

/**
 * @brief ZKRibbonTitleIconWidget::onMinimize
 * 最小化窗口
 */
void ZKRibbonTitleIconWidget::onMinimize()
{
    if (m_widget) {
        m_widget->showMinimized();
    }
}

/**
 * @brief ZKRibbonTitleIconWidget::onMaximize
 * 切换窗口最大化状态
 */
void ZKRibbonTitleIconWidget::onMaximize()
{
    if (m_widget) {
        if (m_widget->isMaximized()) {
            m_widget->showNormal();
        } else {
            m_widget->showMaximized();
        }
    }
}

/**
 * @brief ZKRibbonTitleIconWidget::onClose
 * 关闭窗口
 */
void ZKRibbonTitleIconWidget::onClose()
{
    if (m_widget) {
        m_widget->close();
    }
}
