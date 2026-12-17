// DictionaryStore — shaxsiy lug'at (robin.sqlite, migratsiya 4). B bosqichi: «Tildan mustaqil o'qish».
//
//   • So'z/ibora, foydalanuvchining o'z izohi, daraja (yangi / o'rganyapman / bilaman), so'z
//     uchragan gap (kontekst), sahifa tili va manba (faqat sxema+xost+yo'l, so'rov qismisiz).
//   • Kalit: apostroflari keltirilgan, harf katta-kichikligidan qat'i nazar — «Robin» va «robin»
//     bitta yozuv.
//   • Hammasi shu kompyuterda. Tarjima xizmati yoki model ishlatilmaydi.
//   • CSV eksport/import (Excel'da ochiladi). Import oldindan tekshiriladi: lug'atda bor so'zlar
//     o'zgartirilmaydi, noto'g'ri qatorlar sababi bilan ko'rsatiladi.
#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>

#include <optional>

class QUrl;

namespace robin {

struct DictEntry {
    qint64 id = 0;
    QString word;
    QString note;
    QString context;
    QString lang;
    int level = 0;   // dict::Level
    QString source;  // https://sayt/yo'l
    QDateTime added;
    QDateTime updated;
};

struct DictImport {
    QList<DictEntry> entries;   // qo'shiladigan yangi so'zlar
    int existing = 0;           // lug'atda bor — o'tkazib yuboriladi
    QStringList errors;         // noto'g'ri qatorlar
    QString fatal;              // faylni umuman o'qib bo'lmadi
    bool usable() const { return fatal.isEmpty() && !entries.isEmpty(); }
};

struct DictMatch {
    DictEntry entry;
    int count = 0;   // sahifada necha marta uchradi
};

class DictionaryStore : public QObject {
    Q_OBJECT
public:
    static DictionaryStore& instance();

    // Qidiruv kaliti: apostroflar keltirilgan, bo'shliqlar ixchamlangan, harflar «katlangan».
    static QString wordKey(const QString& word);
    // Foydalanuvchiga ko'rsatiladigan tozalangan so'z (chetidagi tinish belgilarisiz).
    static QString cleanWord(const QString& text);
    // Bo'sh — yaroqli; aks holda sabab.
    static QString wordProblem(const QString& cleaned);
    // Manba manzili: faqat http(s), so'rov va # qismisiz. Aks holda bo'sh.
    static QString sourceOf(const QUrl& url);
    static QString levelName(int level);

    std::optional<DictEntry> find(const QString& word) const;
    std::optional<DictEntry> entry(qint64 id) const;
    // Yangi so'z qo'shish yoki mavjudini yangilash (kalit bo'yicha). Qaytadi: id, xato bo'lsa 0.
    qint64 save(const DictEntry& e, QString* error = nullptr);
    bool setLevel(qint64 id, int level);
    bool remove(qint64 id);
    void clearAll();

    // filter — so'z, izoh yoki kontekst bo'yicha; level < 0 — hammasi. Eng yangisi birinchi.
    QList<DictEntry> list(const QString& filter = {}, int level = -1, int limit = 500) const;
    int count(int level = -1) const;
    // Takrorlash navbati: «Yangi» va «O'rganyapman» so'zlar, eng uzoq ko'rilmagani birinchi.
    QList<DictEntry> reviewQueue(int limit = 20) const;

    // Sahifa matnida lug'atdagi qaysi so'zlar uchraydi (ko'p uchraganlari birinchi).
    QList<DictMatch> matchText(const QString& text, int limit = 50) const;

    // Bo'sh natija — lug'atni o'qib bo'lmadi (error'da sabab); eski zaxira fayl ustiga yozilmasin (H04).
    QByteArray exportCsv(QString* error = nullptr) const;
    DictImport parseCsv(const QByteArray& data) const;
    // Qaytadi: qo'shilganlar soni; -1 — tranzaksiya yakunlanmadi, hech narsa qo'shilmadi (H04).
    int applyImport(const DictImport& imp);

signals:
    void changed();

private:
    DictionaryStore() = default;
};

} // namespace robin
