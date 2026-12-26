#pragma once

#include <QSize>
#include <utility>

namespace ZKRender
{
// Sample the final native pixel size on dispatch. An OUT_OF_DATE signal
// must survive ordinary resize notifications, even for an unchanged extent.
class PendingResize
{
public:
    enum class Action { None, Defer, Notify, Rebuild };

    void request(bool force = false)
    {
        m_pending = true;
        m_force = m_force || force;
    }

    Action take(QSize nativeSize, QSize currentSize)
    {
        if (!m_pending) return Action::None;
        if (nativeSize.isEmpty()) return Action::Defer;
        m_pending = false;
        const bool force = std::exchange(m_force, false);
        return force || nativeSize != currentSize ? Action::Rebuild : Action::Notify;
    }

private:
    bool m_pending = false;
    bool m_force = false;
};
}
