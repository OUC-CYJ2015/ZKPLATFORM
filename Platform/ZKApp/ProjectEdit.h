#pragma once
#include "ProjectScene.h"
#include <variant>

namespace ZKApp
{
// A detached command list. Dropping an unsubmitted edit has no side effects.
class ProjectEdit
{
    friend class ZKDocument;
    struct Write { ProjectObject object; bool insert; };
    struct Remove { QString id; };
    struct Layer { ProjectLayer layer; bool visible; };
    struct PluginData { QString owner; QJsonObject entry; };
    QVector<std::variant<Write,Remove,Layer,PluginData>> operations;
public:
    void add(const ProjectObject& object) { operations.append(Write{object,true}); }
    void update(const ProjectObject& object) { operations.append(Write{object,false}); }
    void removeSubtree(const QString& id) { operations.append(Remove{id}); }
    void setLayerVisible(ProjectLayer layer, bool visible) { operations.append(Layer{layer,visible}); }
    // Empty envelope explicitly removes one namespace.
    void setPluginData(const QString& owner, const QJsonObject& entry)
    { operations.append(PluginData{owner,entry}); }
    void append(const ProjectEdit& part) { operations += part.operations; }
};
}
