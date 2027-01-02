#pragma once
#include "CadProperties_p.h"
#include "ZKDocument.h"
#include <QFileInfo>

namespace CadProperties {
inline bool editable(const ZKApp::ZKDocument& doc,const Object& o)
{
    const QFileInfo file(doc.filePath());
    return o.visible && !doc.scene().hidden.contains(o.layer) &&
           (!file.exists() || file.isWritable()) && doc.canModifyObject(o.id);
}
inline bool apply(ZKApp::ZKDocument& doc,const Object& before,const QString& key,const QString& text,QString& error)
{
    const auto& scene=doc.scene();
    auto it=scene.objects.constFind(before.id);
    if (it==scene.objects.cend() || !(*it==before) || !editable(doc,before)) {
        error=QObject::tr("对象已变化、隐藏或受保护，请重新选择。");
        return false;
    }
    auto next=change(before,key,text);
    if (!next || !scene.canUpdate(*next)) {
        error=QObject::tr("参数无效。请检查 XYZ、正尺寸或非零且小于一周的扫掠角。");
        return false;
    }
    if (*next==before) return true;
    ZKApp::ProjectEdit edit;
    edit.update(*next);
    return doc.commit(edit,&error);
}
}
