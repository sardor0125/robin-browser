// MemoryText — «Brauzer xotirasi» uchun matn yordamchilari (interfeyssiz, sinovlanadi).
//   normalize  — qidiruv uchun bir xil ko'rinish (kichik harf, o‘/g‘ tutuq belgilari olib tashlanadi)
//   stem       — o'zbekcha/inglizcha so'z oxirlarini yengil kesish («ranglari» → «rang»)
//   ftsQuery   — SQLite FTS5 so'rovi (har so'z o'zagi bilan boshlanadi)
//   snippet    — natijada ko'rsatiladigan parcha va topilgan joy
//   cleanUrl / isSensitiveUrl — maxfiy parametrlar va kirish/to'lov sahifalari indekslanmaydi
//   chunk      — uzun matnni gap chegarasida bo'laklash
//   prune      — saqlash muddati va hajm chegarasi bo'yicha o'chiriladiganlar
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace robin::memtext {

QString normalize(const QString& text);
QString stem(const QString& normalizedWord);
QStringList queryStems(const QString& userQuery);
// any=false — barcha so'zlar bo'lishi shart, any=true — istalgan biri.
QString ftsQuery(const QString& userQuery, bool any = false);

struct Snippet {
    QString text;
    int start = -1;   // text ichida topilgan joy (yo'q bo'lsa -1)
    int length = 0;
};
Snippet snippet(const QString& text, const QString& userQuery, int radius = 90);

QUrl cleanUrl(const QUrl& url);
bool isSensitiveUrl(const QUrl& url);
// Yuklangan sahifa eslab qolingan manzilning o'zimi (host katta-kichik harfsiz, oxirgi "/" farqsiz, so'rov bir xil).
bool samePage(const QUrl& loaded, const QString& target);
// Guruhdan qayta ochsa bo'ladigan manzil: yaroqli va faqat http, https yoki file.
bool canReopen(const QUrl& url);
// Sayt kaliti: host (www. siz), mahalliy fayllar uchun "file".
QString siteKey(const QUrl& url);

QStringList chunk(const QString& text, int maxLen = 900);

struct PageMeta {
    qint64 id = 0;
    QDateTime saved;
    qint64 bytes = 0;
};
// maxAgeDays <= 0 — muddat cheklanmagan; maxBytes <= 0 — hajm cheklanmagan.
QList<qint64> prune(const QList<PageMeta>& pages, const QDateTime& now, int maxAgeDays, qint64 maxBytes);

// Video vaqti: 65 → "1:05", 3725 → "1:02:05".
QString formatSeconds(qint64 seconds);

} // namespace robin::memtext
