// SiteStyleStore — «Saytni moslash» qoidalari va blok shablonlari (robin.sqlite, migratsiya 3).
//
//   • Har sayt (domen, «www.»siz) uchun qoidalar ro'yxati JSON ko'rinishida saqlanadi.
//   • Qoida faqat oldindan ma'lum amallardan biri: yashirish, rang, ajratish yoki xavfsiz blok
//     (eslatma, sarlavha, ajratgich) qo'shish. Skript, HTML, havola yoki URL saqlanmaydi.
//   • Eksport/import: «robin-site-style» formatidagi JSON, versiya 1. Import qattiq tekshiriladi;
//     noto'g'ri qoidalar tashlab yuboriladi va sababi ko'rsatiladi, foydalanuvchi oldindan
//     ko'rgandan keyingina qo'llanadi.
#pragma once

#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>

class QJsonObject;
class QUrl;

namespace robin {

struct SiteRule {
    QString action;      // hide | color | highlight | note | heading | divider
    QString selector;    // SiteRules::validSelector'dan o'tgan yo'l
    QString color;       // #rrggbb (faqat color uchun, ixtiyoriy)
    QString background;  // #rrggbb (faqat color uchun, ixtiyoriy)
    QString text;        // eslatma va sarlavha matni (oddiy matn)
    bool before = false; // blok elementdan oldin (true) yoki keyin (false)
    QString label;       // element tavsifi (foydalanuvchiga ko'rsatish uchun)

    bool operator==(const SiteRule& o) const;
    QJsonObject toJson() const;
    // Tekshirish: bo'sh satr — to'g'ri, aks holda sababi.
    QString validate() const;
    // «Yashirish: «Tavsiyalar» bloki» kabi o'qiladigan tavsif.
    QString describe() const;
    static SiteRule fromJson(const QJsonObject& o, QString* error);
};

struct SiteTemplate {
    qint64 id = 0;
    QString kind;   // note | heading
    QString text;
};

struct SiteImport {
    QList<QPair<QString, QList<SiteRule>>> sites;
    QList<SiteTemplate> templates;
    QStringList errors;     // tashlab yuborilgan qismlar va sabablari
    QString fatal;          // faylni umuman o'qib bo'lmadi
    int ruleCount() const;
    bool usable() const { return fatal.isEmpty() && (ruleCount() > 0 || !templates.isEmpty()); }
};

// Import natijasi: nechta qo'shildi, takror yoki chegara sabab rad etildi.
struct SiteImportResult {
    bool ok = false;
    QString error;
    int added = 0;
    int duplicate = 0;
    int rejected = 0;
    int addedTemplates = 0;
    int duplicateTemplates = 0;
    int rejectedTemplates = 0;
};

class SiteStyleStore : public QObject {
    Q_OBJECT
public:
    static SiteStyleStore& instance();

    QList<SiteRule> rules(const QString& domain) const;
    // Bo'sh ro'yxat — sayt o'chiriladi. false — saqlanmadi (lastError()), avvalgi holat qoladi.
    bool setRules(const QString& domain, const QList<SiteRule>& rules);
    bool clearDomain(const QString& domain);
    QList<QPair<QString, int>> summary() const;   // domen va qoidalar soni (alifbo tartibida)
    int siteCount() const;
    bool clearAll();                               // qoidalar ham, shablonlar ham (bitta tranzaksiyada)

    QList<SiteTemplate> templates() const;
    qint64 addTemplate(const QString& kind, const QString& text);   // takror bo'lsa — mavjudining id'si
    bool removeTemplate(qint64 id);

    QByteArray exportPackage() const;   // bo'sh — ombor ochilmagan
    static SiteImport parsePackage(const QByteArray& data);
    // Import: mavjud qoidalarga qo'shiladi (takrorlari tashlanadi), sayt boshiga 100 tagacha.
    // bitta tranzaksiyada yoziladi; sonlar faqat muvaffaqiyatli yakundan keyin to'g'ri.
    SiteImportResult applyImport(const SiteImport& imp);
    QString lastError() const { return lastError_; }
    void setFailWritesForTest(bool on) { failWrites_ = on; }

signals:
    void changed();

private:
    SiteStyleStore() = default;
    bool writeRules(const QString& domain, const QList<SiteRule>& rules);   // tranzaksiyasiz, signalsiz

    QString lastError_;
    bool failWrites_ = false;
};

// Manzildan saqlash kaliti (domen). Internet sahifasi bo'lmasa — bo'sh.
QString siteDomain(const QUrl& url);

} // namespace robin
