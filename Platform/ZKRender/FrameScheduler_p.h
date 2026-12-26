#pragma once

#include <QPointer>
#include <QTimer>
#include <deque>
#include <functional>
#include <utility>

namespace ZKRender
{
// GUI thread only. One pending entry per viewport; one frame per event-loop turn.
class FrameScheduler final : public QObject
{
public:
    explicit FrameScheduler(QObject* parent = nullptr) : QObject(parent)
    {
        m_timer.setSingleShot(true);
        m_timer.setTimerType(Qt::PreciseTimer);
        connect(&m_timer, &QTimer::timeout, this, [this] { dispatch(); });
    }

    void request(QObject* owner, std::function<void()> draw, bool active = false)
    {
        if (!owner) return;
        for (const auto& entry : m_pending) {
            if (entry.owner == owner) return;
        }
        // At most one priority insertion between FIFO turns, even during a drag.
        if (active && !m_pending.empty() && !m_priorityUsed) {
            m_pending.push_front({owner, std::move(draw)});
            m_priorityUsed = true;
        } else {
            m_pending.push_back({owner, std::move(draw)});
        }
        arm();
    }

private:
    struct Entry
    {
        QPointer<QObject> owner;
        std::function<void()> draw;
    };

    void arm()
    {
        if (!m_dispatching && !m_pending.empty() && !m_timer.isActive())
            m_timer.start(m_pending.size() == 1 ? 16 : 4);
    }

    void dispatch()
    {
        if (m_dispatching) return;
        m_dispatching = true;
        const bool priorityTurn = m_priorityUsed;
        while (!m_pending.empty()) {
            auto entry = std::move(m_pending.front());
            m_pending.pop_front();
            if (!entry.owner) continue;
            entry.draw();
            break;
        }
        if (!priorityTurn || m_pending.empty()) m_priorityUsed = false;
        m_dispatching = false;
        arm();
    }

    QTimer m_timer;
    std::deque<Entry> m_pending;
    bool m_dispatching = false;
    bool m_priorityUsed = false;
};
}
