#include "MemoryStore.h"

#include "MemoryText.h"
#include "Settings.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace robin {

namespace {

constexpr int kSchemaVersion = 1;

QSqlDatabase db(const QString& name)
{
    return QSqlDatabase::database(name, false);
}

qint64 nowSecs()
{
    return QDateTime::currentSecsSinceEpoch();
}

int kindToInt(MemoryKind k)
{
    return k == MemoryKind::Pdf ? 1 : k == MemoryKind::Video ? 2 : 0;
}

MemoryKind kindFromInt(int k)
{
    return k == 1 ? MemoryKind::Pdf : k == 2 ? MemoryKind::Video : MemoryKind::Sahifa;
}

} // namespace

QString memoryKindName(MemoryKind k)
{
    switch (k) {
    case MemoryKind::Pdf: return MemoryStore::tr("PDF");
    case MemoryKind::Video: return MemoryStore::tr("Video");
    case MemoryKind::Sahifa: break;
    }
    return MemoryStore::tr("Sahifa");
}

MemoryStore& MemoryStore::instance()
{
    static MemoryStore s;
    return s;
}

bool MemoryStore::open(const QString& path)
{
    if (open_) {
        return true;
    }
    const QString file = path.isEmpty() ? QDir(Settings::profileDir()).filePath(QStringLiteral("memory.sqlite")) : path;
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        lastError_ = tr("SQLite drayveri (QSQLITE) topilmadi.");
        return false;
    }
    QSqlDatabase d = QSqlDatabase::contains(connection_) ? QSqlDatabase::database(connection_, false)
                                                         : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection_);
    d.setDatabaseName(file);
    if (!d.open()) {
        lastError_ = d.lastError().text();
        return false;
    }
    exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    exec(QStringLiteral("PRAGMA foreign_keys=ON"));
    open_ = migrate();
    if (open_) {
        QSqlQuery q(db(connection_));
        fts_ = q.exec(QStringLiteral("SELECT value FROM meta WHERE key='fts'")) && q.next() && q.value(0).toInt() == 1;
    }
    return open_;
}

void MemoryStore::close()
{
    if (!QSqlDatabase::contains(connection_)) {
        open_ = false;
        return;
    }
    {
        QSqlDatabase d = db(connection_);
        d.close();
    }
    QSqlDatabase::removeDatabase(connection_);
    open_ = false;
    fts_ = false;
}

bool MemoryStore::exec(const QString& sql)
{
    QSqlQuery q(db(connection_));
    if (!q.exec(sql)) {
        lastError_ = q.lastError().text();
        return false;
    }
    return true;
}

bool MemoryStore::migrate()
{
    QSqlQuery vq(db(connection_));
    int v = (vq.exec(QStringLiteral("PRAGMA user_version")) && vq.next()) ? vq.value(0).toInt() : -1;
    QSqlDatabase d = db(connection_);
    if (v < 1) {
        d.transaction();
        bool ok = exec(QStringLiteral("CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT)"))
            && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS sites (site TEXT PRIMARY KEY, added_at INTEGER NOT NULL)"))
            && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS pages ("
                                   " id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                   " url TEXT NOT NULL UNIQUE, title TEXT NOT NULL DEFAULT '', site TEXT NOT NULL,"
                                   " kind INTEGER NOT NULL DEFAULT 0, saved_at INTEGER NOT NULL, bytes INTEGER NOT NULL DEFAULT 0,"
                                   " last_anchor TEXT, last_frac REAL, last_loc INTEGER, last_read_at INTEGER)"))
            && exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_pages_site ON pages(site)"))
            && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS groups ("
                                   " id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL,"
                                   " saved_at INTEGER NOT NULL, tabs TEXT NOT NULL)"));
        // To'liq matnli qidiruv (FTS5) bo'lmasa — oddiy jadval va LIKE bilan ishlaymiz.
        // ROBIN_MEMORY_NO_FTS — faqat sinovlar uchun: FTS5 yo'q kompyuterdagi yo'lni tekshirish.
        bool fts = ok && qEnvironmentVariableIsEmpty("ROBIN_MEMORY_NO_FTS")
            && exec(QStringLiteral("CREATE VIRTUAL TABLE IF NOT EXISTS chunks USING fts5("
                                   " norm, body UNINDEXED, page_id UNINDEXED, ord UNINDEXED, loc UNINDEXED,"
                                   " tokenize = 'unicode61 remove_diacritics 2')"));
        if (ok && !fts) {
            ok = exec(QStringLiteral("CREATE TABLE IF NOT EXISTS chunks ("
                                     " norm TEXT NOT NULL, body TEXT NOT NULL, page_id INTEGER NOT NULL,"
                                     " ord INTEGER NOT NULL, loc INTEGER NOT NULL DEFAULT -1)"))
                && exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_chunks_page ON chunks(page_id)"));
        }
        ok = ok && exec(QStringLiteral("INSERT OR REPLACE INTO meta(key,value) VALUES('fts','%1')").arg(fts ? 1 : 0))
            && exec(QStringLiteral("PRAGMA user_version = 1"));
        if (!ok) {
            d.rollback();
            return false;
        }
        d.commit();
        v = 1;
    }
    return v == kSchemaVersion;
}

bool MemoryStore::isSiteAllowed(const QString& site) const
{
    if (!open_ || site.isEmpty()) {
        return false;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("SELECT 1 FROM sites WHERE site=?"));
    q.addBindValue(site);
    return q.exec() && q.next();
}

void MemoryStore::allowSite(const QString& site)
{
    if (!open_ || site.isEmpty()) {
        return;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO sites(site, added_at) VALUES(?,?)"));
    q.addBindValue(site);
    q.addBindValue(nowSecs());
    q.exec();
    emit changed();
}

void MemoryStore::removeSite(const QString& site)
{
    if (!open_) {
        return;
    }
    QSqlDatabase d = db(connection_);
    d.transaction();
    QSqlQuery ids(d);
    ids.prepare(QStringLiteral("SELECT id FROM pages WHERE site=?"));
    ids.addBindValue(site);
    QList<qint64> list;
    if (ids.exec()) {
        while (ids.next()) {
            list << ids.value(0).toLongLong();
        }
    }
    for (qint64 id : list) {
        deleteChunks(id);
    }
    QSqlQuery q(d);
    q.prepare(QStringLiteral("DELETE FROM pages WHERE site=?"));
    q.addBindValue(site);
    q.exec();
    QSqlQuery s(d);
    s.prepare(QStringLiteral("DELETE FROM sites WHERE site=?"));
    s.addBindValue(site);
    s.exec();
    d.commit();
    emit changed();
}

QStringList MemoryStore::sites() const
{
    QStringList out;
    if (!open_) {
        return out;
    }
    QSqlQuery q(db(connection_));
    if (q.exec(QStringLiteral("SELECT site FROM sites ORDER BY site"))) {
        while (q.next()) {
            out << q.value(0).toString();
        }
    }
    return out;
}

void MemoryStore::deleteChunks(qint64 pageId)
{
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("DELETE FROM chunks WHERE page_id=?"));
    q.addBindValue(pageId);
    q.exec();
}

qint64 MemoryStore::indexPage(const QString& url, const QString& title, MemoryKind kind, const QList<MemoryChunk>& chunks)
{
    if (!open_ || url.isEmpty()) {
        return 0;
    }
    const QString site = memtext::siteKey(QUrl(url));
    QSqlDatabase d = db(connection_);
    d.transaction();
    qint64 id = 0;
    {
        QSqlQuery f(d);
        f.prepare(QStringLiteral("SELECT id FROM pages WHERE url=?"));
        f.addBindValue(url);
        if (f.exec() && f.next()) {
            id = f.value(0).toLongLong();
        }
    }
    qint64 bytes = 0;
    for (const MemoryChunk& c : chunks) {
        bytes += c.body.toUtf8().size() * 2;   // asl matn + normallashgan ko'rinish
    }
    if (id == 0) {
        QSqlQuery ins(d);
        ins.prepare(QStringLiteral("INSERT INTO pages(url,title,site,kind,saved_at,bytes) VALUES(?,?,?,?,?,?)"));
        ins.addBindValue(url);
        ins.addBindValue(title);
        ins.addBindValue(site);
        ins.addBindValue(kindToInt(kind));
        ins.addBindValue(nowSecs());
        ins.addBindValue(bytes);
        if (!ins.exec()) {
            lastError_ = ins.lastError().text();
            d.rollback();
            return 0;
        }
        id = ins.lastInsertId().toLongLong();
    } else {
        QSqlQuery up(d);
        up.prepare(QStringLiteral("UPDATE pages SET title=?, kind=?, saved_at=?, bytes=? WHERE id=?"));
        up.addBindValue(title);
        up.addBindValue(kindToInt(kind));
        up.addBindValue(nowSecs());
        up.addBindValue(bytes);
        up.addBindValue(id);
        up.exec();
        deleteChunks(id);
    }
    QSqlQuery c(d);
    c.prepare(QStringLiteral("INSERT INTO chunks(norm, body, page_id, ord, loc) VALUES(?,?,?,?,?)"));
    int ord = 0;
    for (const MemoryChunk& ch : chunks) {
        c.bindValue(0, memtext::normalize(ch.body));
        c.bindValue(1, ch.body);
        c.bindValue(2, id);
        c.bindValue(3, ord++);
        c.bindValue(4, ch.loc);
        if (!c.exec()) {
            lastError_ = c.lastError().text();
            d.rollback();
            return 0;
        }
    }
    d.commit();
    prune();
    emit changed();
    return id;
}

QList<MemoryHit> MemoryStore::search(const QString& query, int limit) const
{
    QList<MemoryHit> out;
    if (!open_) {
        return out;
    }
    const QStringList stems = memtext::queryStems(query);
    if (stems.isEmpty()) {
        return out;
    }
    auto run = [&](bool any) {
        QSqlQuery q(db(connection_));
        if (fts_) {
            q.prepare(QStringLiteral("SELECT c.body, c.loc, p.id, p.url, p.title, p.site, p.kind, p.saved_at"
                                     " FROM chunks c JOIN pages p ON p.id = c.page_id"
                                     " WHERE chunks MATCH ? ORDER BY bm25(chunks) LIMIT ?"));
            q.addBindValue(memtext::ftsQuery(query, any));
        } else {
            QStringList where;
            for (int i = 0; i < stems.size(); ++i) {
                where << QStringLiteral("(' ' || c.norm) LIKE ? ESCAPE '\\'");
            }
            q.prepare(QStringLiteral("SELECT c.body, c.loc, p.id, p.url, p.title, p.site, p.kind, p.saved_at"
                                     " FROM chunks c JOIN pages p ON p.id = c.page_id WHERE ")
                      + where.join(any ? QStringLiteral(" OR ") : QStringLiteral(" AND "))
                      + QStringLiteral(" ORDER BY p.saved_at DESC LIMIT ?"));
            for (QString st : stems) {
                st.replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('%'), QStringLiteral("\\%"))
                    .replace(QLatin1Char('_'), QStringLiteral("\\_"));
                q.addBindValue(QStringLiteral("% ") + st + QLatin1Char('%'));
            }
        }
        q.addBindValue(limit);
        if (!q.exec()) {
            return;
        }
        while (q.next()) {
            MemoryHit h;
            h.body = q.value(0).toString();
            h.loc = q.value(1).toLongLong();
            h.pageId = q.value(2).toLongLong();
            h.url = q.value(3).toString();
            h.title = q.value(4).toString();
            h.site = q.value(5).toString();
            h.kind = kindFromInt(q.value(6).toInt());
            h.saved = QDateTime::fromSecsSinceEpoch(q.value(7).toLongLong());
            const memtext::Snippet sn = memtext::snippet(h.body, query);
            h.snippet = sn.text;
            h.hitStart = sn.start;
            h.hitLength = sn.length;
            out << h;
        }
    };
    run(false);
    if (out.isEmpty() && stems.size() > 1) {
        run(true);   // hamma so'z bir joyda topilmasa — istalgan biri
    }
    return out;
}

void MemoryStore::savePlace(const QString& url, const MemoryPlace& place)
{
    if (!open_) {
        return;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("UPDATE pages SET last_anchor=?, last_frac=?, last_loc=?, last_read_at=? WHERE url=?"));
    q.addBindValue(place.anchor.left(300));
    q.addBindValue(place.fraction);
    q.addBindValue(place.loc);
    q.addBindValue(nowSecs());
    q.addBindValue(url);
    q.exec();
}

std::optional<MemoryPlace> MemoryStore::place(const QString& url) const
{
    if (!open_) {
        return std::nullopt;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("SELECT last_anchor, last_frac, last_loc, last_read_at FROM pages WHERE url=? AND last_read_at IS NOT NULL"));
    q.addBindValue(url);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    MemoryPlace p;
    p.anchor = q.value(0).toString();
    p.fraction = q.value(1).toDouble();
    p.loc = q.value(2).isNull() ? -1 : q.value(2).toLongLong();
    p.when = QDateTime::fromSecsSinceEpoch(q.value(3).toLongLong());
    return p;
}

bool MemoryStore::hasPage(const QString& url) const
{
    if (!open_) {
        return false;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("SELECT 1 FROM pages WHERE url=?"));
    q.addBindValue(url);
    return q.exec() && q.next();
}

QList<MemoryPageInfo> MemoryStore::pages(int limit) const
{
    QList<MemoryPageInfo> out;
    if (!open_) {
        return out;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("SELECT id,url,title,site,kind,saved_at,bytes,last_anchor,last_frac,last_loc,last_read_at FROM pages"
                             " ORDER BY COALESCE(last_read_at, saved_at) DESC LIMIT ?"));
    q.addBindValue(limit);
    if (!q.exec()) {
        return out;
    }
    while (q.next()) {
        MemoryPageInfo p;
        p.id = q.value(0).toLongLong();
        p.url = q.value(1).toString();
        p.title = q.value(2).toString();
        p.site = q.value(3).toString();
        p.kind = kindFromInt(q.value(4).toInt());
        p.saved = QDateTime::fromSecsSinceEpoch(q.value(5).toLongLong());
        p.bytes = q.value(6).toLongLong();
        if (!q.value(10).isNull()) {
            MemoryPlace pl;
            pl.anchor = q.value(7).toString();
            pl.fraction = q.value(8).toDouble();
            pl.loc = q.value(9).isNull() ? -1 : q.value(9).toLongLong();
            pl.when = QDateTime::fromSecsSinceEpoch(q.value(10).toLongLong());
            p.place = pl;
        }
        out << p;
    }
    return out;
}

void MemoryStore::removePage(qint64 id)
{
    if (!open_) {
        return;
    }
    deleteChunks(id);
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("DELETE FROM pages WHERE id=?"));
    q.addBindValue(id);
    q.exec();
    emit changed();
}

int MemoryStore::pageCount() const
{
    QSqlQuery q(db(connection_));
    return (open_ && q.exec(QStringLiteral("SELECT COUNT(*) FROM pages")) && q.next()) ? q.value(0).toInt() : 0;
}

qint64 MemoryStore::sizeBytes() const
{
    QSqlQuery q(db(connection_));
    return (open_ && q.exec(QStringLiteral("SELECT COALESCE(SUM(bytes),0) FROM pages")) && q.next()) ? q.value(0).toLongLong() : 0;
}

void MemoryStore::clearAll()
{
    if (!open_) {
        return;
    }
    exec(QStringLiteral("DELETE FROM chunks"));
    exec(QStringLiteral("DELETE FROM pages"));
    exec(QStringLiteral("DELETE FROM groups"));
    exec(QStringLiteral("DELETE FROM sites"));
    // Matn diskda qolib ketmasligi uchun — fayl siqiladi.
    exec(QStringLiteral("PRAGMA wal_checkpoint(TRUNCATE)"));
    exec(QStringLiteral("VACUUM"));
    emit changed();
}

int MemoryStore::prune(const QDateTime& now)
{
    if (!open_) {
        return 0;
    }
    QList<memtext::PageMeta> metas;
    QSqlQuery q(db(connection_));
    if (q.exec(QStringLiteral("SELECT id, saved_at, bytes FROM pages"))) {
        while (q.next()) {
            metas.append({q.value(0).toLongLong(), QDateTime::fromSecsSinceEpoch(q.value(1).toLongLong()), q.value(2).toLongLong()});
        }
    }
    const QList<qint64> drop = memtext::prune(metas, now, Settings::instance().memoryDays(),
                                              qint64(Settings::instance().memoryMaxMB()) * 1024 * 1024);
    for (qint64 id : drop) {
        deleteChunks(id);
        QSqlQuery d(db(connection_));
        d.prepare(QStringLiteral("DELETE FROM pages WHERE id=?"));
        d.addBindValue(id);
        d.exec();
    }
    return int(drop.size());
}

qint64 MemoryStore::saveGroup(const QString& name, const QList<MemoryGroupTab>& tabs)
{
    if (!open_) {
        return 0;
    }
    QJsonArray arr;
    for (const MemoryGroupTab& t : tabs) {
        arr.append(QJsonObject{{QStringLiteral("url"), t.url}, {QStringLiteral("title"), t.title}});
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("INSERT INTO groups(name, saved_at, tabs) VALUES(?,?,?)"));
    q.addBindValue(name);
    q.addBindValue(nowSecs());
    q.addBindValue(QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
    if (!q.exec()) {
        return 0;
    }
    emit changed();
    return q.lastInsertId().toLongLong();
}

QList<MemoryGroup> MemoryStore::groups() const
{
    QList<MemoryGroup> out;
    if (!open_) {
        return out;
    }
    QSqlQuery q(db(connection_));
    if (!q.exec(QStringLiteral("SELECT id, name, saved_at, tabs FROM groups ORDER BY saved_at DESC"))) {
        return out;
    }
    while (q.next()) {
        MemoryGroup g;
        g.id = q.value(0).toLongLong();
        g.name = q.value(1).toString();
        g.saved = QDateTime::fromSecsSinceEpoch(q.value(2).toLongLong());
        const QJsonArray arr = QJsonDocument::fromJson(q.value(3).toString().toUtf8()).array();
        for (const auto& v : arr) {
            const QJsonObject o = v.toObject();
            g.tabs.append({o.value(QStringLiteral("url")).toString(), o.value(QStringLiteral("title")).toString()});
        }
        out << g;
    }
    return out;
}

void MemoryStore::removeGroup(qint64 id)
{
    if (!open_) {
        return;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("DELETE FROM groups WHERE id=?"));
    q.addBindValue(id);
    q.exec();
    emit changed();
}

} // namespace robin
