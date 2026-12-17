#include "LiveStore.h"

#include "Storage.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace robin {

namespace {

QSqlDatabase conn()
{
    return QSqlDatabase::database(Storage::instance().connectionName(), false);
}

bool ready()
{
    Storage& s = Storage::instance();
    return (s.isOpen() || s.open()) && conn().isOpen();
}

qint64 secs(const QDateTime& t)
{
    return t.isValid() ? t.toSecsSinceEpoch() : 0;
}

QDateTime fromSecs(qint64 s)
{
    return s > 0 ? QDateTime::fromSecsSinceEpoch(s) : QDateTime();
}

const char* kColumns =
    "id,title,url,selector,kind,value,prev_value,value_at,changed_at,checked_at,next_at,status,error,"
    "fail_count,interval_min,notify_change,threshold_on,threshold,threshold_below,pos,created_at";

LiveItem fromQuery(const QSqlQuery& q)
{
    LiveItem it;
    it.id = q.value(0).toLongLong();
    it.title = q.value(1).toString();
    it.url = q.value(2).toString();
    it.selector = q.value(3).toString();
    it.kind = LiveKind(q.value(4).toInt());
    it.value = q.value(5).toString();
    it.prevValue = q.value(6).toString();
    it.valueAt = fromSecs(q.value(7).toLongLong());
    it.changedAt = fromSecs(q.value(8).toLongLong());
    it.checkedAt = fromSecs(q.value(9).toLongLong());
    it.nextAt = fromSecs(q.value(10).toLongLong());
    it.status = LiveStatus(q.value(11).toInt());
    it.error = q.value(12).toString();
    it.failCount = q.value(13).toInt();
    it.intervalMin = q.value(14).toInt();
    it.notifyChange = q.value(15).toBool();
    it.thresholdOn = q.value(16).toBool();
    it.threshold = q.value(17).toDouble();
    it.thresholdBelow = q.value(18).toBool();
    it.pos = q.value(19).toInt();
    it.created = fromSecs(q.value(20).toLongLong());
    return it;
}

// Bo'sh (null) QString SQLite'ga NULL bo'lib boradi — ustunlar NOT NULL, shuning uchun "".
QString text(const QString& s)
{
    return s.isNull() ? QStringLiteral("") : s;
}

void bindAll(QSqlQuery& q, const LiveItem& it)
{
    q.addBindValue(text(it.title));
    q.addBindValue(text(it.url));
    q.addBindValue(text(it.selector));
    q.addBindValue(int(it.kind));
    q.addBindValue(text(it.value));
    q.addBindValue(text(it.prevValue));
    q.addBindValue(secs(it.valueAt));
    q.addBindValue(secs(it.changedAt));
    q.addBindValue(secs(it.checkedAt));
    q.addBindValue(secs(it.nextAt));
    q.addBindValue(int(it.status));
    q.addBindValue(text(it.error));
    q.addBindValue(it.failCount);
    q.addBindValue(it.intervalMin);
    q.addBindValue(it.notifyChange ? 1 : 0);
    q.addBindValue(it.thresholdOn ? 1 : 0);
    q.addBindValue(it.threshold);
    q.addBindValue(it.thresholdBelow ? 1 : 0);
    q.addBindValue(it.pos);
}

} // namespace

LiveStore& LiveStore::instance()
{
    static LiveStore s;
    return s;
}

QList<LiveItem> LiveStore::items() const
{
    QList<LiveItem> r;
    if (!ready()) {
        return r;
    }
    QSqlQuery q(conn());
    if (q.exec(QStringLiteral("SELECT %1 FROM live_items ORDER BY pos, id").arg(QLatin1String(kColumns)))) {
        while (q.next()) {
            r << fromQuery(q);
        }
    }
    return r;
}

std::optional<LiveItem> LiveStore::item(qint64 id) const
{
    if (!ready()) {
        return std::nullopt;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("SELECT %1 FROM live_items WHERE id = ?").arg(QLatin1String(kColumns)));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        return fromQuery(q);
    }
    return std::nullopt;
}

qint64 LiveStore::add(LiveItem it)
{
    if (!ready()) {
        return 0;
    }
    QSqlQuery m(conn());
    if (m.exec(QStringLiteral("SELECT COALESCE(MAX(pos), -1) + 1 FROM live_items")) && m.next()) {
        it.pos = m.value(0).toInt();
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("INSERT INTO live_items(title,url,selector,kind,value,prev_value,value_at,changed_at,"
                             "checked_at,next_at,status,error,fail_count,interval_min,notify_change,threshold_on,"
                             "threshold,threshold_below,pos,created_at) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    bindAll(q, it);
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    if (!q.exec()) {
        qWarning("Robin: jonli qiymatni saqlab bo'lmadi: %s", qPrintable(q.lastError().text()));
        return 0;
    }
    const qint64 id = q.lastInsertId().toLongLong();
    emit changed();
    return id;
}

bool LiveStore::update(const LiveItem& it)
{
    if (!ready() || it.id <= 0) {
        return false;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("UPDATE live_items SET title=?,url=?,selector=?,kind=?,value=?,prev_value=?,value_at=?,"
                             "changed_at=?,checked_at=?,next_at=?,status=?,error=?,fail_count=?,interval_min=?,"
                             "notify_change=?,threshold_on=?,threshold=?,threshold_below=?,pos=? WHERE id=?"));
    bindAll(q, it);
    q.addBindValue(it.id);
    const bool ok = q.exec() && q.numRowsAffected() > 0;
    if (ok) {
        emit changed();
    }
    return ok;
}

void LiveStore::remove(qint64 id)
{
    if (!ready()) {
        return;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("DELETE FROM live_items WHERE id = ?"));
    q.addBindValue(id);
    q.exec();
    emit changed();
}

QList<qint64> LiveStore::due(const QDateTime& now) const
{
    QList<qint64> r;
    if (!ready()) {
        return r;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("SELECT id FROM live_items WHERE next_at <= ? ORDER BY next_at, id"));
    q.addBindValue(now.toSecsSinceEpoch());
    if (q.exec()) {
        while (q.next()) {
            r << q.value(0).toLongLong();
        }
    }
    return r;
}

int LiveStore::count() const
{
    if (!ready()) {
        return 0;
    }
    QSqlQuery q(conn());
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM live_items")) && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

void LiveStore::clear()
{
    if (!ready()) {
        return;
    }
    QSqlQuery q(conn());
    q.exec(QStringLiteral("DELETE FROM live_items"));
    emit changed();
}

} // namespace robin
