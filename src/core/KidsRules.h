// KidsRules — «Bolalar bo'limi»ning asosiy qoidalari. Sof C++20, Qt'ga bog'liq emas,
// shuning uchun yadro sinovlarida (tests/core) tekshiriladi.
//
//   1. Ruxsat etilgan saytlar ro'yxati: bola faqat shu saytlarni (va ularning
//      subdomenlarini) ocha oladi. Masalan "scratch.mit.edu" ruxsat etilsa,
//      "scratch.mit.edu/projects" ochiladi, "mit.edu" esa yo'q.
//   2. Xavfsiz qidiruv: Google, Bing va DuckDuckGo so'rovlariga majburiy
//      «xavfsiz qidiruv» belgisi qo'shiladi; YouTube'ga «cheklangan rejim» sarlavhasi.
//      Oddiy YouTube, ijtimoiy tarmoqlar va umumiy qidiruv ro'yxatga qo'shilmaydi; reklama tarmoqlari yopiq.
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

// Bolalar ro'yxatiga qo'shib bo'lmaydigan umumiy saytlar: oddiy YouTube, ijtimoiy tarmoqlar,
// umumiy video saytlar va umumiy qidiruv tizimlari. Ularda kattalar uchun narsalar ham bor.
struct SiteCheck {
    enum class Kind { Ok, Replaced, Refused };
    Kind kind = Kind::Ok;
    std::string domain;     // Ok: o'zi; Replaced: bolalar varianti (masalan youtubekids.com); Refused: bo'sh
    std::string reason;     // Replaced/Refused bo'lsa — kattalarga qisqa o'zbekcha izoh
};
SiteCheck checkSite(const std::string& domain);
// Saqlangan ro'yxatni tozalaydi: umumiy saytlar olib tashlanadi yoki bolalar variantiga almashadi,
// takrorlar olib tashlanadi. Eski versiyada qo'shilgan "youtube.com" ham shu yerda tushib qoladi.
std::vector<std::string> sanitizeSites(const std::vector<std::string>& domains);

// Ruxsatli sahifa ICHIDAGI yordamchi freym (iframe) yuklanishi mumkinmi:
//   - YouTube faqat "/embed/" pleyeri (videoning o'zi, kanal yoki tavsiyalar sahifasi emas);
//   - "men robot emasman" tekshiruvi faqat "/recaptcha/" yo'lida;
//   - Kiddle qidiruv natijalari (cse.google.com) faqat Kiddle sahifasi ichida.
// firstPartyHost — yuqoridagi asosiy sahifaning hosti.
bool helperFrameAllowed(const std::string& host, const std::string& path, const std::string& firstPartyHost);

// Nomidan kattalar uchun ekani aniq ko'rinadigan sayt (porn, casino, bet ...). Bunday manzilga
// bolalar bo'limida hech qanday so'rov yuborilmaydi va u ro'yxatga ham qo'shilmaydi.
bool isAdultHost(const std::string& host);

// Reklama tarmog'i manzili: bolalar bo'limida bunday so'rovlar umuman yuborilmaydi.
bool isAdHost(const std::string& host);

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

// YouTube "/embed/" pleyeriga qo'shimcha belgilar: rel=0 (boshqa kanallarning videolari
// tavsiya qilinmaydi), iv_load_policy=3 (video ustidagi izohlar yo'q), modestbranding=1.
// Qaytadi: o'zgargan query yoki changed=false.
SafeSearch youtubeEmbedQuery(const std::string& host, const std::string& path, const std::string& query);
bool isYoutubeEmbed(const std::string& host, const std::string& path);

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
