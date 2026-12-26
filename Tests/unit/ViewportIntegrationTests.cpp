#include "ZKMainWindow.h"
#include "ProjectDocumentService.h"
#include "RenderViewWidget.h"
#include <QAction>
#include <QApplication>
#include <QEventLoop>
#include <QLabel>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMouseEvent>
#include <QPointer>
#include <QTableWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QWindow>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed at %d: %s\n", __LINE__, #x); return 1; } } while (false)

static void pump()
{
    QEventLoop loop;
    QTimer::singleShot(100, &loop, &QEventLoop::quit);
    loop.exec();
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    ZKMainWindow frame;
    frame.show();
    auto* area = frame.findChild<QMdiArea*>("zk_workspace");
    auto* label = frame.findChild<QLabel*>("zk.status.viewport");
    auto* table = frame.findChild<QTableWidget*>("zk.document.property_table");
    auto* tree = frame.findChild<QTreeWidget*>("zk.document.tree");
    auto* add = frame.findChild<QAction*>("zk.action.new_3d_viewport");
    auto* plan = frame.findChild<QAction*>("zk.action.new_plan_viewport");
    auto* white = frame.findChild<QAction*>("zk.action.viewport_bg_white");
    auto* black = frame.findChild<QAction*>("zk.action.viewport_bg_black");
    CHECK(area && label && table && tree && add && plan && white && black);
    CHECK(!white->isEnabled());
    frame.projectDocumentService()->newProject("Viewport regression");
    pump();
    CHECK(area->subWindowList().size() == 1);
    QPointer<QMdiSubWindow> first = area->currentSubWindow();
    CHECK(first && qobject_cast<RenderViewWidget*>(first->widget()));
    QPointer<QWindow> input;
    for (auto* w : app.allWindows())
        if (w->objectName() == QStringLiteral("zk.render.input")) input = w;
    CHECK(input);
    add->trigger();
    pump();
    auto* second = area->currentSubWindow();
    CHECK(second && first != second);
    area->setViewMode(QMdiArea::SubWindowView);
    area->tileSubWindows();
    pump();
    area->setActiveSubWindow(second);
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(12,12), QPointF(12,12),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(12,12), QPointF(12,12),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(input, &press);
    QCoreApplication::sendEvent(input, &release);
    pump();
    CHECK(area->currentSubWindow() == first && white->isEnabled());
    CHECK(table->item(2,1) && tree->currentItem());
    const auto title = table->item(2,1)->text();
    CHECK(title.contains("vp_1") && label->text().contains(title) && tree->currentItem()->text(0) == title);
    tree->setFocus();
    white->trigger();
    CHECK(white->isChecked());
    area->setActiveSubWindow(second);
    CHECK(!white->isChecked());
    black->trigger();
    area->setActiveSubWindow(first);
    CHECK(white->isChecked() && !black->isChecked());
    plan->trigger();
    CHECK(!white->isEnabled() && !black->isEnabled());
    area->setActiveSubWindow(first);
    first->close();
    pump();
    CHECK(!first);
    area->setActiveSubWindow(second);
    CHECK(black->isChecked() && !white->isChecked());
    CHECK(frame.projectDocumentService()->closeCurrentProject());
    pump();
    CHECK(!white->isEnabled() && area->subWindowList().isEmpty());
    return 0;
}
