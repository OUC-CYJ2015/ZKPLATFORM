#pragma once
#include "ProjectSnapIndex_p.h"
#include <QObject>
#include <QThreadPool>
#include <functional>

// One worker and at most one newer pending snapshot. Qt value types share
// immutable scene data until the document changes. Never access a QObject
// belonging to the document or a viewport on the worker.
class CadSnapCache final : public QObject
{
public:
    ~CadSnapCache() override { worker.waitForDone(); }
    std::function<void()> published;
    quint64 revision() const { return generation; }
    int builds() const { return started; }
    const ZKCad::SnapIndex* current() const { return index.get(); }

    void invalidate()
    {
        ++generation;
        index.reset();
        queued.reset();
        failed=false;
    }
    void request(const ZKApp::ProjectScene& scene)
    {
        if (index || failed || (running && active==generation)) return;
        if (running) {
            if (!queued) queued=std::make_unique<ZKApp::ProjectScene>(scene);
            return;
        }
        running=true;
        active=generation;
        ++started;
        worker.start([this,scene,version=generation] {
            std::shared_ptr<ZKCad::SnapIndex> next;
            try {
                next=std::make_shared<ZKCad::SnapIndex>();
                if (!ProjectSnap::build(scene,version,*next)) next.reset();
            } catch (...) {
                next.reset();
            }
            QMetaObject::invokeMethod(this,[this,next,version] {
                running=false;
                if (generation==version) {
                    index=next;
                    failed=!index;
                    if (published) published();
                } else if (queued) {
                    auto latest=std::move(queued);
                    request(*latest);
                }
            },Qt::QueuedConnection);
        });
    }
private:
    QThreadPool worker;
    quint64 generation=1,active=0;
    int started=0;
    bool running=false,failed=false;
    std::unique_ptr<ZKApp::ProjectScene> queued;
    std::shared_ptr<ZKCad::SnapIndex> index;
};
