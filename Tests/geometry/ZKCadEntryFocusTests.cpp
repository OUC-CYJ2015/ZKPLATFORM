#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMainWindow>
#include <QMouseEvent>
#include <QStatusBar>
#include <QTimer>
#include <cstdio>
#include "CadEntryFocus_p.h"
#include "CadCoordinates_p.h"
#include "CadIcons_p.h"
#define CHECK(e) do{if(!(e)){fprintf(stderr,"failed: %s\n",#e);return 1;}}while(0)
static void pump()
{
    QEventLoop loop;
    QTimer::singleShot(100, &loop, &QEventLoop::quit);
    loop.exec();
}

template<class Predicate>
static bool waitFor(Predicate ready)
{
    QElapsedTimer timeout;
    timeout.start();
    while (!ready() && timeout.elapsed() < 4000) pump();
    return ready();
}

static void sendMouse(QWindow* window, QEvent::Type type, QPointF pos, Qt::MouseButton button = Qt::LeftButton,
                      Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    const bool move = type == QEvent::MouseMove;
    QMouseEvent event(type, pos, window->mapToGlobal(pos.toPoint()),
                      move ? Qt::NoButton : button,
                      type == QEvent::MouseButtonRelease ? Qt::NoButton : button,
                      modifiers);
    QCoreApplication::sendEvent(window, &event);
}

int main(int argc,char** argv) {
    QApplication app(argc,argv);
    for (int shape=CadIcons::Line;shape<=CadIcons::Measure;++shape) {
        const auto light=CadIcons::make(CadIcons::Shape(shape),false);
        const auto dark=CadIcons::make(CadIcons::Shape(shape),true);
        for (int size:{16,32,64,96}) {
            const auto a=light.pixmap(size,size).toImage();
            const auto b=dark.pixmap(size,size).toImage();
            CHECK(!a.isNull() && !b.isNull() && a!=b);
            int solid=0;
            for (int y=0;y<a.height();++y)
                for (int x=0;x<a.width();++x)
                    solid+=a.pixelColor(x,y).alpha()>128;
            CHECK(solid>8 && solid<a.width()*a.height()/2);
        }
    }
    QMainWindow frame;
    auto* input=new QWindow;
    frame.setCentralWidget(QWidget::createWindowContainer(input));
    auto* field=new QLineEdit(&frame);
    new CadInput::EntryFocus(field);
    frame.statusBar()->addPermanentWidget(field);
    frame.resize(800,600);
    frame.show();pump();
    CadInput::Path path;
    path.begin(CadInput::Mode::Polyline);
    QObject::connect(field,&QLineEdit::returnPressed,[&]{
        std::optional<CadInput::Position> base;
        if (!path.vertices().empty()) base=path.vertices().last().world;
        auto p=CadInput::parseCoordinates(field->text(),{},base);
        if (p && path.accept({*p,{},{}})) field->clear();
        else field->selectAll();
    });
    auto stroke=[&](int code,QString text=QString()) {
        if (!field->hasFocus() || QApplication::focusObject()!=field) return false;
        QKeyEvent press(QEvent::KeyPress,code,Qt::NoModifier,text);
        QCoreApplication::sendEvent(QApplication::focusObject(),&press);
        if (QApplication::focusObject()==field) {
            QKeyEvent release(QEvent::KeyRelease,code,Qt::NoModifier,text);
            QCoreApplication::sendEvent(field,&release);
        }
        return true;
    };
    auto type=[&](const QString& text) {
        for (QChar ch:text)
            if (!stroke(ch.unicode(),QString(ch))) return false;
        if (!stroke(Qt::Key_Return,"\r")) return false;
        pump();
        return true;
    };
    auto clickEntry=[&] {
        const auto point=field->mapTo(&frame,field->rect().center());
        sendMouse(frame.windowHandle(),QEvent::MouseButtonPress,point);
        sendMouse(frame.windowHandle(),QEvent::MouseButtonRelease,point);
        return waitFor([&]{return field->isVisible() && field->hasFocus() && QApplication::focusObject()==field;});
    };
    input->requestActivate();pump();
    CadInput::focusEntry(field,Qt::ShortcutFocusReason);
    field->insert("1");
    pump();
    CHECK(type("00,200,0"));
    CHECK(type("@10,5,0"));
    CHECK(type("@10<90"));
    CHECK(path.vertices().size()==3);
    CHECK((path.vertices().last().world==CadInput::Position{110,215,0}));
    input->requestActivate();pump();
    CHECK(clickEntry());
    CHECK(type("@1,1"));
    CHECK(path.vertices().size()==4);
    CHECK((path.vertices().last().world==CadInput::Position{111,216,0}));
    puts("focus probe passed");
}
