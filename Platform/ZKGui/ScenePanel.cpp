#include "ZKMainWindow.h"
#include "SceneModel.h"
#include <QAction>
#include <QMenu>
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

QVector<SceneObject> examples()
{
    SceneObject box, cylinder, point, line, mesh;
    box.id = "demo.building";
    box.name = QObject::tr("建筑体块");
    box.layer = SceneLayer::Buildings;
    box.primitive = Primitive::Box;
    box.vertices = {{0,0,0}};
    box.size = {2,1.8f,1.6f};
    box.attributes.insert(QObject::tr("用途"), QObject::tr("场景示例"));
    cylinder.id = "demo.tank";
    cylinder.name = QObject::tr("圆柱设备");
    cylinder.primitive = Primitive::Cylinder;
    cylinder.vertices = {{2,0,0}};
    cylinder.radius = .55f;
    cylinder.size.setZ(1.6f);
    cylinder.color = QColor("#ef7040");
    point.id = "demo.point";
    point.name = QObject::tr("测点");
    point.layer = SceneLayer::Helpers;
    point.vertices = {{-2,0,.4f}};
    point.radius = .32f;
    point.color = QColor("#e24d91");
    line.id = "demo.cable";
    line.name = QObject::tr("电缆路径");
    line.primitive = Primitive::Polyline;
    line.vertices = {{-2,0,0},{-2,-1.6f,0},{2,-1.6f,0},{2,0,0}};
    line.radius = .06f;
    line.color = QColor("#76e5dc");
    mesh.id = "demo.ground";
    mesh.name = QObject::tr("场地三角网");
    mesh.primitive = Primitive::TriangleMesh;
    mesh.layer = SceneLayer::Terrain;
    mesh.vertices = {{-3,-2,-.81f},{3,-2,-.81f},{3,2,-.81f},{-3,2,-.81f}};
    mesh.indices = {0,1,2,0,2,3};
    mesh.color = QColor("#54996b");
    return {box,cylinder,point,line,mesh};
}
}

void ZKMainWindow::setupScenePanel()
{
    auto* model = m_renderViewService->scene();
    connect(m_sceneExample, &QAction::triggered, this, [this, model] {
        if (currentRenderViewport() && model->objects().isEmpty()) model->insertBatch(examples());
    });
    // Defer removal until the tree has finished processing its input event.
    connect(model, &SceneModel::changed, this, [this] {
        if (m_sceneRefreshPending) return;
        m_sceneRefreshPending = true;
        QTimer::singleShot(0, this, [this] {
            m_sceneRefreshPending = false;
            if (!m_isShuttingDown) syncScenePanel();
        });
    });
    auto choose = [model](QTreeWidgetItem* item, int) {
        const auto id = item->data(0, ObjectRole).toString();
        if (!id.isEmpty()) model->select(id);
    };
    connect(m_documentTree, &QTreeWidget::itemClicked, this, choose);
    connect(m_documentTree, &QTreeWidget::itemActivated, this, choose);
    connect(m_documentTree, &QTreeWidget::itemChanged, this, [model](QTreeWidgetItem* item, int) {
        const bool checked = item->checkState(0) == Qt::Checked;
        const auto layer = item->data(0, LayerRole);
        if (layer.isValid()) model->setLayerVisible(static_cast<SceneLayer>(layer.toInt()), checked);
        const auto id = item->data(0, ObjectRole).toString();
        if (!model->objects().contains(id)) return;
        auto object = model->objects().value(id);
        if (object.visible == checked) return;
        object.visible = checked;
        model->update(object);
    });
    m_documentTree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_documentTree, &QTreeWidget::customContextMenuRequested, this, [this, model](QPoint pos) {
        auto* item = m_documentTree->itemAt(pos);
        if (!item) return;
        const auto id = item->data(0, ObjectRole).toString();
        if (!model->objects().contains(id)) return;
        auto* menu = new QMenu(m_documentTree);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->addAction(tr("删除场景对象"), model, [model,id] { model->remove(id); });
        menu->popup(m_documentTree->viewport()->mapToGlobal(pos));
    });
}

void ZKMainWindow::syncScenePanel()
{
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
    QHash<QString,QTreeWidgetItem*> items;
    for (int i = 0; i < group->childCount(); ++i) {
        auto* layer = group->child(i);
        layers.insert(layer->data(0, LayerRole).toInt(), layer);
        for (int j = 0; j < layer->childCount(); ++j) {
            auto* item = layer->child(j);
            items.insert(item->data(0, ObjectRole).toString(), item);
        }
    }
    QTreeWidgetItem* selected = nullptr;
    for (const auto& o : model->objects()) {
        auto*& layer = layers[int(o.layer)];
        if (!layer) {
            layer = new QTreeWidgetItem(group, QStringList{layerName(o.layer)});
            layer->setData(0, LayerRole, int(o.layer));
            layer->setExpanded(true);
        }
        const bool enabled = model->layerVisible(o.layer);
        layer->setCheckState(0, enabled ? Qt::Checked : Qt::Unchecked);
        auto* item = items.take(o.id);
        if (item && item->parent() != layer) {
            item->parent()->removeChild(item);
            layer->addChild(item);
        }
        if (!item) item = new QTreeWidgetItem(layer);
        item->setText(0, o.name.isEmpty() ? o.id : o.name);
        item->setData(0, ObjectRole, o.id);
        item->setCheckState(0, o.visible ? Qt::Checked : Qt::Unchecked);
        item->setDisabled(!enabled);
        if (o.id == model->selectedId()) selected = item;
    }
    qDeleteAll(items);
    for (auto* layer : layers) if (!layer->childCount()) delete layer;
    if (selected) {
        group->setExpanded(true);
        selected->parent()->setExpanded(true);
        m_documentTree->setCurrentItem(selected);
    } else if (auto* sub = currentViewport()) highlightActiveViewportInDocumentTree(sub);
    showSceneProperties();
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
    row(tr("对象名称"), it->name);
    row(tr("对象ID"), it->id);
    row(tr("图层"), layerName(it->layer));
    row(tr("顶点数"), QString::number(it->vertices.size()));
    for (auto a = it->attributes.cbegin(); a != it->attributes.cend(); ++a)
        row(a.key(), a->toString());
}
