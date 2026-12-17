// CaptureScript — Alt+C uchun sahifa skripti (ApplicationWorld'da, sahifa ko'rmaydi, DOM o'zgarmaydi).
//   collect(x, y, w, h): foydalanuvchi belgilagan hudud (CSS piksellarda, ko'rinadigan oyna bo'yicha)
//   ichidagi KO'RINADIGAN matnni oladi:
//     • kod bloklarining (pre) qatorlari va chekinishi saqlanadi;
//     • formula (MathML, KaTeX, MathJax) LaTeX ko'rinishida olinadi;
//     • jadval qatorlari alohida beriladi (CSV/Excel uchun);
//     • forma maydonlari, tahrirlanadigan bloklar, yashirin, xiralashtirilgan yoki ustidan
//       yopilgan (masalan, pullik maqola pardasi) matn OLINMAYDI — faqat soni aytiladi;
//     • sahifada parol maydoni bo'lsa — butunlay rad etiladi.
//   Natija JSON matn: {ok, why, text, code, latex[], tables[], fields[[x,y,w,h]], media, skipped{}}.
#pragma once

#include <QString>

namespace robin::capturescript {

QString collect(double x, double y, double w, double h);

} // namespace robin::capturescript
