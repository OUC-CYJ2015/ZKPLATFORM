#pragma once
#include "Selection_p.h"
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QTreeWidget>

namespace ZKGuiSelection
{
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
                   const QStringList& ids)
{
    const QSignalBlocker block(&tree);
    QItemSelection ranges;
    for (const auto& id : ids) {
        auto* item = items.value(id);
        if (!item || item->isDisabled()) continue;
        const auto index = tree.indexFromItem(item);
        if (!ranges.isEmpty() && ranges.last().parent()==index.parent() &&
            ranges.last().bottom()+1==index.row())
            ranges.last()=QItemSelectionRange(ranges.last().topLeft(),index);
        else ranges.select(index,index);
    }
    tree.selectionModel()->select(ranges,QItemSelectionModel::ClearAndSelect);
    if (auto* primary = items.value(ids.value(0)))
        tree.setCurrentItem(primary,0,QItemSelectionModel::NoUpdate);
}

inline void bind(QTreeWidget* tree, ZKRender::SceneModel* model,
                 const QHash<QString,QTreeWidgetItem*>& items, int role)
{
    auto* input = new ZKGuiSelection::TreeInput(tree);
    auto choose = [tree,model,&items,role](QTreeWidgetItem* item, Qt::KeyboardModifiers mods) {
        const auto id = item->data(0,role).toString();
        if (id.isEmpty() && model->selectedIds().isEmpty()) return;
        if (!id.isEmpty() && model->visible(id)) ZKRender::selectHit(*model,id,mods);
        // Also restore selection after a no-op click, which emits no scene change.
        ZKGuiSelection::mirror(*tree,items,model->selectedIds());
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
