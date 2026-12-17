// UrlInput — foydalanuvchi yozgan matnni manzilga yoki qidiruvga aylantiradi.
// Manzil satri va yangi varaq qidiruvi BIR XIL shu funksiyadan foydalanadi.
//
// Qoidalar:
//   * http/https/file/about/view-source sxemali to'liq manzil — o'zi ochiladi;
//     boshqa sxemalar (javascript:, data: va h.k.) qidiruv deb olinadi.
//   * chrome://gpu, chrome://version va boshqa bir nechta tekshiruv sahifasi to'g'ridan ochiladi.
//   * "example.com", "uz.wikipedia.org/wiki/X" — https:// qo'shiladi.
//   * "localhost", "localhost:8080", "127.0.0.1:3000", "[::1]:80" — http:// qo'shiladi.
//   * Ichki tarmoq manzillari (192.168.x.x, 10.x.x.x, nom.local, nom.lan,
//     bitta so'zli host:port) qidiruv tizimiga YUBORILMAYDI — to'g'ridan ochiladi.
//   * Qolgan hammasi — tanlangan qidiruv tizimida UTF-8 bo'yicha kodlangan so'rov.
#pragma once

#include <QString>
#include <QUrl>

namespace robin {

struct UrlInputResult {
    enum class Kind { Bosh, Manzil, Qidiruv };
    Kind kind = Kind::Bosh;
    QUrl url;
};

class UrlInput {
public:
    // `searchTemplate` — "%1" o'rniga kodlangan so'rov qo'yiladigan shablon.
    static UrlInputResult resolve(const QString& text, const QString& searchTemplate);

    // Faqat manzilga o'xshash bo'lsa (qidiruvsiz) — completer va sinovlar uchun.
    static bool looksLikeAddress(const QString& text);
    // B04: noaniq holat — "nom.zona" ko'rinishidagi bitta so'z, zona ro'yxatda yo'q (masalan
    // "example.design"). resolve() uni qidiruvga beradi, bu esa ochish uchun manzilni qaytaradi,
    // shunda takliflarda ikkalasi ham ko'rsatiladi. Noaniq bo'lmasa — bo'sh QUrl.
    static QUrl addressAlternative(const QString& text);
    static bool isPrivateHost(const QString& host);
    static bool isAllowedScheme(const QString& scheme);
    // chrome://gpu, chrome://version va boshqa bir nechta tekshiruv sahifasi.
    static bool isDiagnosticPage(const QUrl& url);

    // Manzil satrida ko'rsatish uchun: "https://" va oxirgi "/" olib tashlanmaydi,
    // lekin punycode domen o'qiladigan ko'rinishga keltiriladi.
    static QString display(const QUrl& url);
};

} // namespace robin
