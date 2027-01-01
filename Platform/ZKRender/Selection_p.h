#pragma once
#include "SceneGrid_p.h"
#include <QThread>

namespace ZKRender
{
enum class SelectionOp { Replace, Add, Toggle, Remove };

inline SelectionOp selectionOp(Qt::KeyboardModifiers mods)
{
    if (mods.testFlag(Qt::ControlModifier))
        return mods.testFlag(Qt::ShiftModifier) ? SelectionOp::Remove : SelectionOp::Toggle;
    return mods.testFlag(Qt::ShiftModifier) ? SelectionOp::Add : SelectionOp::Replace;
}

// Preserve survivor order and primary ID. A duplicate hit toggles only once.
// Explicit SDK lists retain caller order. Spatial queries supply ordered hits.
inline bool applySelection(SceneModel& scene, const QStringList& hits, SelectionOp op)
{
    if (QThread::currentThread()!=scene.thread()) return false;
    if (op==SelectionOp::Replace) return scene.setSelection(hits);
    if (hits.size()==1 && scene.grid().denseSelection && scene.visible(hits.front())) {
        const bool add=op==SelectionOp::Add ||
            (op==SelectionOp::Toggle && scene.grid().excluded.contains(hits.front()));
        return scene.adjustDenseSelection(hits.front(),add);
    }
    const auto& old = scene.selectedIds();
    const QSet<QString> previous(old.begin(),old.end());
    QSet<QString> changed;
    QStringList added;
    for (const auto& id : hits) {
        if (changed.contains(id)) continue;
        changed.insert(id);
        if (op!=SelectionOp::Remove && !previous.contains(id)) added.append(id);
    }
    QStringList next = old;
    if (op!=SelectionOp::Add)
        next.removeIf([&](const QString& id){ return changed.contains(id); });
    next.append(added);
    return scene.setSelection(next);
}

inline bool selectHit(SceneModel& scene, const QString& id, Qt::KeyboardModifiers mods)
{
    return applySelection(scene,id.isEmpty() ? QStringList{} : QStringList{id},selectionOp(mods));
}
}
