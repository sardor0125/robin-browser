// DictScript — shaxsiy lug'at uchun sahifa skriptlari (ApplicationWorld'da, sahifa ko'rmaydi).
//   • selection(): belgilangan matn, u turgan gap (kontekst) va sahifa tili. Forma maydoni,
//     tahrirlanadigan blok yoki parol ichidagi belgilash rad etiladi.
//   • pageText(): sahifaning ko'rinadigan matni (forma qiymatlarisiz) — lug'at so'zlarini
//     qidirish uchun. Sahifaga hech narsa yozilmaydi, DOM o'zgarmaydi.
#pragma once

#include <QString>

namespace robin::dictscript {

QString selection();
QString pageText();

} // namespace robin::dictscript
