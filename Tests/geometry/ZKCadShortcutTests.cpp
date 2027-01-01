#include "CadShortcut_p.h"
#include <QDialog>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QStatusBar>
#include <QToolButton>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed %d: %s\n",__LINE__,#x); return 1; } } while(false)

class Receiver : public QObject {
public:
    int presses=0;
    bool eventFilter(QObject*,QEvent* e) override {
        if (e->type()==QEvent::KeyPress) { ++presses; return true; }
        return false;
    }
};

static void key(QObject* target,int code=Qt::Key_F3,Qt::KeyboardModifiers mods={},bool repeat=false)
{
    for (auto type:{QEvent::ShortcutOverride,QEvent::KeyPress,QEvent::KeyRelease}) {
        QKeyEvent event(type,code,mods,QString(),repeat);
        event.ignore();
        QCoreApplication::sendEvent(target,&event);
    }
}

int main(int argc,char** argv)
{
    QApplication app(argc,argv);
    QMainWindow frame;
    auto* window=new QWindow;
    frame.setCentralWidget(QWidget::createWindowContainer(window));
    auto* field=new QLineEdit(&frame);
    auto* button=new QToolButton(&frame);
    frame.statusBar()->addPermanentWidget(field);
    frame.statusBar()->addPermanentWidget(button);
    QAction snap(&frame);
    snap.setCheckable(true);
    button->setDefaultAction(&snap);
    frame.show();
    app.processEvents();
    Receiver receiver;
    window->installEventFilter(&receiver);
    field->installEventFilter(&receiver);
    int changes=0;
    QObject::connect(&snap,&QAction::toggled,&frame,[&]{++changes;});
    QAction competing(&frame);
    competing.setShortcut(QKeySequence(Qt::Key_F3));
    frame.addAction(&competing);
    int competingHits=0;
    QObject::connect(&competing,&QAction::triggered,&frame,[&]{++competingHits;});
    CadSnapShortcut route(&frame,&snap,nullptr);
    QString diagnostic;
    route.trace=[&](const QString& message){diagnostic=message;};
    field->setText("@10<90");
    field->setSelection(1,2);
    for (QObject* target:QList<QObject*>{window,field,button,frame.windowHandle(),&frame}) {
        for (int i=0;i<10;++i) {
            const int before=changes;
            key(target);
            key(target,Qt::Key_F3,{},true);
            CHECK(changes==before+1 && button->isChecked()==snap.isChecked());
        }
    }
    CHECK(changes==50 && !snap.isChecked() && !receiver.presses && !competingHits);
    CHECK(diagnostic.contains("handled=1") && diagnostic.contains("phase=press"));
    competing.setEnabled(false);
    CHECK(field->text()=="@10<90" && field->selectedText()=="10");
    key(field,Qt::Key_F1);
    key(field,Qt::Key_F8);
    key(window,Qt::Key_F3,Qt::ShiftModifier);
    CHECK(receiver.presses==3 && changes==50);
    snap.setEnabled(false);
    key(window);
    CHECK(receiver.presses==4 && changes==50);
    snap.setEnabled(true);
    QDialog modal(&frame);
    modal.setModal(true);
    modal.show();
    app.processEvents();
    key(field);
    CHECK(changes==50);
    modal.hide();
    QMenu popup(&frame);
    popup.addAction("menu");
    popup.popup(frame.mapToGlobal(QPoint(5,5)));
    app.processEvents();
    CHECK(QApplication::activePopupWidget()==&popup);
    key(field);
    CHECK(changes==50);
    popup.hide();
    QMainWindow other;
    key(&other);
    CHECK(changes==50);
    std::puts("F3 targets=5 toggles=50 autoRepeat=0 editor preserved, F1/F8 forwarded");
}
