// Graphics — Robin sahifalarni video kartada (GPU) chizishi uchun ishga tushish sozlamalari.
//
// Chromium ba'zi video karta drayverlarini «ishonchsiz ro'yxat»ga kiritib, sahifani protsessorda
// chizadi: shunda aylantirish sekinlashadi. «Avtomatik» rejimda Robin video kartani shu ro'yxatga
// qaramay yoqadi. Agar shu bilan Robin ochilmay qolsa (drayver haqiqatan buzuq bo'lsa), keyingi
// safar o'zi Chromium'ning odatiy tanloviga qaytadi — foydalanuvchi hech narsa qilmasa ham.
#pragma once

#include <QString>
#include <QStringList>

namespace robin::graphics {

enum class Mode {
    Avtomatik,   // video karta, ro'yxatga qaramay (tavsiya)
    OpenGL,      // muqobil chizish usuli: Qt va Chromium OpenGL orqali
    Ochiq        // video kartasiz, faqat protsessor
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
Plan plan(Mode mode, bool fallback);

// QApplication yaratilishidan OLDIN chaqiriladi: sozlamani o'qiydi, avvalgi ishga tushish
// muvaffaqiyatsiz bo'lsa zaxira yo'lga o'tadi, muhit o'zgaruvchilarini o'rnatadi.
void applyBeforeApp();

// Birinchi veb sahifa ekranda ko'rsatilgach chaqiriladi: bir necha soniyadan keyin
// «video karta bilan hammasi joyida» deb belgilaydi (faqat birinchi marta ishlaydi).
void noteWebPageShown();
// Robin odatdagidek yopilmoqda: sahifa chizilgan bo'lsa, video karta yo'li ishladi deb belgilaydi.
void noteCleanExit();

// Hozirgi ishga tushishda qo'llangan rejim (Sozlamalar sahifasida ko'rsatish uchun).
QString activeDescription();

} // namespace robin::graphics
