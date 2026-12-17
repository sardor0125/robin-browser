// KidsRules — «Bolalar bo'limi»ning asosiy qoidalari. Sof C++20, Qt'ga bog'liq emas,
// shuning uchun yadro sinovlarida (tests/core) tekshiriladi.
//
//   1. Ruxsat etilgan saytlar ro'yxati: bola faqat shu saytlarni (va ularning
//      subdomenlarini) ocha oladi. Masalan "scratch.mit.edu" ruxsat etilsa,
//      "scratch.mit.edu/projects" ochiladi, "mit.edu" esa yo'q.
//   2. Xavfsiz qidiruv: Google, Bing va DuckDuckGo so'rovlariga majburiy
//      «xavfsiz qidiruv» belgisi qo'shiladi; YouTube'ga «cheklangan rejim» sarlavhasi.
//   3. Kunlik vaqt: bugun qancha ishlatilgani, qancha qolgani, yangi kun boshlanishi.
//
// Hech narsa internetga yuborilmaydi: hammasi kompyuterning o'zida hisoblanadi.
#pragma once

#include <string>
#include <vector>

namespace robin::kids {

// ---------------------------------------------------------------- 1. Saytlar ro'yxati

// Foydalanuvchi yozgan manzildan toza domen: "https://www.Scratch.MIT.edu/x" -> "scratch.mit.edu".
// "www." olib tashlanadi. Yaroqsiz bo'lsa bo'sh satr qaytadi.
std::string normalizeDomain(const std::string& input);

// host ro'yxatdagi domenlardan biriga tengmi yoki uning subdomenimi.
bool hostAllowed(const std::string& host, const std::vector<std::string>& allowed);

// Ruxsatli sahifa ichiga joylangan yordamchi freymlar (masalan YouTube video pleyeri,
// "men robot emasman" tekshiruvi). Ular faqat sahifa ICHIDA ochiladi — bola ularga alohida o'ta olmaydi.
bool helperFrameAllowed(const std::string& host);

// Boshlang'ich ro'yxat: bolalar uchun mo'ljallangan taniqli saytlar.
struct StarterSite {
    std::string domain;     // ro'yxatga yoziladigan domen
    std::string name;       // plitkadagi nom
    std::string about;      // qisqa o'zbekcha izoh
    std::string url;        // plitka bosilganda ochiladigan manzil
    std::string glyph;      // plitka belgisi: play, code, book, planet, search, star, paint, abc
};
const std::vector<StarterSite>& starterSites();
std::vector<std::string> starterDomains();

// ---------------------------------------------------------------- 2. Xavfsiz qidiruv

// So'rov manzilining query qismini xavfsiz qidiruvga majburlaydi.
// host va path — so'rov manzilidan; query — "?" belgisisiz.
// Qaytadi: o'zgargan query (o'zgartirish kerak bo'lmasa — bo'sh satr va changed=false).
struct SafeSearch {
    bool changed = false;
    std::string query;
};
SafeSearch enforceSafeSearch(const std::string& host, const std::string& path, const std::string& query);

// YouTube'ga "YouTube-Restrict: Strict" sarlavhasi kerakmi.
bool needsYoutubeRestrict(const std::string& host);

// ---------------------------------------------------------------- 3. Kunlik vaqt

// limitMinutes == 0 — vaqt cheklanmagan.
struct DayClock {
    int limitMinutes = 0;
    std::string day;        // "2026-12-17" ko'rinishida; boshqa kun kelsa hisob noldan boshlanadi
    int usedSeconds = 0;
};

// seconds soniya ishlatildi. today — bugungi sana. Yangi kun bo'lsa avval nollanadi.
void addUsage(DayClock& c, const std::string& today, int seconds);
// Bugun qolgan soniyalar. Cheklanmagan bo'lsa -1. Hech qachon manfiy emas.
int remainingSeconds(const DayClock& c, const std::string& today);
bool timeUp(const DayClock& c, const std::string& today);
// Oldingi va hozirgi qoldiq orasida "5 daqiqa qoldi" chegarasi kesib o'tildimi.
bool crossedWarning(int beforeSeconds, int afterSeconds, int warnSeconds = 5 * 60);
// Foydalanuvchiga: "1 soat 20 daqiqa", "15 daqiqa", "1 daqiqadan kam".
std::string remainingText(int seconds);

} // namespace robin::kids
