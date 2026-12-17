#include "Storage.h"

#include "MemoryText.h"

#include "Settings.h"

#include <QDir>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace robin {

namespace {

constexpr int kSchemaVersion = 5;

QString likePattern(const QString& text)
{
    QString f = text;
    f.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('%'), QLatin1String("\\%"))
        .replace(QLatin1Char('_'), QLatin1String("\\_"));
    return QLatin1Char('%') + f + QLatin1Char('%');
}

QSqlDatabase db(const QString& name)
{
    return QSqlDatabase::database(name, false);
}

} // namespace

Storage& Storage::instance()
{
    static Storage s;
    return s;
}

bool Storage::open(const QString& path)
{
    // Bo'sh yo'l — avvalgi (yoki standart) fayl; «Qayta urinish» shu faylni qayta ochadi.
    const QString file = !path.isEmpty() ? path
        : !path_.isEmpty()               ? path_
                                         : QDir(Settings::profileDir()).filePath(QStringLiteral("robin.sqlite"));
    if (open_) {
        if (file == path_) {
            return true;
        }
        // Boshqa faylga o'tish: avvalgisi yopiladi.
        QSqlDatabase::database(connection_, false).close();
        open_ = false;
    }
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        lastError_ = tr("SQLite drayveri (QSQLITE) topilmadi.");
        return false;
    }
    lastError_.clear();
    path_ = file;
    QSqlDatabase d = QSqlDatabase::contains(connection_) ? QSqlDatabase::database(connection_, false)
                                                         : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection_);
    d.setDatabaseName(file);
    if (!d.open()) {
        lastError_ = d.lastError().text();
        emit statusChanged();
        return false;
    }
    exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    // WAL rejimida NORMAL xavfsiz va har yozuvda diskni kutmaydi (tarix yozilishi interfeysni qotirmasin).
    exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    exec(QStringLiteral("PRAGMA foreign_keys=ON"));
    open_ = migrate();
    if (!open_) {
        d.close();
        QSqlDatabase::removeDatabase(connection_);
    }
    emit statusChanged();
    return open_;
}

bool Storage::exec(const QString& sql)
{
    QSqlQuery q(db(connection_));
    if (!q.exec(sql)) {
        lastError_ = q.lastError().text();
        return false;
    }
    return true;
}

int Storage::schemaVersion() const
{
    QSqlQuery q(db(connection_));
    if (q.exec(QStringLiteral("PRAGMA user_version")) && q.next()) {
        return q.value(0).toInt();
    }
    return -1;
}

QString Storage::searchKey(const QString& text)
{
    return memtext::normalize(text);
}

bool Storage::migrate()
{
    // Versiyalangan migratsiyalar: har bir qadam faqat bir marta bajariladi.
    int v = schemaVersion();
    QSqlDatabase d = db(connection_);
    if (v < 0) {
        lastError_ = tr("Baza versiyasini o'qib bo'lmadi.");
        return false;
    }
    if (v < 1) {
        if (!d.transaction()) {
            lastError_ = d.lastError().text();
            return false;
        }
        const bool ok =
            exec(QStringLiteral("CREATE TABLE IF NOT EXISTS visits ("
                                " id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                " url TEXT NOT NULL, title TEXT NOT NULL DEFAULT '',"
                                " visited_at INTEGER NOT NULL)"))
            && exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_visits_time ON visits(visited_at)"))
            && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS bookmarks ("
                                   " id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                   " title TEXT NOT NULL, url TEXT NOT NULL,"
                                   " folder TEXT NOT NULL DEFAULT '', created_at INTEGER NOT NULL)"))
            && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS quick_links ("
                                   " pos INTEGER PRIMARY KEY, title TEXT NOT NULL, url TEXT NOT NULL)"))
            && exec(QStringLiteral("INSERT INTO quick_links(pos,title,url) VALUES"
                                   " (0,'Google','https://www.google.com/'),"
                                   " (1,'YouTube','https://www.youtube.com/'),"
                                   " (2,'GitHub','https://github.com/'),"
                                   " (3,'Wikipedia','https://uz.wikipedia.org/')"))
            && exec(QStringLiteral("PRAGMA user_version = 1"));
        if (!ok || !d.commit()) {
            if (ok) {
                lastError_ = d.lastError().text();
            }
            d.rollback();
            return false;
        }
        v = 1;
    }
    if (v < 2) {
        // 2: «Jonli bosh sahifa» — kuzatiladigan qiymatlar (LiveStore ishlatadi).
        if (!d.transaction()) {
            lastError_ = d.lastError().text();
            return false;
        }
        const bool ok =
            exec(QStringLiteral("CREATE TABLE IF NOT EXISTS live_items ("
                                " id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                " title TEXT NOT NULL, url TEXT NOT NULL, selector TEXT NOT NULL,"
                                " kind INTEGER NOT NULL DEFAULT 0,"
                                " value TEXT NOT NULL DEFAULT '', prev_value TEXT NOT NULL DEFAULT '',"
                                " value_at INTEGER NOT NULL DEFAULT 0, changed_at INTEGER NOT NULL DEFAULT 0,"
                                " checked_at INTEGER NOT NULL DEFAULT 0, next_at INTEGER NOT NULL DEFAULT 0,"
                                " status INTEGER NOT NULL DEFAULT 0, error TEXT NOT NULL DEFAULT '',"
                                " fail_count INTEGER NOT NULL DEFAULT 0, interval_min INTEGER NOT NULL DEFAULT 60,"
                                " notify_change INTEGER NOT NULL DEFAULT 0,"
                                " threshold_on INTEGER NOT NULL DEFAULT 0, threshold REAL NOT NULL DEFAULT 0,"
                                " threshold_below INTEGER NOT NULL DEFAULT 1,"
                                " pos INTEGER NOT NULL DEFAULT 0, created_at INTEGER NOT NULL DEFAULT 0)"))
            && exec(QStringLiteral("PRAGMA user_version = 2"));
        if (!ok || !d.commit()) {
            if (ok) {
                lastError_ = d.lastError().text();
            }
            d.rollback();
            return false;
        }
        v = 2;
    }
    if (v < 3) {
        // 3: «Saytni moslash» — har sayt uchun qoidalar (JSON) va blok shablonlari (SiteStyleStore).
        if (!d.transaction()) {
            lastError_ = d.lastError().text();
            return false;
        }
        const bool ok =
            exec(QStringLiteral("CREATE TABLE IF NOT EXISTS site_styles ("
                                " domain TEXT PRIMARY KEY, rules TEXT NOT NULL,"
                                " updated_at INTEGER NOT NULL DEFAULT 0)"))
            && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS site_templates ("
                                   " id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                   " kind TEXT NOT NULL, text TEXT NOT NULL,"
                                   " created_at INTEGER NOT NULL DEFAULT 0)"))
            && exec(QStringLiteral("PRAGMA user_version = 3"));
        if (!ok || !d.commit()) {
            if (ok) {
                lastError_ = d.lastError().text();
            }
            d.rollback();
            return false;
        }
        v = 3;
    }
    if (v < 4) {
        // 4: «Tildan mustaqil o'qish» — shaxsiy lug'at (DictionaryStore).
        if (!d.transaction()) {
            lastError_ = d.lastError().text();
            return false;
        }
        const bool ok =
            exec(QStringLiteral("CREATE TABLE IF NOT EXISTS dictionary ("
                                " id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                " word TEXT NOT NULL, word_key TEXT NOT NULL UNIQUE,"
                                " note TEXT NOT NULL DEFAULT '', context TEXT NOT NULL DEFAULT '',"
                                " lang TEXT NOT NULL DEFAULT '', level INTEGER NOT NULL DEFAULT 0,"
                                " source TEXT NOT NULL DEFAULT '',"
                                " added_at INTEGER NOT NULL DEFAULT 0, updated_at INTEGER NOT NULL DEFAULT 0)"))
            && exec(QStringLiteral("PRAGMA user_version = 4"));
        if (!ok || !d.commit()) {
            if (ok) {
                lastError_ = d.lastError().text();
            }
            d.rollback();
            return false;
        }
        v = 4;
    }
    if (v < 5) {
        // 5 (B06): sarlavhaning qidiruv kaliti — kichik harf (kirill ham), tutuq belgilari
        // (' ‘ ’ ʻ ʼ `) olib tashlangan. Ko'rinadigan sarlavha o'zgarmaydi.
        if (!d.transaction()) {
            lastError_ = d.lastError().text();
            return false;
        }
        bool ok = exec(QStringLiteral("ALTER TABLE visits ADD COLUMN title_key TEXT NOT NULL DEFAULT ''"));
        if (ok) {
            QSqlQuery sel(d);
            ok = sel.exec(QStringLiteral("SELECT id, title FROM visits WHERE title <> ''"));
            QSqlQuery upd(d);
            upd.prepare(QStringLiteral("UPDATE visits SET title_key=? WHERE id=?"));
            while (ok && sel.next()) {
                upd.addBindValue(searchKey(sel.value(1).toString()));
                upd.addBindValue(sel.value(0).toLongLong());
                ok = upd.exec();
            }
            if (!ok) {
                lastError_ = sel.lastError().isValid() ? sel.lastError().text() : upd.lastError().text();
            }
        }
        ok = ok && exec(QStringLiteral("PRAGMA user_version = 5"));
        if (!ok || !d.commit()) {
            if (ok) {
                lastError_ = d.lastError().text();
            }
            d.rollback();
            return false;
        }
        v = 5;
    }
    // Keyingi versiyalar shu yerga qo'shiladi: if (v < 6) { ... PRAGMA user_version = 6 }
    // Versiya faqat yakun muvaffaqiyatli bo'lgach qabul qilinadi — bazadan qayta o'qib tekshiramiz.
    if (schemaVersion() != kSchemaVersion) {
        if (lastError_.isEmpty()) {
            lastError_ = tr("Baza versiyasi kutilganidan farq qiladi (%1).").arg(schemaVersion());
        }
        return false;
    }
    return true;
}

// ------------------------------------------------------------------ tashriflar

qint64 Storage::addVisit(const QString& url, const QString& title)
{
    if (!open_) {
        return 0;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("INSERT INTO visits(url,title,title_key,visited_at) VALUES(?,?,?,?)"));
    q.addBindValue(url);
    q.addBindValue(title);
    q.addBindValue(searchKey(title));
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return 0;
    }
    emit visitsChanged();
    return q.lastInsertId().toLongLong();
}

void Storage::updateVisitTitle(qint64 id, const QString& title)
{
    if (!open_ || id <= 0) {
        return;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("UPDATE visits SET title=?, title_key=? WHERE id=?"));
    q.addBindValue(title);
    q.addBindValue(searchKey(title));
    q.addBindValue(id);
    q.exec();
    emit visitsChanged();
}

QList<Visit> Storage::visits(const QString& filter, const QDateTime& from, const QDateTime& to, int limit) const
{
    QList<Visit> r;
    if (!open_) {
        return r;
    }
    QString sql = QStringLiteral("SELECT id,url,title,visited_at FROM visits WHERE 1=1");
    if (!filter.isEmpty()) {
        sql += QStringLiteral(" AND (url LIKE ? ESCAPE '\\' OR title_key LIKE ? ESCAPE '\\')");
    }
    if (from.isValid()) {
        sql += QStringLiteral(" AND visited_at >= ?");
    }
    if (to.isValid()) {
        sql += QStringLiteral(" AND visited_at < ?");
    }
    sql += QStringLiteral(" ORDER BY visited_at DESC, id DESC LIMIT ?");
    QSqlQuery q(db(connection_));
    q.prepare(sql);
    if (!filter.isEmpty()) {
        q.addBindValue(likePattern(filter));
        q.addBindValue(likePattern(searchKey(filter)));
    }
    if (from.isValid()) {
        q.addBindValue(from.toMSecsSinceEpoch());
    }
    if (to.isValid()) {
        q.addBindValue(to.toMSecsSinceEpoch());
    }
    q.addBindValue(limit);
    if (q.exec()) {
        while (q.next()) {
            r.push_back({q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(),
                         QDateTime::fromMSecsSinceEpoch(q.value(3).toLongLong())});
        }
    }
    return r;
}

QList<Visit> Storage::suggestions(const QString& text, int limit) const
{
    // Eng ko'p ochilgan va so'nggi manzillar, bir URL bir marta.
    QList<Visit> r;
    if (!open_ || text.trimmed().isEmpty()) {
        return r;
    }
    const QString f = text.trimmed();
    QSqlQuery q(db(connection_));
    // Sarlavha — shu manzilning eng so'nggi tashrifidagi sarlavha (eski sarlavha adashtirmasin).
    // B06: sarlavha qidiruv kaliti bo'yicha (registr, kirill va tutuq belgilaridan mustaqil);
    // URL asl holicha solishtiriladi (yo'l registri o'zgartirilmaydi).
    q.prepare(QStringLiteral("SELECT MAX(id), url,"
                             " (SELECT v2.title FROM visits v2 WHERE v2.url = visits.url"
                             "  ORDER BY v2.visited_at DESC, v2.id DESC LIMIT 1),"
                             " MAX(visited_at), COUNT(*) AS n FROM visits"
                             " WHERE url LIKE ? ESCAPE '\\' OR title_key LIKE ? ESCAPE '\\'"
                             " GROUP BY url ORDER BY n DESC, MAX(visited_at) DESC LIMIT ?"));
    q.addBindValue(likePattern(f));
    q.addBindValue(likePattern(searchKey(f)));
    q.addBindValue(limit);
    if (q.exec()) {
        while (q.next()) {
            r.push_back({q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(),
                         QDateTime::fromMSecsSinceEpoch(q.value(3).toLongLong())});
        }
    }
    return r;
}

bool Storage::removeVisit(qint64 id)
{
    if (!open_) {
        lastError_ = tr("Baza ochilmagan.");
        return false;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("DELETE FROM visits WHERE id=?"));
    q.addBindValue(id);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    if (q.numRowsAffected() < 1) {
        lastError_ = tr("Yozuv topilmadi (allaqachon o'chirilgan bo'lishi mumkin).");
        return false;
    }
    emit visitsChanged();
    return true;
}

int Storage::clearVisits(const QDateTime& from, const QDateTime& to)
{
    if (!open_) {
        lastError_ = tr("Baza ochilmagan.");
        return -1;
    }
    QSqlQuery q(db(connection_));
    QString sql = QStringLiteral("DELETE FROM visits WHERE 1=1");
    if (from.isValid()) {
        sql += QStringLiteral(" AND visited_at >= ?");
    }
    if (to.isValid()) {
        sql += QStringLiteral(" AND visited_at < ?");
    }
    q.prepare(sql);
    if (from.isValid()) {
        q.addBindValue(from.toMSecsSinceEpoch());
    }
    if (to.isValid()) {
        q.addBindValue(to.toMSecsSinceEpoch());
    }
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return -1;
    }
    const int n = q.numRowsAffected();
    emit visitsChanged();
    return n;
}

int Storage::visitCount() const
{
    QSqlQuery q(db(connection_));
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM visits")) && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

// ------------------------------------------------------------------ xatcho'plar

qint64 Storage::addBookmark(const QString& title, const QString& url, const QString& folder)
{
    if (!open_) {
        return 0;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("INSERT INTO bookmarks(title,url,folder,created_at) VALUES(?,?,?,?)"));
    q.addBindValue(title);
    q.addBindValue(url);
    q.addBindValue(folder.isNull() ? QStringLiteral("") : folder);   // NULL emas, bo'sh papka
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return 0;
    }
    emit bookmarksChanged();
    return q.lastInsertId().toLongLong();
}

bool Storage::updateBookmark(const Bookmark& b)
{
    if (!open_) {
        lastError_ = tr("Baza ochilmagan.");
        return false;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("UPDATE bookmarks SET title=?, url=?, folder=? WHERE id=?"));
    q.addBindValue(b.title);
    q.addBindValue(b.url);
    q.addBindValue(b.folder.isNull() ? QStringLiteral("") : b.folder);
    q.addBindValue(b.id);
    if (!q.exec() || q.numRowsAffected() != 1) {
        lastError_ = q.lastError().isValid() ? q.lastError().text() : tr("Xatcho'p topilmadi.");
        return false;
    }
    emit bookmarksChanged();
    return true;
}

bool Storage::removeBookmark(qint64 id)
{
    if (!open_) {
        lastError_ = tr("Baza ochilmagan.");
        return false;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("DELETE FROM bookmarks WHERE id=?"));
    q.addBindValue(id);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    if (q.numRowsAffected() < 1) {
        lastError_ = tr("Yozuv topilmadi (allaqachon o'chirilgan bo'lishi mumkin).");
        return false;
    }
    emit bookmarksChanged();
    return true;
}

QList<Bookmark> Storage::bookmarks(const QString& filter) const
{
    QList<Bookmark> r;
    if (!open_) {
        return r;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("SELECT id,title,url,folder,created_at FROM bookmarks ORDER BY folder, title COLLATE NOCASE"));
    // B06: xatcho'plar kam — filtr C++ da, kirill registri va tutuq belgilaridan mustaqil.
    const QString key = searchKey(filter);
    if (q.exec()) {
        while (q.next()) {
            Bookmark b{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString(),
                       QDateTime::fromMSecsSinceEpoch(q.value(4).toLongLong())};
            if (!filter.isEmpty() && !searchKey(b.title).contains(key) && !b.url.contains(filter, Qt::CaseInsensitive)
                && !searchKey(b.folder).contains(key)) {
                continue;
            }
            r.push_back(std::move(b));
        }
    }
    return r;
}

std::optional<Bookmark> Storage::bookmarkForUrl(const QString& url) const
{
    if (!open_) {
        return std::nullopt;
    }
    QSqlQuery q(db(connection_));
    q.prepare(QStringLiteral("SELECT id,title,url,folder,created_at FROM bookmarks WHERE url=? LIMIT 1"));
    q.addBindValue(url);
    if (q.exec() && q.next()) {
        return Bookmark{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString(),
                        QDateTime::fromMSecsSinceEpoch(q.value(4).toLongLong())};
    }
    return std::nullopt;
}

QStringList Storage::folders() const
{
    QStringList r;
    QSqlQuery q(db(connection_));
    if (q.exec(QStringLiteral("SELECT DISTINCT folder FROM bookmarks WHERE folder<>'' ORDER BY folder COLLATE NOCASE"))) {
        while (q.next()) {
            r << q.value(0).toString();
        }
    }
    return r;
}

// ------------------------------------------------------------------ tezkor havolalar

QList<QuickLink> Storage::quickLinks() const
{
    QList<QuickLink> r;
    if (!open_) {
        return {{QStringLiteral("Google"), QStringLiteral("https://www.google.com/")},
                {QStringLiteral("YouTube"), QStringLiteral("https://www.youtube.com/")},
                {QStringLiteral("GitHub"), QStringLiteral("https://github.com/")},
                {QStringLiteral("Wikipedia"), QStringLiteral("https://uz.wikipedia.org/")}};
    }
    QSqlQuery q(db(connection_));
    if (q.exec(QStringLiteral("SELECT title,url FROM quick_links ORDER BY pos"))) {
        while (q.next()) {
            r.push_back({q.value(0).toString(), q.value(1).toString()});
        }
    }
    return r;
}

bool Storage::setQuickLinks(const QList<QuickLink>& links)
{
    if (!open_) {
        lastError_ = tr("Baza ochilmagan.");
        return false;
    }
    // Hammasi bitta tranzaksiyada: biror qadam xato bersa — eski ro'yxat aslicha qoladi.
    QSqlDatabase d = db(connection_);
    if (!d.transaction()) {
        lastError_ = d.lastError().text();
        return false;
    }
    bool ok = exec(QStringLiteral("DELETE FROM quick_links"));
    QSqlQuery q(d);
    ok = ok && q.prepare(QStringLiteral("INSERT INTO quick_links(pos,title,url) VALUES(?,?,?)"));
    for (int i = 0; ok && i < links.size(); ++i) {
        if (quickLinkFailAt_ == i) {   // faqat sinovlar uchun: shu o'rinda yozish rad etiladi
            lastError_ = QStringLiteral("test: rad etildi");
            ok = false;
            break;
        }
        q.addBindValue(i);
        q.addBindValue(links[i].title);
        q.addBindValue(links[i].url);
        if (!q.exec()) {
            lastError_ = q.lastError().text();
            ok = false;
        }
    }
    if (ok && !d.commit()) {
        lastError_ = d.lastError().text();
        ok = false;
    }
    if (!ok) {
        d.rollback();
        return false;
    }
    emit quickLinksChanged();
    return true;
}

} // namespace robin
