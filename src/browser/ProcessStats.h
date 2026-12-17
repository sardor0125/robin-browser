// ProcessStats — Robin o'zi qancha xotira ishlatayotganini va qancha tez ochilganini o'lchaydi.
// Hech narsa tashqariga yuborilmaydi: faqat Sozlamalar sahifasida ko'rsatish uchun.
#pragma once

#include <QtGlobal>

namespace robin {

struct MemoryUsage {
    qint64 bytes = 0;      // Robin + uning sahifa jarayonlari (Windows: shaxsiy xotira, Linux: RSS)
    int processes = 0;     // jami jarayonlar soni (Robin o'zi ham kiradi)
    bool ok = false;
};

class ProcessStats {
public:
    // main() boshida chaqiriladi.
    static void markStart();
    // Birinchi oyna ekranda ko'ringanda chaqiriladi (faqat birinchi marta hisoblanadi).
    static void markFirstWindowShown();
    // Ishga tushish vaqti, ms (hali o'lchanmagan bo'lsa -1).
    static qint64 startupMs();

    static MemoryUsage memory();

    // Butun kompyuter xotirasining band qismi, foizda (0–100). O'lchab bo'lmasa -1.
    static int systemMemoryLoad();
};

} // namespace robin
