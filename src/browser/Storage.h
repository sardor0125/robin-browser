// Storage — doimiy ma'lumotlar (SQLite, QSQLITE drayveri).
//   visits      — barcha odatiy tashriflar jurnali (varaq tarixidan alohida)
//   bookmarks   — xatcho'plar va papkalar
//   quick_links — yangi varaqdagi tezkor havolalar
//   live_items  — «Jonli bosh sahifa» qiymatlari (LiveStore orqali)
// Barcha so'rovlar parametrli. Sxema versiyasi PRAGMA user_version da saqlanadi.
// Maxfiy oyna bu klassga umuman yozmaydi (ProfileManager tekshiradi).
#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

#include <optional>

namespace robin {

struct Visit {
    qint64 id = 0;
    QString url;
    QString title;
    QDateTime when;
};

struct Bookmark {
    qint64 id = 0;
    QString title;
    QString url;
    QString folder;
    QDateTime created;
};

struct QuickLink {
    QString title;
    QString url;
};

class Storage : public QObject {
    Q_OBJECT
public:
    static Storage& instance();
    // B06: sarlavha qidiruv kaliti — kichik harf (Unicode, kirill ham), tutuq belgilari yo'q.
    static QString searchKey(const QString& text);

    // `path` bo'sh bo'lsa profil papkasidagi robin.sqlite ochiladi.
    bool open(const QString& path = {});
    bool isOpen() const { return open_; }
    QString lastError() const { return lastError_; }
    int schemaVersion() const;
    QString connectionName() const { return connection_; }

    // Tashriflar
    qint64 addVisit(const QString& url, const QString& title);
    void updateVisitTitle(qint64 id, const QString& title);
    QList<Visit> visits(const QString& filter = {}, const QDateTime& from = {}, const QDateTime& to = {},
                        int limit = 500) const;
    QList<Visit> suggestions(const QString& text, int limit = 6) const;
    bool removeVisit(qint64 id);
    // Qaytadi: o'chirilgan yozuvlar soni yoki -1 (xato, lastError()).
    int clearVisits(const QDateTime& from = {}, const QDateTime& to = {});
    int visitCount() const;

    // Xatcho'plar
    qint64 addBookmark(const QString& title, const QString& url, const QString& folder = {});
    bool updateBookmark(const Bookmark& b);
    bool removeBookmark(qint64 id);
    QList<Bookmark> bookmarks(const QString& filter = {}) const;
    std::optional<Bookmark> bookmarkForUrl(const QString& url) const;
    QStringList folders() const;

    // Tezkor havolalar (tartib bilan)
    QList<QuickLink> quickLinks() const;
    // Hammasi saqlansa true; xato bo'lsa eski ro'yxat aslicha qoladi (lastError() — sabab).
    bool setQuickLinks(const QList<QuickLink>& links);

    QString path() const { return path_; }
    // Faqat sinovlar uchun: setQuickLinks shu o'rindagi yozuvni rad etadi (-1 — o'chiq).
    void setQuickLinkFailAtForTest(int pos) { quickLinkFailAt_ = pos; }

signals:
    void visitsChanged();
    void bookmarksChanged();
    void quickLinksChanged();
    void statusChanged();   // baza ochildi yoki ochilmadi

private:
    Storage() = default;
    bool migrate();
    bool exec(const QString& sql);

    bool open_ = false;
    QString lastError_;
    QString path_;
    int quickLinkFailAt_ = -1;
    QString connection_ = QStringLiteral("robin-main");
};

} // namespace robin
