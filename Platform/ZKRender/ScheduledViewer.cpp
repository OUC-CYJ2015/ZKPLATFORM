#include "ScheduledViewer_p.h"
#include <QElapsedTimer>
#include "FrameScheduler_p.h"
#include <vsg/app/CommandGraph.h>
#include <vsg/app/Presentation.h>
#include <vsg/app/RecordAndSubmitTask.h>
#include <vsg/core/Exception.h>
#include <QCoreApplication>
#include <QDebug>
#include <QThread>
#include "ZKRender.h"
#include <vsg/ui/WindowEvent.h>
#include <atomic>
#include <cmath>
#include <climits>

namespace ZKRender
{
namespace
{
std::atomic<unsigned> nextViewId{1};
}

void dumpRenderTrace()
{
    RenderTrace::instance().dump();
}

ScheduledViewer::ScheduledViewer() : m_id(nextViewId.fetch_add(1)) {}

void ScheduledViewer::deferResize()
{
    m_resize.request();
    request();
}

void ScheduledViewer::attach(QWindow* window)
{
    m_window = window;
    if (qEnvironmentVariableIntValue("ZK_RENDER_TRACE"))
        std::fprintf(stderr, "view=%u target=%p\n", m_id, static_cast<void*>(window));
    deferResize();
}

void ScheduledViewer::request()
{
    if (QThread::currentThread() != timer.thread()) {
        QMetaObject::invokeMethod(&timer, [this] { request(); }, Qt::QueuedConnection);
        return;
    }
    if (m_requests < INT_MAX) ++m_requests;
    if (!m_window || m_failed) {
        traceStage(m_id, !m_window ? "request.noWindow" : "request.failed",
                   m_completed + 1, m_requests, m_skipped);
        return;
    }
    static QPointer<FrameScheduler> scheduler;
    if (!scheduler) scheduler = new FrameScheduler(QCoreApplication::instance());
    // Viewer::timer is a QObject lifetime token only. No per-view timer is started.
    traceStage(m_id, "request.activeCheck", m_completed + 1, m_requests, m_skipped);
    scheduler->request(&timer, [this] {
        vsg::ref_ptr<ScheduledViewer> keepAlive(this);
        draw();
    }, m_window->isActive(), m_id);
}

void ScheduledViewer::trace(const char* stage) const
{
    traceStage(m_id, stage, m_completed + 1);
}

bool ScheduledViewer::applyResize()
{
    auto adapter = windows().front();
    const auto scale = m_window->devicePixelRatio();
    const auto pixel = [scale](int n) { return static_cast<int>(std::round(n * scale)); };
    const QSize target(pixel(m_window->width()), pixel(m_window->height()));
    const auto extent = adapter->extent2D();
    const auto action = m_resize.take(target, QSize(int(extent.width), int(extent.height)));
    if (action == PendingResize::Action::Defer) return false;
    if (action == PendingResize::Action::None) return true;

    // Preserve vsgQt's ConfigureWindowEvent, but emit just the final geometry.
    adapter->bufferedEvents.push_back(vsg::ConfigureWindowEvent::create(
        adapter.get(), vsg::clock::now(), pixel(m_window->x()), pixel(m_window->y()),
        target.width(), target.height()));
    if (action == PendingResize::Action::Notify) {
        if (adapter->getSwapchain()) {
            trace("resize.sameExtent");
            return true;
        }
        // Create the first swapchain on an exposed window, outside acquisition.
        trace("swapchain.create.begin");
        adapter->getOrCreateSwapchain();
        trace("swapchain.create.end");
        request();
        return false;
    }
    traceStage(m_id, "swapchain.resize.begin", m_completed + 1, target.width(), target.height());
    adapter->resize();
    const auto actual = adapter->extent2D();
    traceStage(m_id, "swapchain.resize.end", m_completed + 1, int(actual.width), int(actual.height));
    // Never submit in the same dispatch as a rebuild. A nested resize
    // notification during the driver call is retained for the next turn.
    request();
    return false;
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
        trace("acquire.invalidate");
        m_resize.request(true);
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
    traceStage(m_id, "draw.check", m_completed + 1, m_requests, m_skipped);
    // Keep the original short-circuit order. Count only precondition skips.
    const auto skip = [this](const char* reason) {
        if (m_skipped < INT_MAX) ++m_skipped;
        traceStage(m_id, reason, m_completed + 1, m_requests, m_skipped);
    };
    if (m_failed) return skip("draw.skip.failed");
    if (!m_window) return skip("draw.skip.noWindow");
    if (!m_window->isExposed()) return skip("draw.skip.notExposed");
    if (!m_window->isVisible()) return skip("draw.skip.hidden");
    if (m_window->windowState() == Qt::WindowMinimized) return skip("draw.skip.minimized");
    if (m_window->width() <= 0) return skip("draw.skip.width");
    if (m_window->height() <= 0) return skip("draw.skip.height");
    if (windows().size() != 1) return skip("draw.skip.windowCount");
    if (!windows().front()->visible()) return skip("draw.skip.adapterHidden");

    try {
        trace("fence");
        for (auto& task : recordAndSubmitTasks) {
            auto fence = task->fence();
            if (!fence || !fence->hasDependencies()) continue;
            const auto result = fence->status();
            if (result == VK_NOT_READY) return retry(result);
            if (result != VK_SUCCESS) throw vsg::Exception{"fence", result};
        }

        if (!applyResize()) return;
        trace("advance");
        if (!advanceToNextFrame()) return;
        trace("events");
        handleEvents();
        trace("update");
        update();

        // Same single-threaded path as VSG 1.1.11, checking submit results
        // before presenting. A failed submission cannot signal its semaphore.
        trace("submit");
        QElapsedTimer stage;
        stage.start();
        for (auto& task : recordAndSubmitTasks) {
            for (auto& graph : task->commandGraphs) graph->reset();
            const auto result = task->submit(_frameStamp);
            if (result != VK_SUCCESS) throw vsg::Exception{"submit", result};
            // VSG also returns success when recording produced no commands.
            // Presenting in that case would wait on an unsignalled semaphore.
            if (!task->fence() || task->fence()->dependentCommandBuffers().empty())
                throw vsg::Exception{"empty submission", VK_ERROR_UNKNOWN};
        }

        const double submitted=stage.nsecsElapsed()/1.e6;
        trace("present");
        stage.start();
        for (auto& presentation : presentations) {
            const auto result = presentation->present();
            if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
                trace("present.invalidate");
                m_resize.request(true);
                return retry(result);
            }
            if (result != VK_SUCCESS) throw vsg::Exception{"present", result};
        }
        submitMs=submitted;
        presentMs=stage.nsecsElapsed()/1.e6;
        trace("complete");
        ++m_completed;
        if (afterFrame) afterFrame();
        m_retries = 0;
    } catch (const vsg::Exception& error) {
        m_failed = true;
        qWarning() << "ZKRender: frame failed" << this << error.message.c_str() << error.result;
    }
}
}
