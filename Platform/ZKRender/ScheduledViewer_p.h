#pragma once

#include "PendingResize_p.h"
#include <vsgQt/Viewer.h>
#include <QPointer>
#include <QWindow>
#include <functional>

namespace ZKRender
{
class ScheduledViewer final : public vsg::Inherit<vsgQt::Viewer, ScheduledViewer>
{
public:
    ScheduledViewer();
    unsigned viewId() const { return m_id; }
    std::function<void()> afterFrame;
    double submitMs=0, presentMs=0;
    void deferResize();
    void attach(QWindow* window);
    void request() override;
    bool acquireNextFrame() override;
    quint64 completedFrames() const { return m_completed; }

private:
    bool applyResize();
    void draw();
    void trace(const char* stage) const;
    void retry(VkResult result);
    const unsigned m_id;
    PendingResize m_resize;
    QPointer<QWindow> m_window;
    quint64 m_completed = 0;
    int m_requests = 0;
    int m_skipped = 0;
    unsigned m_retries = 0;
    bool m_failed = false;
};
}
