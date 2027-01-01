#pragma once
#include <QEvent>
#include <QGuiApplication>
#include <QLineEdit>
#include <QWindow>

// A QWidget can still be the remembered focus widget of the host while
// the embedded rendering QWindow is the native keyboard destination.
namespace CadInput {
inline void focusEntry(QLineEdit* field,Qt::FocusReason reason)
{
    auto* top=field->window()->windowHandle();
    if (top && QGuiApplication::focusWindow()!=top) top->requestActivate();
    field->setFocus(reason);
}
class EntryFocus final : public QObject {
public:
    explicit EntryFocus(QLineEdit* field):QObject(field) { field->installEventFilter(this); }
private:
    bool eventFilter(QObject* obj,QEvent* event) override {
        if (event->type()==QEvent::MouseButtonPress)
            focusEntry(static_cast<QLineEdit*>(obj),Qt::MouseFocusReason);
        return false;
    }
};
}
