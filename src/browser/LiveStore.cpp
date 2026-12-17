#include "LiveStore.h"

#include "Storage.h"

#include <QJsonDocument>
#include <QJsonObject>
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

bool LiveStore::canWrite() const
{
    if (!ready()) {
        lastError_ = tr("Baza ochilmagan.");
        return false;
    }
    if (failWrites_) {
        lastError_ = QStringLiteral("sinov: yozuv rad etildi");
        return false;
    }
    lastError_.clear();
    return true;
}

qint64 LiveStore::add(LiveItem it)
{
    if (!canWrite()) {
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
        lastError_ = q.lastError().text();
        qWarning("Robin: jonli qiymatni saqlab bo'lmadi: %s", qPrintable(lastError_));
        return 0;
    }
    const qint64 id = q.lastInsertId().toLongLong();
    emit changed();
    return id;
}

bool LiveStore::update(const LiveItem& it)
{
    if (!canWrite()) {
        return false;
    }
    if (it.id <= 0) {
        lastError_ = tr("Yozuv topilmadi.");
        return false;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("UPDATE live_items SET title=?,url=?,selector=?,kind=?,value=?,prev_value=?,value_at=?,"
                             "changed_at=?,checked_at=?,next_at=?,status=?,error=?,fail_count=?,interval_min=?,"
                             "notify_change=?,threshold_on=?,threshold=?,threshold_below=?,pos=? WHERE id=?"));
    bindAll(q, it);
    q.addBindValue(it.id);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    if (q.numRowsAffected() < 1) {
        lastError_ = tr("Yozuv topilmadi (o'chirilgan bo'lishi mumkin).");
        return false;
    }
    emit changed();
    return true;
}

bool LiveStore::remove(qint64 id)
{
    if (!canWrite()) {
        return false;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("DELETE FROM live_items WHERE id = ?"));
    q.addBindValue(id);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    emit changed();
    return q.numRowsAffected() > 0;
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

bool LiveStore::clear()
{
    if (!canWrite()) {
        return false;
    }
    QSqlQuery q(conn());
    if (!q.exec(QStringLiteral("DELETE FROM live_items"))) {
        lastError_ = q.lastError().text();
        return false;
    }
    emit changed();
    return true;
}

live::DecimalMark liveDecimalMark(const LiveItem& item)
{
    const QString d = QJsonDocument::fromJson(item.selector.toUtf8()).object().value(QStringLiteral("decimal")).toString();
    return d == QLatin1String("point")   ? live::DecimalMark::Point
         : d == QLatin1String("comma") ? live::DecimalMark::Comma
                                       : live::DecimalMark::Auto;
}

void setLiveDecimalMark(LiveItem& item, live::DecimalMark mark)
{
    QJsonObject o = QJsonDocument::fromJson(item.selector.toUtf8()).object();
    if (mark == live::DecimalMark::Auto) {
        o.remove(QStringLiteral("decimal"));
    } else {
        o.insert(QStringLiteral("decimal"), mark == live::DecimalMark::Point ? QStringLiteral("point") : QStringLiteral("comma"));
    }
    item.selector = QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

std::optional<double> liveNumber(const LiveItem& item, const QString& value)
{
    return live::parseNumber(value.toStdString(), liveDecimalMark(item));
}

} // namespace robin
