#pragma once

#include <vsgQt/Viewer.h>
#include <QPointer>
#include <QWindow>

namespace ZKRender
{
class ScheduledViewer final : public vsg::Inherit<vsgQt::Viewer, ScheduledViewer>
{
public:
    void attach(QWindow* window);
    void request() override;
    bool acquireNextFrame() override;
    quint64 completedFrames() const { return m_completed; }

private:
    void draw();
    void trace(const char* stage) const;
    void retry(VkResult result);
    QPointer<QWindow> m_window;
    quint64 m_completed = 0;
    unsigned m_retries = 0;
    bool m_failed = false;
};
}
