// CaptureRules — Alt+C (hududdan olish) uchun sof C++ qoidalar: matnni tartiblash, rang yozuvi,
// jadvalni CSV/TSV va Excel (.xlsx) ko'rinishiga o'tkazish. Qt'ga bog'liq emas — core sinovlarida tekshiriladi.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace robin::capture {

using Table = std::vector<std::vector<std::string>>;

constexpr std::size_t kMaxTextChars = 200000;   // bitta hududdan olinadigan matn chegarasi
constexpr std::size_t kMaxRows = 5000;
constexpr std::size_t kMaxCols = 200;
constexpr std::size_t kMaxCellChars = 32767;   // Excel katak chegarasi

// Matn: qator oxiridagi bo'shliqlar olinadi, bo'linmas bo'shliq oddiy bo'shliqqa aylanadi,
// ketma-ket bo'sh qatorlar bittaga tushadi, boshi va oxiridagi bo'sh qatorlar olinadi.
// Qator boshidagi chekinish (kod uchun muhim) saqlanadi. Tab o'zgarmaydi.
std::string cleanTextBlock(const std::string& utf8, std::size_t maxChars = kMaxTextChars);

// Rang yozuvlari: "#2B6CB0" va "rgb(43, 108, 176)".
std::string hexColor(int r, int g, int b);
std::string rgbColor(int r, int g, int b);

// Jadval: kataklar tozalanadi (bir qatorga), qatorlar bir xil uzunlikka keltiriladi,
// butunlay bo'sh qator va ustunlar olib tashlanadi, chegaralar qo'llanadi.
Table normalizeTable(const Table& rows);

// Excel'da son sifatida yoziladigan qiymat: "-12", "3.5", "0.25". "007", "1e5", "12,5" — matn.
bool looksNumeric(const std::string& cell);

// CSV (UTF-8 BOM, CRLF, formula himoyasi) va TSV (nusxalash uchun; Excel'ga to'g'ridan qo'yiladi).
std::string tableCsv(const Table& rows);
std::string tableTsv(const Table& rows);

// Excel 2007+ (.xlsx) fayl baytlari: bitta varaq, matnlar inline, sonlar son. Formula hech qachon yozilmaydi.
std::string tableXlsx(const Table& rows, const std::string& sheetName = "Jadval");

// Hududdagi asosiy ranglar. Piksellar 0xAARRGGBB; shaffof (alpha < 128) piksellar hisobga olinmaydi.
// Yaqin ranglar bitta guruhga tushadi, guruh rangi — undagi piksellarning o'rtachasi.
// Natija ko'pidan oziga saralangan; ulushi 1% dan kam ranglar tashlanadi.
struct Swatch {
    int r = 0;
    int g = 0;
    int b = 0;
    std::size_t count = 0;
};
std::vector<Swatch> dominantColors(const std::vector<std::uint32_t>& argb, std::size_t maxColors = 5);

// H08: ekran (mantiqiy) koordinatasidan rasm pikseliga o'tish, kasrli masshtabda ham (125%, 150%).
// Nuqta — mantiqiy pikselning markazi tushgan rasm pikseli; chegaradan chiqmaydi.
int pixelAt(int logical, double dpr, int size);
// To'rtburchak — mantiqiy hududni to'liq qoplaydigan piksellar: chap/yuqori pastga, o'ng/past yuqoriga yaxlitlanadi.
// Qism piksellar o'lchamini alohida yaxlitlash kabi bir piksel siljish yoki kesilish bo'lmaydi.
struct PixelRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};
PixelRect pixelRect(int x, int y, int w, int h, double dpr, int imageW, int imageH);

// Yordamchilar (sinov uchun ochiq).
std::uint32_t crc32(const std::string& data);
std::string xmlEscape(const std::string& utf8);
std::string columnName(std::size_t index);   // 0 → A, 25 → Z, 26 → AA

} // namespace robin::capture
