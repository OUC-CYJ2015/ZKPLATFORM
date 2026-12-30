#include "ProjectStore_p.h"
#include <QCryptographicHash>
#include <QDataStream>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <climits>
#include <cmath>

namespace ZKApp
{
namespace
{
bool fail(QString* error, const QString& reason)
{
    if (!error) return false;
    QString message;
    if (reason.contains("readonly",Qt::CaseInsensitive) || reason.contains("read-only",Qt::CaseInsensitive))
        message = QStringLiteral("工程或所在目录为只读，请检查写入权限或另存为新文件。");
    else if (reason.contains("malformed",Qt::CaseInsensitive) || reason.contains("not a database",Qt::CaseInsensitive))
        message = QStringLiteral("工程文件损坏，请使用备份恢复。");
    else if (reason.contains("locked",Qt::CaseInsensitive) || reason.contains("busy",Qt::CaseInsensitive))
        message = QStringLiteral("工程正被其他进程占用，请稍后重试。");
    else if (reason.contains("full",Qt::CaseInsensitive))
        message = QStringLiteral("磁盘空间不足，请释放空间或另存为。");
    else if (reason.isEmpty() || reason.front().unicode()<128)
        message = QStringLiteral("工程读写失败，请检查文件及目录权限、磁盘空间和文件完整性。");
    *error = message.isEmpty() ? reason : message + QStringLiteral("\n技术详情：") + reason;
    return false;
}

QString token() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

// Fresh connection per operation. SQL queries must die before the connection.
struct Store
{
    QString key = token();
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE",key);
    ~Store()
    {
        db.close(); // SQLite rolls back any incomplete transaction
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(key);
    }
    bool open(const QString& path, bool write, QString* error)
    {
        if (!db.isValid()) return fail(error,QStringLiteral("缺少 Qt SQLite 驱动 QSQLITE"));
        db.setDatabaseName(path);
        QString options = QStringLiteral("QSQLITE_BUSY_TIMEOUT=3000");
        // A hot rollback journal needs write access for SQLite recovery.
        if (!write && !QFileInfo::exists(path+"-journal")) options += ";QSQLITE_OPEN_READONLY";
        db.setConnectOptions(options);
        if (!db.open()) return fail(error,db.lastError().text());
        QSqlQuery q(db);
        if (!q.exec("PRAGMA trusted_schema=OFF") || !q.exec("PRAGMA cache_size=-8192") ||
            (write && !q.exec("PRAGMA synchronous=FULL")) ||
            !q.exec(write ? "BEGIN IMMEDIATE" : "BEGIN")) return fail(error,q.lastError().text());
        return true;
    }
};

QByteArray digest(const QByteArray& bytes)
{
    return QCryptographicHash::hash(bytes,QCryptographicHash::Sha256);
}

QByteArray encodeObject(const ProjectObject& o)
{
    if (o.vertices.size()>UINT32_MAX || o.indices.size()>UINT32_MAX) return {};
    QByteArray bytes;
    QDataStream out(&bytes,QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_6_0);
    out.setByteOrder(QDataStream::LittleEndian);
    auto put = [&](const QByteArray& value) {
        if (value.size()>INT_MAX) { out.setStatus(QDataStream::WriteFailed); return; }
        out << quint32(value.size());
        out.writeRawData(value.constData(),int(value.size()));
    };
    auto xyz = [&](ProjectPoint p) { out << p.x << p.y << p.z; };
    put(o.id.toUtf8());
    put(o.name.toUtf8());
    put(o.type.toUtf8());
    put(o.parentId.toUtf8());
    put(o.color.toUtf8());
    out << quint8(o.geometry) << quint8(o.layer) << quint8(o.visible) << o.radius;
    xyz(o.size);
    out << quint32(o.vertices.size());
    for (auto p : o.vertices) xyz(p);
    out << quint32(o.indices.size());
    for (auto i : o.indices) out << i;
    put(o.attributes.isEmpty() ? QByteArray{} : QJsonDocument(o.attributes).toJson(QJsonDocument::Compact));
    return out.status()==QDataStream::Ok ? bytes : QByteArray{};
}

bool decodeObject(const QByteArray& bytes, ProjectObject& o)
{
    QDataStream in(bytes);
    in.setVersion(QDataStream::Qt_6_0);
    in.setByteOrder(QDataStream::LittleEndian);
    auto take = [&]() {
        quint32 n = 0;
        in >> n;
        if (n>in.device()->bytesAvailable()) {
            in.setStatus(QDataStream::ReadCorruptData);
            return QByteArray{};
        }
        return in.device()->read(n);
    };
    o.id = QString::fromUtf8(take());
    o.name = QString::fromUtf8(take());
    o.type = QString::fromUtf8(take());
    o.parentId = QString::fromUtf8(take());
    o.color = QString::fromUtf8(take());
    quint8 geometry=0, layer=0, visible=0;
    in >> geometry >> layer >> visible >> o.radius >> o.size.x >> o.size.y >> o.size.z;
    if (visible>1 || geometry>quint8(GeometryKind::Cylinder) || layer>quint8(ProjectLayer::Helpers)) return false;
    o.geometry = GeometryKind(geometry);
    o.layer = ProjectLayer(layer);
    o.visible = visible;
    quint32 n = 0;
    in >> n;
    if (!n || n>in.device()->bytesAvailable()/24) return false;
    o.vertices.resize(n);
    for (auto& p : o.vertices) in >> p.x >> p.y >> p.z;
    in >> n;
    if (n>in.device()->bytesAvailable()/4) return false;
    o.indices.resize(n);
    for (auto& i : o.indices) in >> i;
    auto json = take();
    if (!json.isEmpty()) {
        const auto attributes = QJsonDocument::fromJson(json);
        if (!attributes.isObject()) return false;
        o.attributes = attributes.object();
    }
    return in.status()==QDataStream::Ok && in.atEnd();
}

QByteArray header(const ZKDocument& doc, const QString& revision)
{
    const auto& scene = doc.scene();
    const auto p = scene.origin;
    QJsonArray hidden;
    for (auto layer : scene.hidden) hidden.append(int(layer));
    return QJsonDocument(QJsonObject{{"schema","zkplatform.project"},{"version",2},{"unit","m"},
        {"id",doc.projectId()},{"name",doc.name()},{"revision",revision},{"count",qint64(scene.objects.size())},
        {"crs",scene.crs},{"origin",QJsonArray{p.x,p.y,p.z}},{"hidden",hidden},{"pluginData",scene.pluginData}}).toJson(QJsonDocument::Compact);
}

bool readHeader(const QSqlDatabase& db, ProjectPage& page)
{
    QSqlQuery q(db);
    if (!q.exec("SELECT data,checksum FROM project WHERE slot=1") || !q.next()) return false;
    const auto bytes = q.value(0).toByteArray();
    if (digest(bytes)!=q.value(1).toByteArray()) return false;
    const auto j = QJsonDocument::fromJson(bytes).object();
    const auto origin = j["origin"].toArray();
    if (j["schema"]!="zkplatform.project" || j["version"].toInt()!=2 || j["unit"]!="m" ||
        !j["name"].isString() || origin.size()!=3 || !j["hidden"].isArray()) return false;
    for (const auto& v : origin) if (!v.isDouble() || !std::isfinite(v.toDouble())) return false;
    page.projectId = j["id"].toString();
    page.revision = j["revision"].toString();
    page.name = j["name"].toString();
    page.total = j["count"].toInteger(-1);
    if (j.contains("pluginData") && !j["pluginData"].isObject()) return false;
    page.scene.pluginData = j["pluginData"].toObject();
    if (!ProjectScene::validPluginData(page.scene.pluginData)) return false;
    page.scene.crs = j["crs"].toString();
    page.scene.origin = {origin.at(0).toDouble(),origin.at(1).toDouble(),origin.at(2).toDouble()};
    for (const auto& v : j["hidden"].toArray()) {
        const int layer = v.toInt(-1);
        if (layer<0 || layer>int(ProjectLayer::Helpers)) return false;
        page.scene.hidden.insert(ProjectLayer(layer));
    }
    return page.total>=0 && !QUuid(page.projectId).isNull() && !QUuid(page.revision).isNull()
        && !page.scene.crs.trimmed().isEmpty();
}

bool commitStore(const QString& path, const ZKDocument& doc, const QString& previous,
                 const QSet<QString>& changes, const QString& revision, QString* error)
{
    Store store;
    if (!store.open(path,true,error)) return false;
    QSqlQuery q(store.db);
    if (previous.isEmpty()) {
        if (!q.exec("CREATE TABLE project(slot INTEGER PRIMARY KEY,data BLOB NOT NULL,checksum BLOB NOT NULL)") ||
            !q.exec("CREATE TABLE objects(id TEXT PRIMARY KEY,data BLOB NOT NULL,checksum BLOB NOT NULL) WITHOUT ROWID"))
            return fail(error,q.lastError().text());
    } else {
        ProjectPage current;
        if (!readHeader(store.db,current) || current.revision!=previous || current.projectId!=doc.projectId())
            return fail(error,QStringLiteral("工程已被其他程序修改或文件损坏，请另存为新文件"));
    }
    QSqlQuery put(store.db), remove(store.db);
    if (!put.prepare("INSERT OR REPLACE INTO objects VALUES(?,?,?)") ||
        !remove.prepare("DELETE FROM objects WHERE id=?"))
        return fail(error,put.lastError().text()+remove.lastError().text());
    auto writeOne = [&](const ProjectObject& o) {
        auto bytes = encodeObject(o);
        if (bytes.isEmpty()) return fail(error,QStringLiteral("工程对象编码失败"));
        put.bindValue(0,o.id);
        put.bindValue(1,bytes);
        put.bindValue(2,digest(bytes));
        return put.exec() || fail(error,put.lastError().text());
    };
    const auto& objects = doc.scene().objects;
    if (previous.isEmpty()) {
        for (const auto& o : objects) if (!writeOne(o)) return false;
    } else {
        for (const auto& id : changes) {
            auto it = objects.constFind(id);
            if (it==objects.cend()) {
                remove.bindValue(0,id);
                if (!remove.exec()) return fail(error,remove.lastError().text());
            } else if (!writeOne(*it)) return false;
        }
    }
    const auto bytes = header(doc,revision);
    if (!q.prepare("INSERT OR REPLACE INTO project VALUES(1,?,?)")) return fail(error,q.lastError().text());
    q.addBindValue(bytes);
    q.addBindValue(digest(bytes));
    if (!q.exec() || !q.exec("COMMIT")) return fail(error,q.lastError().text());
    return true;
}
}

bool ProjectStore::write(const QString& path, const ZKDocument& doc, const QString& previous,
                         const QSet<QString>& changes, QString& revision, QString* error)
{
    revision = token();
    if (!previous.isEmpty()) {
        if (!QFileInfo(path).isFile()) return fail(error,QStringLiteral("原工程不存在，请另存为"));
        return commitStore(path,doc,previous,changes,revision,error);
    }
    // Create a complete, closed database before atomically replacing the destination.
    QTemporaryDir temp(QFileInfo(path).absolutePath()+"/.zk-save-XXXXXX");
    if (!temp.isValid()) return fail(error,temp.errorString());
    const auto name = temp.filePath("project.db");
    if (!commitStore(name,doc,{},changes,revision,error)) return false;
    QFile source(name);
    QSaveFile output(path);
    if (!source.open(QIODevice::ReadOnly)) return fail(error,source.errorString());
    if (!output.open(QIODevice::WriteOnly)) return fail(error,output.errorString());
    while (!source.atEnd()) {
        const auto block = source.read(1024*1024);
        if (block.isEmpty()) return fail(error,source.errorString());
        if (output.write(block)!=block.size()) return fail(error,output.errorString());
    }
    if (!output.commit()) return fail(error,output.errorString());
    return true;
}

bool ProjectStore::read(const QString& path, ProjectPage& page, int limit, QString* error)
{
    Store store;
    if (!store.open(path,false,error)) return false;
    ProjectPage next;
    if (!readHeader(store.db,next)) return fail(error,QStringLiteral("索引工程损坏或版本不受支持"));
    if (!page.revision.isEmpty() && next.revision!=page.revision)
        return fail(error,QStringLiteral("工程已更新，请重新读取第一页"));
    QSqlQuery q(store.db);
    q.setForwardOnly(true);
    if (!q.prepare("SELECT id,data,checksum FROM objects WHERE id>? ORDER BY id LIMIT ?"))
        return fail(error,q.lastError().text());
    q.addBindValue(page.cursor.isEmpty() ? QStringLiteral("") : page.cursor);
    q.addBindValue(limit ? limit+1 : -1);
    if (!q.exec()) return fail(error,q.lastError().text());
    while (q.next()) {
        if (limit && next.scene.objects.size()==limit) { next.more=true; break; }
        const auto bytes = q.value(1).toByteArray();
        ProjectObject o;
        if (digest(bytes)!=q.value(2).toByteArray() || !decodeObject(bytes,o) ||
            o.id!=q.value(0).toString() || o.id.trimmed().isEmpty())
            return fail(error,QStringLiteral("工程对象损坏或索引不一致"));
        next.cursor = o.id;
        next.scene.objects.insert(o.id,o);
        if (limit && !next.scene.canUpdate(o)) return fail(error,QStringLiteral("分页对象几何无效"));
    }
    if (q.lastError().isValid()) return fail(error,q.lastError().text());
    if (!limit && next.total!=next.scene.objects.size()) return fail(error,QStringLiteral("工程对象数量不一致"));
    page = std::move(next);
    return true;
}

bool ProjectDocumentService::readProjectPage(const QString& path, ProjectPage& page, int limit, QString* error) const
{
    if (error) error->clear();
    if (limit<1 || limit>4096) return fail(error,QStringLiteral("分页大小应为 1 至 4096"));
    return ProjectStore::read(path,page,limit,error);
}
}
