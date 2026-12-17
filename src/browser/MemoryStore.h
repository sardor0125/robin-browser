// MemoryStore — «Brauzer xotirasi» bazasi (alohida memory.sqlite fayli, faqat shu qurilmada).
//   sites   — foydalanuvchi ruxsat bergan saytlar (faqat shulardagi sahifalar indekslanadi)
//   pages   — eslab qolingan sahifa/PDF/video: manzil, sarlavha, oxirgi o'qilgan joy
//   chunks  — matn parchalari (SQLite FTS5 bo'lsa — to'liq matnli qidiruv, aks holda oddiy LIKE)
//   groups  — saqlangan ish guruhlari (varaqlar ro'yxati)
// Maxfiy oyna bu klassga umuman yozmaydi. To'liq o'chirish — barcha jadvallar tozalanadi va fayl siqiladi.
#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>

#include <functional>
#include <QString>
#include <QStringList>

#include <optional>

namespace robin {

struct MemoryChunk {
    QString body;
    qint64 loc = -1;   // PDF beti (1 dan) yoki video soniyasi; oddiy sahifada -1
};

enum class MemoryKind { Sahifa, Pdf, Video };

struct MemoryHit {
    qint64 pageId = 0;
    QString url;
    QString title;
    QString site;
    MemoryKind kind = MemoryKind::Sahifa;
    QString body;       // topilgan parchaning to'liq matni (joyni topish uchun)
    qint64 loc = -1;
    QString snippet;    // ko'rsatiladigan qisqa parcha
    int hitStart = -1;
    int hitLength = 0;
    QDateTime saved;
};

struct MemoryPlace {
    QString anchor;     // oxirgi o'qilgan xatboshining boshi
    double fraction = 0;
    qint64 loc = -1;    // PDF beti / video soniyasi
    QDateTime when;
};

struct MemoryPageInfo {
    qint64 id = 0;
    QString url;
    QString title;
    QString site;
    MemoryKind kind = MemoryKind::Sahifa;
    QDateTime saved;
    qint64 bytes = 0;
    std::optional<MemoryPlace> place;
};

struct MemoryGroupTab {
    QString url;
    QString title;
};

struct MemoryGroup {
    qint64 id = 0;
    QString name;
    QDateTime saved;
    QList<MemoryGroupTab> tabs;
};

class MemoryStore : public QObject {
    Q_OBJECT
public:
    static MemoryStore& instance();

    // `path` bo'sh bo'lsa profil papkasidagi memory.sqlite ochiladi.
    bool open(const QString& path = {});
    void close();
    bool isOpen() const { return open_; }
    bool hasFullText() const { return fts_; }
    QString lastError() const { return lastError_; }

    // Ruxsat berilgan saytlar
    bool isSiteAllowed(const QString& site) const;
    void allowSite(const QString& site);
    bool removeSite(const QString& site);   // shu saytning barcha sahifalari ham o'chiriladi
    QStringList sites() const;

    // Indekslash: shu manzildagi eski parchalar almashtiriladi. Qaytadi: sahifa id (0 — xato).
    qint64 indexPage(const QString& url, const QString& title, MemoryKind kind, const QList<MemoryChunk>& chunks);
    QList<MemoryHit> search(const QString& query, int limit = 40) const;
    // F06: qidiruv alohida oqimda, alohida ulanishda bajariladi — katta arxivda ham oyna qotmaydi.
    // Natija ctx'ning oqimida done(...) orqali keladi (ctx o'chgan bo'lsa — chaqirilmaydi).
    void searchAsync(const QString& query, int limit, QObject* ctx,
                     std::function<void(const QList<MemoryHit>&)> done) const;

    void savePlace(const QString& url, const MemoryPlace& place);
    std::optional<MemoryPlace> place(const QString& url) const;
    bool hasPage(const QString& url) const;

    QList<MemoryPageInfo> pages(int limit = 200) const;   // eng yangisi birinchi
    bool removePage(qint64 id);
    int pageCount() const;
    qint64 sizeBytes() const;        // bazadagi matn hajmi (taxminiy, baytda)
    // Hammasi bitta tranzaksiyada o'chadi; false — hech narsa o'chmadi (lastError()).
    bool clearAll();
    bool lastClearVacuumed() const { return vacuumed_; }   // disk fayli ham siqildimi
    bool hasAnyData() const;          // sahifa, guruh yoki ruxsatli sayt bormi
    // Har tozalash/o'chirishda oshadi: kechikkan saqlash ishlari shu bilan eskirganini biladi.
    quint64 generation() const { return generation_; }
    void bumpGeneration() { ++generation_; }
    // Saqlash muddati bo'yicha eskirish chegarasi (soniyada; 0 — cheksiz).
    static qint64 expiryCutoff(const QDateTime& now);
    // Saqlash muddati va hajm chegarasi (Settings) bo'yicha eskilarini o'chiradi. Qaytadi: nechta o'chdi.
    int prune(const QDateTime& now = QDateTime::currentDateTime());

    // Ish guruhlari
    qint64 saveGroup(const QString& name, const QList<MemoryGroupTab>& tabs);
    QList<MemoryGroup> groups() const;
    void removeGroup(qint64 id);

signals:
    void changed();

private:
    MemoryStore() = default;
    bool migrate();
    bool exec(const QString& sql);
    bool deleteChunks(qint64 pageId);

    bool open_ = false;
    bool fts_ = false;
    QString lastError_;
    QString connection_ = QStringLiteral("robin-memory");
    QString file_;
    quint64 generation_ = 0;
    bool vacuumed_ = false;
};

QString memoryKindName(MemoryKind k);

} // namespace robin
