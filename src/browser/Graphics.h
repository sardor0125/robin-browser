// Graphics — Robin sahifalarni video kartada (GPU) chizishi uchun ishga tushish sozlamalari.
//
// «Avtomatik» rejimda Chromium o'zi qaror qiladi: qaysi video karta drayveri ishonchli ekanini
// u biladi, Robin hech narsani majburlamaydi.
// Chromium ba'zi drayverlarni «ishonchsiz ro'yxat»ga kiritib, sahifani protsessorda chizadi: shunda
// aylantirish sekinlashishi mumkin. Buning uchun alohida «Video kartani majburlash» rejimi bor:
// u kartani shu ro'yxatga qaramay yoqadi. Agar shu bilan Robin ochilmay qolsa (drayver haqiqatan
// buzuq bo'lsa), keyingi safar o'zi Chromium'ning odatiy tanloviga qaytadi.
#pragma once

#include <QString>
#include <QStringList>

namespace robin::graphics {

enum class Mode {
    Avtomatik,   // Chromium o'zi tanlaydi (tavsiya)
    OpenGL,      // muqobil chizish usuli: Qt va Chromium OpenGL orqali
    Ochiq,       // video kartasiz, faqat protsessor
    Majburiy     // video karta, Chromium ro'yxatiga qaramay (zaxira yo'li bilan)
};

Mode modeFromKey(const QString& key);
QString keyOf(Mode m);

struct Plan {
    QStringList chromiumFlags;   // QTWEBENGINE_CHROMIUM_FLAGS ga qo'shiladi
    bool openGL = false;         // Qt chizish usulini OpenGL'ga o'tkazish
    bool needsProbe = false;     // bu ishga tushish «sinov» sifatida belgilanadi
};

// Sof funksiya (sinovlar uchun): rejim va avvalgi ishga tushish natijasidan reja tuzadi.
// fallback = avvalgi safar video kartani majburlab yoqish bilan Robin to'liq ochilmagan.
// Faqat Majburiy va OpenGL rejimlari video kartani majburlaydi va «sinov» sifatida belgilanadi.
Plan plan(Mode mode, bool fallback);

// QApplication yaratilishidan OLDIN chaqiriladi: sozlamani o'qiydi, avvalgi ishga tushish
// muvaffaqiyatsiz bo'lsa zaxira yo'lga o'tadi, muhit o'zgaruvchilarini o'rnatadi.
void applyBeforeApp();

// Birinchi veb sahifa ekranda ko'rsatilgach chaqiriladi: bir necha soniyadan keyin
// «video karta bilan hammasi joyida» deb belgilaydi (faqat birinchi marta ishlaydi).
void noteWebPageShown();
// Robin odatdagidek yopilmoqda: sahifa chizilgan bo'lsa, video karta yo'li ishladi deb belgilaydi.
void noteCleanExit();

// Hozirgi ishga tushishda qo'llangan yo'l (Sozlamalar sahifasida ko'rsatish uchun). Tanlangan rejim
// bilan amalda qo'llangan yo'l farq qilsa (masalan, zaxira yo'l), shuni aytadi.
QString activeDescription();
// Matn kaliti: "auto", "force", "force-fallback", "opengl", "opengl-fallback", "off" yoki bo'sh.
QString activeKey();

} // namespace robin::graphics
