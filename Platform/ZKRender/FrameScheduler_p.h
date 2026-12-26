#pragma once

#include "RenderTrace_p.h"
#include <QPointer>
#include <QCoreApplication>
#include <QVariant>
#include <QElapsedTimer>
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
        // Set only by the isolated queue comparison process, before first request.
        const auto* app = QCoreApplication::instance();
        m_queued = app && app->property("_zkProbeQueuedDispatch").toBool();
        traceStage(0, m_queued ? "scheduler.queued" : "scheduler.timer");
        m_timer.setSingleShot(true);
        m_timer.setTimerType(Qt::PreciseTimer);
        connect(&m_timer, &QTimer::timeout, this, [this] { wake(); });
    }

    ~FrameScheduler() override
    {
        traceStage(0, "scheduler.destroy", m_sequence, int(m_pending.size()), armed());
        m_timer.stop();
    }

    void request(QObject* owner, std::function<void()> draw, bool active = false, unsigned id = 0)
    {
        if (!owner) return;
        for (const auto& entry : m_pending) {
            if (entry.owner == owner) {
                traceStage(id, "queue.coalesce", 0, int(m_pending.size()));
                return;
            }
        }
        // At most one priority insertion between FIFO turns, even during a drag.
        if (active && !m_pending.empty() && !m_priorityUsed) {
            m_pending.push_front({owner, std::move(draw), id});
            m_priorityUsed = true;
        } else {
            m_pending.push_back({owner, std::move(draw), id});
        }
        traceStage(id, "queue.add", 0, int(m_pending.size()), active);
        arm();
    }

private:
    struct Entry
    {
        QPointer<QObject> owner;
        std::function<void()> draw;
        unsigned id;
    };

    bool armed() const { return m_posted || m_timer.isActive(); }

    void arm()
    {
        const auto count = int(m_pending.size());
        if (m_dispatching || !count || armed()) {
            traceStage(0, m_dispatching ? "arm.dispatching" : (!count ? "arm.empty" : "arm.pending"),
                       m_sequence, count, armed());
            return;
        }
        ++m_sequence;
        const int delay = m_queued ? 0 : (count == 1 ? 16 : 4);
        traceStage(0, m_queued ? "queued.post" : "timer.start", m_sequence, count, delay);
        m_elapsed.start();
        if (m_queued) {
            m_posted = QMetaObject::invokeMethod(this, [this] { wake(); }, Qt::QueuedConnection);
        } else {
            m_timer.start(delay);
        }
        traceStage(0, armed() ? "arm.ready" : "arm.failed", m_sequence, count, m_timer.timerId());
    }

    void wake()
    {
        m_posted = false;
        traceStage(0, m_queued ? "queued.delivered" : "timer.timeout", m_sequence,
                   int(m_pending.size()), int(m_elapsed.elapsed()));
        dispatch();
    }

    void dispatch()
    {
        if (m_dispatching) return;
        m_dispatching = true;
        const bool priorityTurn = m_priorityUsed;
        while (!m_pending.empty()) {
            auto entry = std::move(m_pending.front());
            m_pending.pop_front();
            if (!entry.owner) {
                traceStage(entry.id, "dispatch.discard", 0, int(m_pending.size()));
                continue;
            }
            traceStage(entry.id, "dispatch.begin", 0, int(m_pending.size()));
            entry.draw();
            traceStage(entry.id, "dispatch.end", 0, int(m_pending.size()));
            break;
        }
        if (!priorityTurn || m_pending.empty()) m_priorityUsed = false;
        m_dispatching = false;
        arm();
        traceStage(0, "dispatch.return", 0, int(m_pending.size()), armed());
    }

    bool m_queued = false;
    bool m_posted = false;
    quint64 m_sequence = 0;
    QElapsedTimer m_elapsed;
    QTimer m_timer;
    std::deque<Entry> m_pending;
    bool m_dispatching = false;
    bool m_priorityUsed = false;
};
}
