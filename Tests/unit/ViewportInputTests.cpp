#include "ZKViewportInput_p.h"
#include <QApplication>
#include <QLineEdit>
#include <QVBoxLayout>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed at %d: %s\n", __LINE__, #x); return 1; } } while (false)

class InputWindow : public QWindow
{
public:
    int clicks = 0;
    int keys = 0;
    void mousePressEvent(QMouseEvent*) override { ++clicks; }
    void keyPressEvent(QKeyEvent*) override { ++keys; }
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QWidget host;
    QVBoxLayout layout(&host);
    QLineEdit before, after;
    QMdiArea area;
    layout.addWidget(&before);
    layout.addWidget(&area);
    layout.addWidget(&after);
    ZKViewportInput::installShortcuts(&area);
    auto* page = new QWidget;
    auto* sub = area.addSubWindow(page);
    sub->setAttribute(Qt::WA_DeleteOnClose);
    auto* input = new InputWindow;
    auto* container = QWidget::createWindowContainer(input, page);
    container->setFocusPolicy(Qt::NoFocus);
    input->installEventFilter(new ZKViewportInput(sub));
    auto* other = area.addSubWindow(new QWidget);
    host.resize(900, 640);
    host.show();
    area.tileSubWindows();
    app.processEvents();
    area.setActiveSubWindow(other);
    CHECK(ZKViewportInput::current(&area) == other);
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(10,10), QPointF(10,10),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(input, &press);
    CHECK(ZKViewportInput::current(&area) == sub && input->clicks == 1);

    auto key = [&](int code, Qt::KeyboardModifiers mods = Qt::NoModifier) {
        QKeyEvent e(QEvent::KeyPress, code, mods);
        QCoreApplication::sendEvent(input, &e);
        app.processEvents();
    };
    key(Qt::Key_Left);
    CHECK(input->keys == 1);
    input->requestActivate();
    app.processEvents();
    key(Qt::Key_Tab);
    auto* forward = app.focusWidget();
    CHECK((forward == &after || forward == &before) && input->keys == 1);
    input->requestActivate();
    app.processEvents();
    key(Qt::Key_Backtab, Qt::ShiftModifier);
    CHECK((app.focusWidget() == &before || app.focusWidget() == &after) && app.focusWidget() != forward);
    CHECK(ZKViewportInput::current(&area) == sub && input->keys == 1);
    key(Qt::Key_F6);
    CHECK(ZKViewportInput::current(&area) == other);
    QKeyEvent reverse(QEvent::KeyPress, Qt::Key_F6, Qt::ShiftModifier);
    QCoreApplication::sendEvent(&before, &reverse);
    app.processEvents();
    CHECK(ZKViewportInput::current(&area) == sub);
    QPointer<QMdiSubWindow> guard(sub);
    sub->close();
    app.sendPostedEvents(nullptr, QEvent::DeferredDelete);
    CHECK(!guard && ZKViewportInput::current(&area) == other);
    other->close();
    app.processEvents();
    CHECK(!ZKViewportInput::current(&area));
    return 0;
}
