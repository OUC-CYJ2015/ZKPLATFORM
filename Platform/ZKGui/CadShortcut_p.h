#pragma once
#include <QAction>
#include <QApplication>
#include <QKeyEvent>
#include <QPointer>
#include <QWidget>
#include <QWindow>
#include <functional>

// A window shortcut and a native child do not always receive the same
// ShortcutOverride. Claim the whole F3 sequence before Qt resolves shortcuts.
class CadSnapShortcut final : public QObject
{
public:
    CadSnapShortcut(QWidget* window,QAction* action,QObject* parent)
        : QObject(parent),host(window),snap(action)
    {
        qApp->installEventFilter(this);
    }
    std::function<void(const QString&)> trace;
private:
    bool belongs(QObject* receiver) const
    {
        if (auto* widget=qobject_cast<QWidget*>(receiver)) return widget->window()==host;
        auto* window=qobject_cast<QWindow*>(receiver);
        auto* top=host->windowHandle();
        return top && window && (window==top || top->isAncestorOf(window,QWindow::ExcludeTransients));
    }
    bool eventFilter(QObject* receiver,QEvent* event) override
    {
        const auto type=event->type();
        if (type!=QEvent::ShortcutOverride && type!=QEvent::KeyPress && type!=QEvent::KeyRelease)
            return false;
        const auto* key=static_cast<QKeyEvent*>(event);
        const int code=key->key();
        if (code!=Qt::Key_F3 && code!=Qt::Key_F1 && code!=Qt::Key_Help && code!=Qt::Key_F8)
            return false;
        if (!host || !snap || !belongs(receiver)) return false;
        const bool take=code==Qt::Key_F3 && key->modifiers()==Qt::NoModifier &&
            snap->isEnabled() && !QApplication::activeModalWidget() && !QApplication::activePopupWidget();
        if (trace && type!=QEvent::KeyRelease)
            trace(QStringLiteral("qt=%1 vk=%2 scan=%3 target=%4 repeat=%5 handled=%6 phase=%7")
                .arg(QKeySequence(code).toString()).arg(key->nativeVirtualKey()).arg(key->nativeScanCode())
                .arg(receiver->metaObject()->className()).arg(key->isAutoRepeat()).arg(take)
                .arg(type==QEvent::KeyPress?"press":"override"));
        if (!take) return false;
        event->accept();
        if (type==QEvent::KeyPress && !key->isAutoRepeat()) snap->trigger();
        return true;
    }
    QPointer<QWidget> host;
    QPointer<QAction> snap;
};
