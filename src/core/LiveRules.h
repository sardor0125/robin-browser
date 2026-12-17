// LiveRules — «Jonli bosh sahifa» qoidalari. Sof C++ (Qt'siz), yadro sinovlarida tekshiriladi.
//   • Matndan son/narxni ajratish: «12 500 so'm», «$1,299.99», «1.234,50 €», «−3,5%».
//   • Chegara: narx belgilangan qiymatdan tushganda (yoki oshganda) faqat bir marta xabar berish.
//   • Tekshiruv oralig'i: kamida 15 daqiqa, ko'pi bilan 24 soat; xatoda oraliq ikki baravar
//     uzayadi; server «keyinroq» (Retry-After) desa — undan oldin so'ralmaydi.
//   • Jadval: ikki holat orasida o'zgargan kataklar soni.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace robin::live {

constexpr int kMinIntervalMin = 15;
constexpr int kMaxIntervalMin = 24 * 60;

// Kasr belgisi: Auto — matndan aniqlanadi; Point — «1,299.50»; Comma — «1.299,50».
enum class DecimalMark { Auto, Point, Comma };

// Matndagi birinchi sonni qaytaradi (bo'shliq, NBSP, tor bo'shliq, vergul/nuqta ajratgichlari bilan).
// Auto: «0.125», «0,005» — kasr (bosh 0 dan keyingi ajratgich doim kasr); «1,299» / «12.500» — ming.
std::optional<double> parseNumber(const std::string& utf8, DecimalMark mark = DecimalMark::Auto);

// «1,299» yoki «1.250» kabi: bitta ajratgich, orqasida aynan 3 raqam — ming ham, kasr ham bo'lishi
// mumkin. Bunday qiymatda kasr belgisini foydalanuvchi tanlashi kerak.
bool ambiguousNumber(const std::string& utf8);

// Qiymat «son» sifatida kuzatilishi mumkinmi: qisqa matn, ichida aynan bitta son.
bool looksNumeric(const std::string& utf8);

struct Threshold {
    bool enabled = false;
    double limit = 0;
    bool below = true;   // true — «shu qiymatdan tushsa», false — «shu qiymatdan oshsa»
};

// Yangi qiymat chegaraga yetdimi va bu yangi hodisami (oldingi qiymat hali yetmagan edi).
bool thresholdCrossed(std::optional<double> before, double now, const Threshold& t);

// Foiz o'zgarish (before 0 bo'lsa — bo'sh).
std::optional<double> percentChange(double before, double now);

// Keyingi tekshiruvgacha soniyalar. failCount — ketma-ket xatolar soni, retryAfterSec — server
// so'ragan kutish (0 — so'ramagan).
std::int64_t nextDelaySec(int intervalMin, int failCount, std::int64_t retryAfterSec = 0);
int clampInterval(int intervalMin);

using Table = std::vector<std::vector<std::string>>;
// Qator/ustun soni farq qilsa, ortiqcha kataklar ham o'zgargan hisoblanadi.
int changedCells(const Table& before, const Table& now);

} // namespace robin::live
