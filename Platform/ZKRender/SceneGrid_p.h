#pragma once
#include "SceneModel.h"
#include <cmath>
#include <tuple>

namespace ZKRender
{
// One owner per object. Long lines and meshes stay intact, even across cell boundaries.
struct SceneGrid
{
    using Key = std::tuple<SceneLayer,double,double>;
    struct Cell {
        QSet<QString> ids;
        quint64 version = 0;
    };
    QMap<Key,Cell> cells;
    QHash<QString,Key> locations;
    QSet<QString> curves;
    double step = 1.0;
    // Complement representation only while the object universe is unchanged.
    QString changedSelectionId;
    bool denseSelection=false;
    QSet<QString> excluded;

    void reset(const SceneModel::Objects& objects, quint64 version)
    {
        cells.clear();
        curves.clear();
        locations.clear();
        if (objects.isEmpty()) return;
        auto lo = objects.first().vertices.front(), hi = lo;
        for (const auto& o : objects) {
            auto p = o.vertices.front();
            lo.setX(qMin(lo.x(),p.x())); lo.setY(qMin(lo.y(),p.y()));
            hi.setX(qMax(hi.x(),p.x())); hi.setY(qMax(hi.y(),p.y()));
        }
        const double extent = qMax(double(hi.x())-lo.x(),double(hi.y())-lo.y());
        step = extent>0 ? qMax(0.001,extent/16) : 1.0;
        for (const auto& o : objects) put(o,version);
    }

    void erase(const QString& id, quint64 version)
    {
        curves.remove(id);
        auto loc = locations.find(id);
        if (loc==locations.end()) return;
        auto cell = cells.find(loc.value());
        locations.erase(loc);
        cell->ids.remove(id);
        if (cell->ids.isEmpty()) cells.erase(cell);
        else cell->version = version;
    }

    void put(const SceneObject& o, quint64 version)
    {
        erase(o.id,version);
        if (o.primitive==Primitive::Polyline && o.attributes.contains("_zkCurve")) curves.insert(o.id);
        const auto p = o.vertices.front();
        const Key key{o.layer,std::floor(p.x()/step),std::floor(p.y()/step)};
        locations.insert(o.id,key);
        auto& cell = cells[key];
        cell.ids.insert(o.id);
        cell.version = version;
    }
};
}
