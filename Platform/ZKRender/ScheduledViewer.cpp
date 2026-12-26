#include "ScheduledViewer_p.h"
#include "FrameScheduler_p.h"
#include <vsg/app/CommandGraph.h>
#include <vsg/app/Presentation.h>
#include <vsg/app/RecordAndSubmitTask.h>
#include <vsg/core/Exception.h>
#include <QCoreApplication>
#include <QDebug>
#include <QThread>
#include <QElapsedTimer>

namespace ZKRender
{
void ScheduledViewer::attach(QWindow* window)
{
    m_window = window;
    request();
}

void ScheduledViewer::request()
{
    if (QThread::currentThread() != timer.thread()) {
        QMetaObject::invokeMethod(&timer, [this] { request(); }, Qt::QueuedConnection);
        return;
    }
    if (!m_window || m_failed) return;
    static QPointer<FrameScheduler> scheduler;
    if (!scheduler) scheduler = new FrameScheduler(QCoreApplication::instance());
    // Viewer::timer is a QObject lifetime token only. No per-view timer is started.
    scheduler->request(&timer, [this] {
        vsg::ref_ptr<ScheduledViewer> keepAlive(this);
        draw();
    }, m_window->isActive());
}

void ScheduledViewer::trace(const char* stage) const
{
    static const bool enabled = qEnvironmentVariableIntValue("ZK_RENDER_TRACE") != 0;
    if (!enabled) return;
    static const QElapsedTimer clock = [] { QElapsedTimer t; t.start(); return t; }();
    qInfo() << "ZKRender" << clock.elapsed() << "ms" << this << "frame" << m_completed + 1 << stage;
}

void ScheduledViewer::retry(VkResult result)
{
    // Yield to Qt and other ready windows, never spin inside a single frame.
    if (++m_retries <= 60) request();
    else if (m_retries == 61)
        qWarning() << "ZKRender: retry budget exhausted" << this << result;
}

bool ScheduledViewer::acquireNextFrame()
{
    // This pipeline owns exactly one window. VSG's default acquisition has an
    // infinite timeout and retries stale swapchains in a synchronous loop.
    auto window = windows().front();
    trace("acquire");
    const VkResult result = window->acquireNextImage(1000000ULL); // 1 ms
    if (result == VK_SUCCESS) return true;

    // advanceToNextFrame polled the Qt input queue before attempting acquisition.
    window->bufferedEvents.splice(window->bufferedEvents.begin(), getEvents());
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        trace("resize");
        window->resize();
        retry(result);
    } else if (result == VK_TIMEOUT || result == VK_NOT_READY) {
        retry(result);
    } else {
        m_failed = true;
        qWarning() << "ZKRender: acquisition failed" << this << result;
    }
    return false;
}

void ScheduledViewer::draw()
{
    if (m_failed || !m_window || !m_window->isExposed() || !m_window->isVisible() ||
        m_window->windowState() == Qt::WindowMinimized || m_window->width() <= 0 ||
        m_window->height() <= 0 || windows().size() != 1 || !windows().front()->visible()) return;

    try {
        trace("fence");
        for (auto& task : recordAndSubmitTasks) {
            auto fence = task->fence();
            if (!fence || !fence->hasDependencies()) continue;
            const auto result = fence->status();
            if (result == VK_NOT_READY) return retry(result);
            if (result != VK_SUCCESS) throw vsg::Exception{"fence", result};
        }

        trace("advance");
        if (!advanceToNextFrame()) return;
        trace("events");
        handleEvents();
        trace("update");
        update();

        // Same single-threaded path as VSG 1.1.11, checking submit results
        // before presenting. A failed submission cannot signal its semaphore.
        trace("submit");
        for (auto& task : recordAndSubmitTasks) {
            for (auto& graph : task->commandGraphs) graph->reset();
            const auto result = task->submit(_frameStamp);
            if (result != VK_SUCCESS) throw vsg::Exception{"submit", result};
            // VSG also returns success when recording produced no commands.
            // Presenting in that case would wait on an unsignalled semaphore.
            if (!task->fence() || task->fence()->dependentCommandBuffers().empty())
                throw vsg::Exception{"empty submission", VK_ERROR_UNKNOWN};
        }

        trace("present");
        for (auto& presentation : presentations) {
            const auto result = presentation->present();
            if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
                trace("resize after present");
                windows().front()->resize();
                return retry(result);
            }
            if (result != VK_SUCCESS) throw vsg::Exception{"present", result};
        }
        trace("complete");
        ++m_completed;
        m_retries = 0;
    } catch (const vsg::Exception& error) {
        m_failed = true;
        qWarning() << "ZKRender: frame failed" << this << error.message.c_str() << error.result;
    }
}
}
