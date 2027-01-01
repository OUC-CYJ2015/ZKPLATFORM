#pragma once
#include "Selection_p.h"
#include <QMouseEvent>
#include <QCollator>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QTimer>
#include <algorithm>
#include <utility>

namespace ZKGuiSelection
{
// Sort only object siblings. The persistent ID provides a stable tie break.
class ObjectItem final : public QTreeWidgetItem
{
public:
    explicit ObjectItem(QTreeWidgetItem* parent) : QTreeWidgetItem(parent) {}
    bool operator<(const QTreeWidgetItem& other) const override
    {
        static const auto collator=[] {
            QCollator c(QLocale(QLocale::English,QLocale::UnitedStates));
            c.setNumericMode(true);
            c.setCaseSensitivity(Qt::CaseInsensitive);
            return c;
        }();
        const int cmp=collator.compare(text(0),other.text(0));
        return cmp ? cmp<0 : data(0,Qt::UserRole+1).toString()<other.data(0,Qt::UserRole+1).toString();
    }
};

// Record the actual press, including synthetic input and modifier changes
// between press and release. Let Qt retain focus and checkbox handling.
class TreeInput final : public QObject
{
public:
    Qt::KeyboardModifiers modifiers{};
    explicit TreeInput(QTreeWidget* tree) : QObject(tree)
    {
        tree->viewport()->installEventFilter(this);
        tree->installEventFilter(this);
    }
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type()==QEvent::KeyPress) modifiers=Qt::NoModifier;
        if (event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseButtonDblClick)
            modifiers=static_cast<QMouseEvent*>(event)->modifiers();
        return false;
    }
};

inline void mirror(QTreeWidget& tree, const QHash<QString,QTreeWidgetItem*>& items,
                   const QStringList& ids, const ZKRender::SceneModel* scene=nullptr,
                   QTreeWidgetItem* group=nullptr)
{
    const QSignalBlocker block(&tree);
    const auto primary=ids.value(0);
    const auto previous=tree.property("zkPrimaryId").toString();
    if (previous!=primary) {
        if (auto* old=items.value(previous)) old->setData(0,Qt::FontRole,QVariant{});
        tree.setProperty("zkPrimaryId",primary);
    }
    if (auto* current=items.value(primary)) {
        auto font=tree.font();
        font.setBold(true);
        current->setFont(0,font);
    }
    auto* target=items.value(primary);
    if (target || (!previous.isEmpty() && tree.currentItem()==items.value(previous)))
        tree.setCurrentItem(target,0,QItemSelectionModel::NoUpdate);
    auto* selection=tree.selectionModel();
    const auto last=tree.property("zkMirrorRevision");
    tree.setProperty("zkMirrorRevision",QVariant{});
    auto finish=[&](const char* mode) {
        tree.setProperty("zkMirrorMode",QString::fromLatin1(mode));
        if (scene) tree.setProperty("zkMirrorRevision",qulonglong(scene->revision()));
    };
    if (scene && last.isValid() && tree.property("zkMirrorBound").toBool()) {
        if (last.toULongLong()==scene->revision()) return finish("unchanged");
        const auto& grid=scene->grid();
        if (last.toULongLong()+1==scene->revision() && grid.denseSelection &&
            !grid.changedSelectionId.isEmpty()) {
            if (auto* row=items.value(grid.changedSelectionId); row && !row->isDisabled()) {
                selection->select(tree.indexFromItem(row),grid.excluded.contains(grid.changedSelectionId)
                    ? QItemSelectionModel::Deselect : QItemSelectionModel::Select);
                return finish("delta");
            }
        }
    }
    // Native tree input and coalesced revisions can invalidate the delta.
    // In dense mode each layer is selected except for known holes.
    if (!group && target && target->parent()) group=target->parent()->parent();
    if (scene && group && scene->grid().denseSelection && items.size()==scene->objects().size()) {
        QHash<QTreeWidgetItem*,QVector<int>> holes;
        for (const auto& id:scene->grid().excluded) {
            auto* row=items.value(id);
            if (row && row->parent() && row->parent()->parent()==group)
                holes[row->parent()].append(tree.indexFromItem(row).row());
        }
        QItemSelection all;
        qsizetype count=0;
        for (int i=0;i<group->childCount();++i) {
            auto* layer=group->child(i);
            const int n=layer->childCount();
            auto& gaps=holes[layer];
            std::sort(gaps.begin(),gaps.end());
            gaps.append(n);
            int start=0;
            const auto parent=tree.indexFromItem(layer);
            for (int end:std::as_const(gaps)) {
                if (start<end) {
                    all.select(tree.model()->index(start,0,parent),tree.model()->index(end-1,0,parent));
                    count+=end-start;
                }
                start=end+1;
            }
        }
        if (count==ids.size()) {
            selection->select(all,QItemSelectionModel::ClearAndSelect);
            return finish(scene->grid().excluded.isEmpty() ? "layers" : "complement");
        }
    }
    // Model order defines the primary; visual row order defines contiguous
    // ranges. Numeric object names and lexical IDs often have different orders.
    QHash<QTreeWidgetItem*,QVector<int>> rows;
    for (const auto& id:ids) {
        auto* item=items.value(id);
        if (!item || item->isDisabled()) continue;
        const auto index=tree.indexFromItem(item);
        if (index.isValid()) rows[item->parent()].append(index.row());
    }
    QItemSelection ranges;
    for (auto it=rows.begin();it!=rows.end();++it) {
        auto& indices=it.value();
        std::sort(indices.begin(),indices.end());
        const auto parent=it.key() ? tree.indexFromItem(it.key()) : QModelIndex{};
        for (qsizetype i=0;i<indices.size();) {
            const int first=indices[i];
            while (++i<indices.size() && indices[i]==indices[i-1]+1) {}
            ranges.select(tree.model()->index(first,0,parent),tree.model()->index(indices[i-1],0,parent));
        }
    }
    selection->select(ranges,QItemSelectionModel::ClearAndSelect);
    finish("ranges");
}

inline void bind(QTreeWidget* tree, ZKRender::SceneModel* model,
                 const QHash<QString,QTreeWidgetItem*>& items, int role)
{
    tree->setProperty("zkMirrorBound",true);
    auto invalidate=[tree] { tree->setProperty("zkMirrorRevision",QVariant{}); };
    QObject::connect(tree->selectionModel(),&QItemSelectionModel::selectionChanged,tree,invalidate);
    auto* rows=tree->model();
    QObject::connect(rows,&QAbstractItemModel::modelReset,tree,invalidate);
    QObject::connect(rows,&QAbstractItemModel::rowsRemoved,tree,invalidate);
    QObject::connect(rows,&QAbstractItemModel::rowsInserted,tree,invalidate);
    QObject::connect(rows,&QAbstractItemModel::layoutChanged,tree,invalidate);
    auto* input = new ZKGuiSelection::TreeInput(tree);
    // Qt may change highlight without itemClicked (right click, keyboard,
    // blank area). Reconcile after native handling, using the latest scene.
    auto* reconcile=new QTimer(tree);
    reconcile->setSingleShot(true);
    QObject::connect(tree,&QTreeWidget::itemSelectionChanged,reconcile,[reconcile] { reconcile->start(0); });
    QObject::connect(reconcile,&QTimer::timeout,model,[tree,model,&items,role] {
        if (model->selectedIds().isEmpty()) {
            bool object=false;
            for (auto* row:tree->selectedItems())
                if (!row->data(0,role).toString().isEmpty()) { object=true; break; }
            if (!object) return;
        }
        mirror(*tree,items,model->selectedIds(),model);
    });
    auto choose = [tree,model,&items,role,reconcile](QTreeWidgetItem* item, Qt::KeyboardModifiers mods) {
        reconcile->stop();
        const auto id = item->data(0,role).toString();
        if (id.isEmpty() && model->selectedIds().isEmpty()) return;
        if (!id.isEmpty() && model->visible(id)) ZKRender::selectHit(*model,id,mods);
        // Also restore selection after a no-op click, which emits no scene change.
        ZKGuiSelection::mirror(*tree,items,model->selectedIds(),model);
    };
    QObject::connect(tree,&QTreeWidget::itemClicked,model,[choose,input](QTreeWidgetItem* item,int) {
        choose(item,input->modifiers);
    });
    QObject::connect(tree,&QTreeWidget::itemActivated,model,[choose,model,input,role](QTreeWidgetItem* item,int) {
        // Activation can follow a mouse click. Never toggle the same hit twice.
        if (input->modifiers==Qt::NoModifier && !model->selectedIds().contains(item->data(0,role).toString()))
            choose(item,Qt::NoModifier);
    });
}
}
