#pragma once
#include <QPointF>
#include "CadSnapCache_p.h"
#include <QPointer>
#include <QTimer>
#include <QElapsedTimer>
#include <QJsonObject>

class RenderViewWidget;
class CadSnapMarker;
class ZKMainWindow;
class QWindow;

class CadSnapController final : public QObject
{
public:
    explicit CadSnapController(ZKMainWindow*);
    ~CadSnapController() override;
    void attach(RenderViewWidget*);
    void clear();
    void invalidate();
private:
    bool eventFilter(QObject*,QEvent*) override;
    void configure();
    void refresh();
    bool active() const;
    ZKMainWindow* host;
    CadSnapCache cache;
    QHash<QObject*,QPointer<RenderViewWidget>> views;
    QPointer<RenderViewWidget> view;
    QPointer<QWindow> input;
    QPointer<CadSnapMarker> marker;
    QTimer queued,guard;
    QElapsedTimer start;
    QPointF pos;
    QJsonObject state;
    unsigned kinds=15;
    int radius=10;
};
