#pragma once
#include "CadCommand_p.h"
#include "CadPreview_p.h"
#include <QPointF>
#include "CadSnapCache_p.h"
#include <QPointer>
#include <QTimer>
#include <QElapsedTimer>
#include <QJsonObject>

class QWidget;
class RenderViewWidget;
class CadSnapMarker;
class ZKMainWindow;
class QLineEdit;
class QLabel;
class QMenu;
class QAction;
class QWindow;

class CadSnapController final : public QObject
{
public:
    explicit CadSnapController(ZKMainWindow*);
    ~CadSnapController() override;
    void attach(RenderViewWidget*);
    void clear();
    void invalidate();
    void cancelCommand();
    void syncControls();
    void previewPathEdit();
    void viewportActivated(QWidget* widget);
private:
    bool eventFilter(QObject*,QEvent*) override;
    void configure();
    void refresh();
    bool active() const;
    bool commandEvent(RenderViewWidget*,QEvent*);
    void updateCommand(QPointF,bool,std::optional<ZKCad::SnapCandidate> hit={});
    std::optional<ZKCad::SnapCandidate> hitAt(RenderViewWidget*,QPointF);
    CadInput::Path command;
    void finishPath();
    void acceptPoint(const CadInput::Point& point);
    void submitCoordinates();
    QLineEdit* entry=nullptr;
    QLabel* readout=nullptr;
    QMenu* menu=nullptr;
    QAction* currentAction=nullptr;
    QAction* repeat=nullptr;
    void back();
    void showPosition(const CadInput::Point& point);
    void drawPath(std::optional<QPointF> cursor,const CadInput::Point* candidate=nullptr);
    QPointer<CadPreview> preview;
    QPointer<RenderViewWidget> owner;
    QTimer cameraWatch;
    QPoint lastGlobal;
    QPoint pointer;
    bool checkLeave=false;
    void hoverAt(RenderViewWidget*,QPointF);
    QJsonObject previewState;
    bool pressed=false;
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
    unsigned kinds=63;
    int radius=10;
};
