#include "ProjectDocumentService.h"
#include "ProjectStore_p.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <cmath>

namespace ZKApp
{
namespace
{
const QString schema = QStringLiteral("zkplatform.project");
const QStringList kinds{"point","polyline","mesh","box","cylinder"};
const QStringList layers{"terrain","buildings","equipment","analysis","helpers"};

QJsonArray xyz(ProjectPoint p) { return {p.x,p.y,p.z}; }

bool point(const QJsonValue& value, ProjectPoint& p)
{
    auto a = value.toArray();
    if (a.size()!=3 || !a[0].isDouble() || !a[1].isDouble() || !a[2].isDouble()) return false;
    p = {a[0].toDouble(),a[1].toDouble(),a[2].toDouble()};
    return true;
}

QJsonObject encode(const ZKDocument& doc)
{
    const auto& scene = doc.scene();
    QJsonArray hidden, objects;
    for (int i=0; i<layers.size(); ++i)
        if (scene.hidden.contains(ProjectLayer(i))) hidden.append(layers[i]);
    for (const auto& o : scene.objects) {
        QJsonArray vertices, indices;
        for (auto p : o.vertices) vertices.append(xyz(p));
        for (auto i : o.indices) indices.append(double(i));
        objects.append(QJsonObject{
            {"id",o.id},{"name",o.name},{"type",o.type},{"parent",o.parentId},
            {"geometry",kinds[int(o.geometry)]},{"layer",layers[int(o.layer)]},
            {"vertices",vertices},{"indices",indices},{"size",xyz(o.size)},{"radius",o.radius},
            {"color",o.color},{"visible",o.visible},{"attributes",o.attributes}});
    }
    return {{"schema",schema},{"version",1},{"id",doc.projectId()},{"name",doc.name()},
            {"crs",scene.crs},{"unit","m"},{"origin",xyz(scene.origin)},
            {"hiddenLayers",hidden},{"objects",objects},{"pluginData",scene.pluginData}};
}

bool decode(const QJsonObject& root, ProjectScene& scene)
{
    if (QUuid(root["id"].toString()).isNull() || !root["name"].isString() ||
        root["unit"].toString()!="m" || !point(root["origin"],scene.origin) ||
        !root["objects"].isArray() || !root["hiddenLayers"].isArray()) return false;
    if (root.contains("pluginData") && !root["pluginData"].isObject()) return false;
    scene.pluginData = root["pluginData"].toObject();
    scene.crs = root["crs"].toString();
    for (const auto& v : root["hiddenLayers"].toArray()) {
        const auto layer = layers.indexOf(v.toString());
        if (layer<0) return false;
        scene.hidden.insert(ProjectLayer(layer));
    }
    for (const auto& value : root["objects"].toArray()) {
        const auto j = value.toObject();
        ProjectObject o;
        o.id = j["id"].toString();
        if (scene.objects.contains(o.id) || !j["name"].isString() || !j["parent"].isString() ||
            !j["vertices"].isArray() || !j["indices"].isArray() || !j["visible"].isBool() ||
            !j["attributes"].isObject() || !point(j["size"],o.size)) return false;
        o.name = j["name"].toString();
        o.parentId = j["parent"].toString();
        o.type = j["type"].toString();
        o.geometry = GeometryKind(kinds.indexOf(j["geometry"].toString()));
        o.layer = ProjectLayer(layers.indexOf(j["layer"].toString()));
        o.radius = j["radius"].toDouble();
        o.visible = j["visible"].toBool();
        o.color = j["color"].toString();
        o.attributes = j["attributes"].toObject();
        for (const auto& vertex : j["vertices"].toArray()) {
            ProjectPoint p;
            if (!point(vertex,p)) return false;
            o.vertices.append(p);
        }
        for (const auto& index : j["indices"].toArray()) {
            const double i = index.toDouble(-1);
            if (i<0 || i>=o.vertices.size() || std::floor(i)!=i) return false;
            o.indices.append(quint32(i));
        }
        scene.objects.insert(o.id,o);
    }
    return true;
}
}

bool ProjectDocumentService::saveProject(const QString& path, QString* error)
{
    return saveProjectAs(path,ProjectFormat::Automatic,error);
}

bool ProjectDocumentService::saveProjectAs(const QString& path, ProjectFormat format, QString* error)
{
    if (error) error->clear();
    m_stored = 0;
    auto* doc = currentProject();
    if (!doc || path.isEmpty()) {
        if (error) *error = QStringLiteral("请选择工程和保存路径");
        return false;
    }
    const auto absolute = QFileInfo(path).absoluteFilePath();
    const bool same = !doc->filePath().isEmpty() && QFileInfo(absolute)==QFileInfo(doc->filePath());
    const bool indexed = format==ProjectFormat::IndexedV2 ||
        (format==ProjectFormat::Automatic && (!doc->m_storageRevision.isEmpty() ||
                                             (!same && doc->scene().objects.size()>=10000)));
    const bool incremental = indexed && same && !doc->m_storageRevision.isEmpty();
    if (!incremental && (QFileInfo::exists(absolute+"-journal") || QFileInfo::exists(absolute+"-wal") ||
                         QFileInfo::exists(absolute+"-shm"))) {
        if (error) *error = QStringLiteral("目标文件存在数据库日志，请先关闭并恢复该工程或另存为新文件");
        return false;
    }
    // Document edits already validated geometry and hierarchy before publication.
    if (!incremental && !doc->scene().valid(error)) return false;
    if (indexed) {
        QString revision;
        if (!ProjectStore::write(absolute,*doc,incremental ? doc->m_storageRevision : QString{},
                                 doc->m_storageChanges,revision,error)) return false;
        m_stored = incremental ? doc->m_storageChanges.size() : doc->scene().objects.size();
        doc->m_filePath = absolute;
        doc->m_storageRevision = revision;
        doc->m_storageChanges.clear();
        doc->setDirty(false);
        return true;
    }
    const auto data = QJsonDocument(encode(*doc)).toJson(QJsonDocument::Compact);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data)!=data.size() || !file.commit()) {
        if (error) *error = file.errorString();
        return false;
    }
    doc->m_filePath = absolute;
    doc->m_storageRevision.clear();
    doc->m_storageChanges.clear();
    m_stored = doc->scene().objects.size();
    doc->setDirty(false);
    return true;
}

bool ProjectDocumentService::openProject(const QString& path, QString* error)
{
    if (error) error->clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    if (file.peek(16)==QByteArray("SQLite format 3",16)) {
        file.close();
        ProjectPage page;
        if (!ProjectStore::read(path,page,0,error) || !page.scene.valid(error)) return false;
        replaceDocument(page.name,page.projectId,QFileInfo(path).absoluteFilePath(),page.scene,page.revision);
        return true;
    }
    QJsonParseError parse;
    const auto root = QJsonDocument::fromJson(file.readAll(),&parse).object();
    if (file.error()!=QFile::NoError || parse.error!=QJsonParseError::NoError ||
        root["schema"].toString()!=schema || root["version"].toInt()!=1) {
        if (error) *error = QStringLiteral("工程文件损坏或版本不受支持");
        return false;
    }
    ProjectScene scene;
    if (!decode(root,scene)) {
        if (error) *error = QStringLiteral("工程字段、对象 ID 或索引无效");
        return false;
    }
    if (!scene.valid(error)) return false;
    replaceDocument(root["name"].toString(),root["id"].toString(),QFileInfo(path).absoluteFilePath(),scene);
    return true;
}
}
