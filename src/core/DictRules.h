// DictRules — «Tildan mustaqil o'qish»: shaxsiy lug'at qoidalari. Sof C++ (Qt'siz), yadro
// sinovlarida tekshiriladi.
//   • So'z yoki ibora: oddiy matn, chetidagi tinish belgilari olib tashlanadi, 6 so'z va 80
//     belgigacha. Apostrof turlari (’ ʻ ʼ ‘ `) bitta «'» ga keltiriladi — «o‘qish» va «o'qish»
//     bitta so'z hisoblanadi.
//   • Daraja: yangi / o'rganyapman / bilaman (foydalanuvchining o'zi belgilaydi).
//   • CSV: Excel'da ochiladigan eksport/import. «=», «+», «-», «@» bilan boshlangan katakka
//     oldidan «'» qo'yiladi — jadval dasturi uni formula deb bajarmasin.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace robin::dict {

constexpr std::size_t kMaxWordChars = 80;
constexpr std::size_t kMaxPhraseWords = 6;
constexpr std::size_t kMaxNoteChars = 500;
constexpr std::size_t kMaxContextChars = 300;
constexpr std::size_t kMaxEntries = 20000;
constexpr std::size_t kMaxImportRows = 5000;
constexpr std::size_t kMaxImportBytes = 2 * 1024 * 1024;

enum class Level { New = 0, Learning = 1, Known = 2 };

std::optional<Level> parseLevel(const std::string& s);   // "yangi", "organyapman", "bilaman"
const char* levelKey(Level l);                           // CSV va saqlash uchun

// Apostrof turlarini «'» ga keltirish (UTF-8).
std::string normalizeApostrophes(const std::string& utf8);
// So'z/ibora: boshqaruv belgilari va ortiqcha bo'shliqlar olib tashlanadi, apostroflar
// keltiriladi, chetidagi tinish belgilari va qo'shtirnoqlar kesiladi. Uzun bo'lsa —
// bo'sh satr qaytmaydi, balki kesilmaydi: tekshiruvni wordProblem() qiladi.
std::string cleanWord(const std::string& utf8);
// Izoh uchun: qatorlar saqlanadi, har qator ichidagi bo'shliqlar tozalanadi, ketma-ket bo'sh qatorlar bittaga tushadi.
std::string cleanNote(const std::string& utf8, std::size_t maxChars = kMaxNoteChars);
std::size_t wordCount(const std::string& cleaned);
std::size_t charCount(const std::string& utf8);   // UTF-8 kod nuqtalari
// Bo'sh satr — so'z yaroqli; aks holda foydalanuvchiga ko'rsatiladigan sabab.
std::string wordProblem(const std::string& cleaned);
// Til belgisi (masalan «en», «uz-Latn»): faqat harf, raqam va «-», 2..20 belgi. Aks holda bo'sh.
std::string cleanLang(const std::string& s);

// CSV
std::string csvField(const std::string& value);   // qo'shtirnoq, formula himoyasi
std::string csvLine(const std::vector<std::string>& fields);
// CSV'ni qatorlarga ajratish (RFC 4180: qo'shtirnoq ichida vergul, «""», qator uzilishi).
// Boshidagi UTF-8 BOM tashlanadi. Xato bo'lsa (yopilmagan qo'shtirnoq) — nullopt.
std::optional<std::vector<std::vector<std::string>>> parseCsv(const std::string& data);
// Importda: eksportda qo'yilgan himoya «'» ni olib tashlash. reversible (2-format, csvField yozgani):
// boshidagi bitta «'» doim olinadi; aks holda (eski 1-format) faqat formula belgisi oldidagisi.
std::string uncsvField(const std::string& value, bool reversible = true);

} // namespace robin::dict
