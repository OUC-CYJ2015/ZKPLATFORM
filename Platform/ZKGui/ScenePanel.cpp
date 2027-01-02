#include "ZKMainWindow.h"
#include "CadPropertyEdit_p.h"
#include <QInputDialog>
#include "CadSnapController_p.h"
#include "SceneSelection_p.h"
#include "ProjectSceneAdapter_p.h"
#include "ProjectDocumentService.h"
#include <QAction>
#include <QElapsedTimer>
#include <QDebug>
#include <QMenu>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTimer>
#include <QTreeWidget>

namespace
{
using namespace ZKRender;
constexpr int ObjectRole = Qt::UserRole + 1;
constexpr int LayerRole = Qt::UserRole + 2;
constexpr int SceneRole = Qt::UserRole + 3;

QString layerName(SceneLayer layer)
{
    switch (layer) {
    case SceneLayer::Terrain: return QObject::tr("地形");
    case SceneLayer::Buildings: return QObject::tr("建筑");
    case SceneLayer::Equipment: return QObject::tr("设备");
    case SceneLayer::Analysis: return QObject::tr("分析");
    default: return QObject::tr("辅助");
    }
}

QVector<ZKApp::ProjectObject> examples()
{
    ZKApp::ProjectObject box, cylinder, point, line, mesh;
    box.id = "demo.building";
    box.name = QObject::tr("建筑体块");
    box.layer = ZKApp::ProjectLayer::Buildings;
    box.geometry = ZKApp::GeometryKind::Box;
    box.vertices = {{0,0,0}};
    box.size = {2,1.8f,1.6f};
    box.attributes.insert(QObject::tr("用途"), QObject::tr("场景示例"));
    cylinder.id = "demo.tank";
    cylinder.name = QObject::tr("圆柱设备");
    cylinder.geometry = ZKApp::GeometryKind::Cylinder;
    cylinder.vertices = {{2,0,0}};
    cylinder.radius = .55f;
    cylinder.size.z = 1.6;
    cylinder.color = QStringLiteral("#ef7040");
    point.id = "demo.point";
    point.name = QObject::tr("测点");
    point.layer = ZKApp::ProjectLayer::Helpers;
    point.vertices = {{-2,0,.4f}};
    point.radius = .32f;
    point.color = QStringLiteral("#e24d91");
    line.id = "demo.cable";
    line.name = QObject::tr("电缆路径");
    line.geometry = ZKApp::GeometryKind::Polyline;
    line.vertices = {{-2,0,0},{-2,-1.6f,0},{2,-1.6f,0},{2,0,0}};
    line.radius = .06f;
    line.color = QStringLiteral("#76e5dc");
    mesh.id = "demo.ground";
    mesh.name = QObject::tr("场地三角网");
    mesh.geometry = ZKApp::GeometryKind::TriangleMesh;
    mesh.layer = ZKApp::ProjectLayer::Terrain;
    mesh.vertices = {{-3,-2,-.81f},{3,-2,-.81f},{3,2,-.81f},{-3,2,-.81f}};
    mesh.indices = {0,1,2,0,2,3};
    mesh.color = QStringLiteral("#54996b");
    return {box,cylinder,point,line,mesh};
}
}

void ZKMainWindow::setupScenePanel()
{
    auto* model = m_renderViewService->scene();
    connect(m_documentPropertyTable,&QTableWidget::cellDoubleClicked,this,[this,model](int r,int column) {
        auto* cell=m_documentPropertyTable->item(r,column);
        if (!cell || column!=1 || r<8) return;
        const auto key=cell->data(Qt::UserRole).toString();
        const auto id=cell->data(ObjectRole).toString();
        QPointer<ZKApp::ZKDocument> doc=m_projectDocuments->currentProject();
        if (!doc || key.isEmpty() || id!=model->selectedId() || model->selectedIds().size()!=1) return;
        const auto before=doc->scene().objects.value(id);
        if (!CadProperties::editable(*doc,before)) {
            setStatusText(tr("工程或对象为只读，或图层已隐藏"));
            return;
        }
        auto* dialog=new QInputDialog(this);
        dialog->setObjectName("zk.cad.propertyEdit");
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(tr("修改图元属性"));
        dialog->setLabelText(m_documentPropertyTable->item(r,0)->text()+
            (cell->text().contains(',')?tr("（X,Y,Z，单位 m）"):QString()));
        dialog->setTextValue(cell->text());
        dialog->setOkButtonText(tr("确定"));
        dialog->setCancelButtonText(tr("取消"));
        dialog->setMinimumWidth(360);
        connect(dialog,&QInputDialog::textValueSelected,this,[this,model,doc,before,key](const QString& text) {
            if (!doc || doc!=m_projectDocuments->currentProject() || model->selectedId()!=before.id ||
                model->selectedIds().size()!=1) {
                setStatusText(tr("工程或选择已变化，修改已取消"));
                return;
            }
            QString error;
            if (!CadProperties::apply(*doc,before,key,text,error)) {
                setStatusText(error);
                QMessageBox::warning(this,tr("未修改图元"),error);
                return;
            }
            setStatusText(tr("已确认属性 · %1").arg(before.name));
        });
        dialog->open();
    });
    connect(m_projectDocuments, &ZKApp::DocumentManager::documentCreated, this, [this,model](ZKApp::ZKDocument* doc) {
        connect(doc,&ZKApp::ZKDocument::sceneChanged,this,[this,doc,model] {
            if (m_snap) m_snap->invalidate();
            const auto& change = doc->lastChange();
            m_fullTreeSync |= change.reset || change.layersChanged;
            m_dirtyItems.unite(change.added);
            m_dirtyItems.unite(change.modified);
            m_dirtyItems.unite(change.removed);
            if (!ProjectSceneAdapter::present(doc->scene(),*model,&change)) setStatusText(tr("工程场景显示失败"));
        });
        if (!doc->scene().objects.isEmpty() || !doc->scene().hidden.isEmpty())
            ProjectSceneAdapter::present(doc->scene(),*model);
    });
    connect(m_sceneExample, &QAction::triggered, this, [this, model] {
        auto* doc = m_projectDocuments->currentProject();
        if (!doc || !currentRenderViewport() || !model->objects().isEmpty()) return;
        ZKApp::ProjectEdit edit;
        for (auto o : examples()) {
            for (auto& p : o.vertices) p = doc->scene().world(p);
            edit.add(o);
            edit.setLayerVisible(o.layer,true);
        }
        doc->commit(edit);
    });
    // Defer removal until the tree has finished processing its input event.
    connect(model, &SceneModel::changed, this, [this] {
        if (m_sceneRefreshPending) return;
        m_sceneRefreshPending = true;
        QElapsedTimer queued;
        queued.start();
        QTimer::singleShot(0, this, [this,queued] {
            m_sceneRefreshPending = false;
            if (!m_isShuttingDown) {
                if (qEnvironmentVariableIntValue("ZK_SELECTION_PROFILE")==1)
                    m_documentTree->setProperty("zkQueueNs",queued.nsecsElapsed());
                syncScenePanel();
            }
        });
    });
    ZKGuiSelection::bind(m_documentTree,model,m_sceneItems,ObjectRole);
    connect(m_documentTree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int) {
        auto* doc = m_projectDocuments->currentProject();
        if (!doc) return;
        const bool checked = item->checkState(0) == Qt::Checked;
        const auto layer = item->data(0, LayerRole);
        const auto id = item->data(0, ObjectRole).toString();
        const auto& next = doc->scene();
        if (layer.isValid()) {
            for (int i=0; i<=int(ZKApp::ProjectLayer::Helpers); ++i) {
                auto l = ZKApp::ProjectLayer(i);
                if (int(ProjectSceneAdapter::layer(l)) != layer.toInt()) continue;
                if (next.hidden.contains(l) != checked) return;
                ZKApp::ProjectEdit edit;
                edit.setLayerVisible(l,checked);
                doc->commit(edit);
                return;
            }
        } else if (next.objects.contains(id) && next.objects.value(id).visible != checked) {
            auto object = next.objects.value(id);
            object.visible = checked;
            doc->updateObject(object);
        }
    });
    m_documentTree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_documentTree, &QTreeWidget::customContextMenuRequested, this, [this, model](QPoint pos) {
        auto* item = m_documentTree->itemAt(pos);
        if (!item) return;
        const auto id = item->data(0, ObjectRole).toString();
        if (!model->objects().contains(id)) return;
        auto* menu = new QMenu(m_documentTree);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        auto* doc = m_projectDocuments->currentProject();
        if (doc) menu->addAction(tr("删除对象及子对象"), doc, [this,doc,id] {
            ZKApp::ProjectEdit edit;
            edit.removeSubtree(id);
            QString error;
            if (!doc->commit(edit,&error)) {
                if (error.isEmpty()) error=tr("当前工程不允许删除该对象。");
                const auto message=tr("无法删除对象 %1。%2").arg(id,error);
                setStatusText(message);
                auto* warning=new QMessageBox(QMessageBox::Warning,tr("删除未完成"),QString(),
                                              QMessageBox::Ok,this);
                warning->setObjectName("zk.scene.deleteDenied");
                warning->setTextFormat(Qt::PlainText);
                warning->setText(message);
                warning->setAttribute(Qt::WA_DeleteOnClose);
                warning->open();
            }
        });
        menu->popup(m_documentTree->viewport()->mapToGlobal(pos));
    });
}

void ZKMainWindow::syncScenePanel()
{
    QElapsedTimer timing;
    timing.start();
    auto* root = m_documentTree->topLevelItem(0);
    if (!root) return;
    QTreeWidgetItem* group = nullptr;
    for (int i = 0; i < root->childCount(); ++i)
        if (root->child(i)->data(0, SceneRole).toBool()) group = root->child(i);
    if (!group) return;
    auto* model = m_renderViewService->scene();
    m_sceneExample->setEnabled(currentRenderViewport() && model->objects().isEmpty());
    const QSignalBlocker block(m_documentTree);
    QHash<int,QTreeWidgetItem*> layers;
    for (int i = 0; i < group->childCount(); ++i) {
        auto* layer = group->child(i);
        layers.insert(layer->data(0,LayerRole).toInt(),layer);
    }
    if (m_fullTreeSync) {
        for (const auto& o : model->objects()) m_dirtyItems.insert(o.id);
        for (auto it=m_sceneItems.cbegin(); it!=m_sceneItems.cend(); ++it) m_dirtyItems.insert(it.key());
        m_fullTreeSync = false;
    }
    QSet<QTreeWidgetItem*> sortLayers;
    for (const auto& id : std::as_const(m_dirtyItems)) {
        auto it = model->objects().constFind(id);
        if (it == model->objects().cend()) {
            delete m_sceneItems.take(id);
            continue;
        }
        const auto& o = *it;
        auto*& layer = layers[int(o.layer)];
        if (!layer) {
            layer = new QTreeWidgetItem(group, QStringList{layerName(o.layer)});
            layer->setData(0, LayerRole, int(o.layer));
            layer->setExpanded(true);
        }
        const bool enabled = model->layerVisible(o.layer);
        layer->setCheckState(0, enabled ? Qt::Checked : Qt::Unchecked);
        auto*& item = m_sceneItems[o.id];
        if (item && item->parent() != layer) {
            item->parent()->removeChild(item);
            layer->addChild(item);
            sortLayers.insert(layer);
        }
        if (!item) item = new ZKGuiSelection::ObjectItem(layer);
        const auto name=o.name.isEmpty() ? o.id : o.name;
        if (item->text(0)!=name) {
            item->setText(0,name);
            sortLayers.insert(layer);
        }
        item->setData(0, ObjectRole, o.id);
        item->setCheckState(0, o.visible ? Qt::Checked : Qt::Unchecked);
        item->setDisabled(!enabled);
    }
    for (auto* layer : std::as_const(sortLayers)) layer->sortChildren(0,Qt::AscendingOrder);
    m_dirtyItems.clear();
    auto* selected = m_sceneItems.value(model->selectedId());
    for (auto* layer : layers) if (!layer->childCount()) delete layer;
    const auto rowsNs=timing.nsecsElapsed();
    ZKGuiSelection::mirror(*m_documentTree,m_sceneItems,model->selectedIds(),model,group);
    const auto selectionNs=timing.nsecsElapsed();
    if (selected) {
        group->setExpanded(true);
        selected->parent()->setExpanded(true);
        m_documentTree->scrollToItem(selected);
    } else if (auto* sub = currentViewport()) highlightActiveViewportInDocumentTree(sub);
    const auto treeNs=timing.nsecsElapsed();
    showSceneProperties();
    if (qEnvironmentVariableIntValue("ZK_SELECTION_PROFILE")==1) {
        const double props=(timing.nsecsElapsed()-treeNs)/1.e6;
        const auto mode=m_documentTree->property("zkMirrorMode").toString();
        const double queued=m_documentTree->property("zkQueueNs").toLongLong()/1.e6;
        m_documentTree->setProperty("zkQueueNs",QVariant{});
        m_documentTree->setProperty("zkPanelMetrics",QVariantMap{
            {"queueMs",queued},{"rowsMs",rowsNs/1.e6},{"mirrorMs",(treeNs-rowsNs)/1.e6},
            {"selectionMs",(selectionNs-rowsNs)/1.e6},{"scrollMs",(treeNs-selectionNs)/1.e6},
            {"treeMs",treeNs/1.e6},{"propertiesMs",props}});
        m_documentTree->setProperty("zkPanelRevision",qulonglong(model->revision()));
        qInfo("selection-ui revision=%llu count=%lld mode=%s queueMs=%.3f rowsMs=%.3f mirrorMs=%.3f treeMs=%.3f propertiesMs=%.3f",
              static_cast<unsigned long long>(model->revision()),
              static_cast<long long>(model->selectedIds().size()),qPrintable(mode),queued,
              rowsNs/1.e6,(treeNs-rowsNs)/1.e6,treeNs/1.e6,props);
    }
}

void ZKMainWindow::showSceneProperties()
{
    if (m_documentPropertyTable->rowCount() < 3) return;
    m_documentPropertyTable->setRowCount(3);
    auto* model = m_renderViewService->scene();
    auto it = model->objects().constFind(model->selectedId());
    if (it == model->objects().cend()) return;
    auto row = [this](const QString& key, const QString& value) {
        const auto n = m_documentPropertyTable->rowCount();
        m_documentPropertyTable->insertRow(n);
        m_documentPropertyTable->setItem(n, 0, new QTableWidgetItem(key));
        m_documentPropertyTable->setItem(n, 1, new QTableWidgetItem(value));
    };
    row(model->selectedIds().size()>1 ? tr("主选对象") : tr("对象名称"), it->name);
    row(tr("对象ID"), it->id);
    row(tr("图层"), layerName(it->layer));
    auto* doc=m_projectDocuments->currentProject();
    const auto object=doc?doc->scene().objects.value(it->id):ZKApp::ProjectObject{};
    const auto fields=CadProperties::describe(object);
    if (fields.isEmpty()) row(tr("定义点数"),QString::number(it->vertices.size()));
    else row(tr("图元类型"),object.type);
    row(tr("已选数量"), QString::number(model->selectedIds().size()));
    if (!fields.isEmpty()) {
        const bool enabled=model->selectedIds().size()==1 && CadProperties::editable(*doc,object);
        row(tr("参数编辑"),enabled?tr("双击值修改"):tr("只读"));
        for (const auto& field:fields) {
            row(field.label,field.value);
            auto* cell=m_documentPropertyTable->item(m_documentPropertyTable->rowCount()-1,1);
            cell->setToolTip(field.value);
            if (enabled && !field.key.isEmpty()) {
                cell->setData(Qt::UserRole,field.key);
                cell->setData(ObjectRole,it->id);
                auto font=cell->font();
                font.setUnderline(true);
                cell->setFont(font);
            }
        }
    }
    for (auto a = it->attributes.cbegin(); a != it->attributes.cend(); ++a)
        if (a.key()!="_zkCurve" && a.key()!="cad") row(a.key(), a->toString());
}
