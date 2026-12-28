#pragma once
#include <QJsonObject>
#include <QList>
#include <QPointF>
#include <Qt>

// Navigation operations are independent of the engineering undo stack.
namespace ZKRender {
class ViewHistory {
    QList<QJsonObject> states;
    int index=-1;
public:
    void record(const QJsonObject& state)
    {
        if (state.isEmpty() || (index>=0 && states.at(index)==state)) return;
        states.resize(index+1);
        states.append(state);
        if (states.size()>64) states.removeFirst();
        index=int(states.size())-1;
    }
    bool canStep(int delta) const
    {
        return (delta==1 || delta==-1) && index+delta>=0 && index+delta<states.size();
    }
    QJsonObject step(int delta)
    {
        if (!canStep(delta)) return {};
        index+=delta;
        return states.at(index);
    }
};

enum class MouseGesture { Native, Select, Orbit, Pan };
inline MouseGesture gesture(int style,Qt::MouseButtons buttons,Qt::KeyboardModifiers modifiers)
{
    if (!style || buttons.testFlag(Qt::RightButton)) return MouseGesture::Native;
    if (buttons.testFlag(Qt::MiddleButton)) {
        const bool orbit=style==1 ? modifiers.testFlag(Qt::ShiftModifier) : buttons.testFlag(Qt::LeftButton);
        return orbit ? MouseGesture::Orbit : MouseGesture::Pan;
    }
    return buttons.testFlag(Qt::LeftButton) ? MouseGesture::Select : MouseGesture::Native;
}
}
