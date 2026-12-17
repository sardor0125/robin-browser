// LiveScript — «Jonli bosh sahifa» uchun sahifa ichidagi skriptlar (ApplicationWorld'da ishlaydi).
//   • Tanlash rejimi: sichqoncha ostidagi element belgilanadi, bosilganda uning manzili (CSS yo'li),
//     yonidagi yozuv (zaxira kalit), matni va jadval bo'lsa — qatorlari olinadi. Esc — bekor.
//     Forma maydonlari, tahrirlanadigan bloklar va parol maydoni bor sahifa tanlanmaydi.
//   • Olish: saqlangan yo'l bo'yicha elementni topib, matn yoki jadvalni qaytaradi; yo'l
//     ishlamasa — o'sha yozuv yonidagi elementni qidiradi.
// Sahifaga hech qanday doimiy o'zgarish kiritilmaydi: belgi va yo'riqnoma tanlov tugashi bilan olinadi.
#pragma once

#include <QString>

namespace robin::livescript {

QString pickerInstall();   // tanlash rejimini yoqadi
QString pickerPoll();      // natija: "" (hali yo'q), JSON {cancel:true} yoki {error:...} yoki tanlov
QString pickerCleanup();   // belgilar va tinglovchilarni olib tashlaydi
QString extract(const QString& selectorJson, bool table);   // natija: JSON {ok, text, rows, why}

} // namespace robin::livescript
