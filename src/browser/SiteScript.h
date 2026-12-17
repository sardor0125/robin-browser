// SiteScript — «Saytni moslash» uchun sahifa ichidagi skriptlar (ApplicationWorld'da ishlaydi,
// sahifaning o'z skriptlari ularni ko'rmaydi va o'zgartira olmaydi).
//
//   • Qo'llash dvigateli: qoidalar bo'yicha elementlarga belgi (data-robin-ss) qo'yadi va bitta
//     <style> orqali yashiradi, rang beradi yoki ajratadi. Bloklar faqat textContent bilan
//     yaratiladi — HTML, havola yoki skript qo'yilmaydi. Hech bir element o'chirilmaydi;
//     clear() hammasini asl holiga qaytaradi.
//   • Xavfsizlik: kirish, parol, to'lov, rozilik (cookie), ruxsat va sayt oynalari, CAPTCHA va
//     sahifani to'sib turgan katta qatlamlar (pulli kirish cheklovi bo'lishi mumkin) hech qachon
//     o'zgartirilmaydi — import qilingan qoida bo'lsa ham.
//   • Dinamik sahifa: o'zgarishlar 500 ms ga yig'ilib tekshiriladi, bir sahifada ko'pi bilan
//     30 marta qayta qo'llanadi.
//   • Tahrir rejimi: sichqoncha ostidagi element ko'k ramka bilan, tanlangani sariq ramka bilan
//     ko'rsatiladi; bosish sahifaga yetib bormaydi (havola ochilmaydi); Esc — chiqish.
#pragma once

#include <QString>

namespace robin::sitescript {

// Profilga o'rnatiladigan boshlang'ich skript: mapJson — {domen: [qoidalar]}.
QString boot(const QString& mapJson);
// Joriy sahifaga berilgan qoidalarni darhol qo'llash (oldindan ko'rish). Natija: JSON
// {applied, skipped, missing, reasons:[...]}.
QString apply(const QString& rulesJson);
QString clear();

QString pickerInstall();
QString pickerPoll();            // JSON massiv: [{path,label,reason}] yoki [{cancel:true}]
QString pickerParent();          // tanlovni ota blokka kengaytirish (natija pickerPoll orqali)
QString pickerCleanup();

} // namespace robin::sitescript
