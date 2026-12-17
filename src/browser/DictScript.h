// DictScript — shaxsiy lug'at uchun sahifa skriptlari (ApplicationWorld'da, sahifa ko'rmaydi).
//   • selection(): belgilangan matn, u turgan gap (kontekst) va sahifa tili. Forma maydoni,
//     tahrirlanadigan blok yoki parol ichidagi belgilash rad etiladi.
//   • pageText(): sahifaning ko'rinadigan matni (forma qiymatlarisiz) — lug'at so'zlarini
//     qidirish uchun. Sahifaga hech narsa yozilmaydi, DOM o'zgarmaydi.
#pragma once

#include <QString>

namespace robin::dictscript {

QString selection();
// H01: sahifa matnidan shuncha belgi tekshiriladi. Skript chegaradan bitta ortiq belgi qaytaradi —
// shunda matn to'liq tekshirilmaganini bilish mumkin (isTruncated).
constexpr int kPageTextLimit = 1000000;
QString pageText();
inline bool isTruncated(const QString& text) { return text.size() > kPageTextLimit; }

} // namespace robin::dictscript
