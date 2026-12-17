#include "CaptureRules.h"

#include <algorithm>
#include <cmath>

#include "DictRules.h"
#include "SiteRules.h"

#include <algorithm>
#include <array>
#include <cstdio>

namespace robin::capture {

namespace {

// UTF-8 da kod nuqtasi chegarasini buzmasdan kesish.
std::string cutUtf8(const std::string& s, std::size_t maxChars)
{
    std::size_t chars = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if ((c & 0xC0) != 0x80) {
            if (chars == maxChars) {
                return s.substr(0, i);
            }
            ++chars;
        }
    }
    return s;
}

std::string replaceNbsp(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (static_cast<unsigned char>(s[i]) == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA0) {
            out += ' ';
            ++i;
        } else {
            out += s[i];
        }
    }
    return out;
}

void put16(std::string& o, std::uint16_t v)
{
    o += char(v & 0xFF);
    o += char((v >> 8) & 0xFF);
}

void put32(std::string& o, std::uint32_t v)
{
    for (int k = 0; k < 4; ++k) {
        o += char((v >> (8 * k)) & 0xFF);
    }
}

struct ZipEntry {
    std::string name;
    std::string data;
};

// Siqilmagan (stored) ZIP — .xlsx uchun yetarli va har qanday Excel/LibreOffice ochadi.
std::string zipStored(const std::vector<ZipEntry>& entries)
{
    std::string out;
    std::string central;
    const std::uint16_t dosTime = 0;
    const std::uint16_t dosDate = (0 << 9) | (1 << 5) | 1;   // 1980-01-01
    for (const ZipEntry& e : entries) {
        const std::uint32_t offset = std::uint32_t(out.size());
        const std::uint32_t crc = crc32(e.data);
        const std::uint32_t size = std::uint32_t(e.data.size());
        put32(out, 0x04034b50);
        put16(out, 20);       // kerakli versiya
        put16(out, 0x0800);   // nomlar UTF-8
        put16(out, 0);        // stored
        put16(out, dosTime);
        put16(out, dosDate);
        put32(out, crc);
        put32(out, size);
        put32(out, size);
        put16(out, std::uint16_t(e.name.size()));
        put16(out, 0);
        out += e.name;
        out += e.data;

        put32(central, 0x02014b50);
        put16(central, 20);
        put16(central, 20);
        put16(central, 0x0800);
        put16(central, 0);
        put16(central, dosTime);
        put16(central, dosDate);
        put32(central, crc);
        put32(central, size);
        put32(central, size);
        put16(central, std::uint16_t(e.name.size()));
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put32(central, 0);
        put32(central, offset);
        central += e.name;
    }
    const std::uint32_t cdOffset = std::uint32_t(out.size());
    out += central;
    put32(out, 0x06054b50);
    put16(out, 0);
    put16(out, 0);
    put16(out, std::uint16_t(entries.size()));
    put16(out, std::uint16_t(entries.size()));
    put32(out, std::uint32_t(central.size()));
    put32(out, cdOffset);
    put16(out, 0);
    return out;
}

std::string oneLineCell(const std::string& cell)
{
    return cutUtf8(site::cleanText(replaceNbsp(cell), kMaxCellChars), kMaxCellChars);
}

} // namespace

std::uint32_t crc32(const std::string& data)
{
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t c = 0xFFFFFFFFu;
    for (unsigned char ch : data) {
        c = table[(c ^ ch) & 0xFF] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

std::string cleanTextBlock(const std::string& utf8, std::size_t maxChars)
{
    // Qatorlarga ajratish (\r\n, \r, \n).
    std::vector<std::string> lines;
    std::string cur;
    const std::string src = replaceNbsp(utf8);
    for (std::size_t i = 0; i < src.size(); ++i) {
        const char c = src[i];
        if (c == '\r' || c == '\n') {
            if (c == '\r' && i + 1 < src.size() && src[i + 1] == '\n') {
                ++i;
            }
            lines.push_back(cur);
            cur.clear();
        } else if ((static_cast<unsigned char>(c) < 0x20 && c != '\t') || c == 0x7F) {
            continue;   // boshqaruv belgilari
        } else {
            cur += c;
        }
    }
    lines.push_back(cur);
    std::string out;
    bool blank = false;
    for (std::string& l : lines) {
        while (!l.empty() && (l.back() == ' ' || l.back() == '\t')) {
            l.pop_back();
        }
        if (l.empty()) {
            blank = !out.empty();
            continue;
        }
        if (!out.empty()) {
            out += blank ? "\n\n" : "\n";
        }
        blank = false;
        out += l;
    }
    return cutUtf8(out, maxChars);
}

std::string hexColor(int r, int g, int b)
{
    auto clamp = [](int v) { return std::clamp(v, 0, 255); };
    char buf[8];
    std::snprintf(buf, sizeof buf, "#%02X%02X%02X", clamp(r), clamp(g), clamp(b));
    return buf;
}

std::string rgbColor(int r, int g, int b)
{
    auto clamp = [](int v) { return std::clamp(v, 0, 255); };
    return "rgb(" + std::to_string(clamp(r)) + ", " + std::to_string(clamp(g)) + ", " + std::to_string(clamp(b)) + ")";
}

Table normalizeTable(const Table& rows)
{
    Table t;
    std::size_t cols = 0;
    for (const auto& r : rows) {
        if (t.size() >= kMaxRows) {
            break;
        }
        std::vector<std::string> row;
        for (std::size_t c = 0; c < r.size() && c < kMaxCols; ++c) {
            row.push_back(oneLineCell(r[c]));
        }
        const bool empty = std::all_of(row.begin(), row.end(), [](const std::string& s) { return s.empty(); });
        if (empty) {
            continue;
        }
        cols = std::max(cols, row.size());
        t.push_back(std::move(row));
    }
    for (auto& r : t) {
        r.resize(cols);
    }
    // Butunlay bo'sh ustunlar (o'ngdan chapga).
    for (std::size_t c = cols; c-- > 0;) {
        const bool empty = std::all_of(t.begin(), t.end(), [c](const std::vector<std::string>& r) { return r[c].empty(); });
        if (empty) {
            for (auto& r : t) {
                r.erase(r.begin() + std::ptrdiff_t(c));
            }
        }
    }
    return t;
}

bool looksNumeric(const std::string& cell)
{
    if (cell.empty() || cell.size() > 16) {
        return false;
    }
    std::size_t i = 0;
    if (cell[0] == '-') {
        i = 1;
    }
    const std::size_t intStart = i;
    while (i < cell.size() && cell[i] >= '0' && cell[i] <= '9') {
        ++i;
    }
    const std::size_t intLen = i - intStart;
    if (intLen == 0) {
        return false;
    }
    if (intLen > 1 && cell[intStart] == '0') {
        return false;   // "007" — kod yoki raqam satri, matn bo'lib qolsin
    }
    if (i == cell.size()) {
        return true;
    }
    if (cell[i] != '.') {
        return false;
    }
    ++i;
    const std::size_t fracStart = i;
    while (i < cell.size() && cell[i] >= '0' && cell[i] <= '9') {
        ++i;
    }
    return i == cell.size() && i > fracStart;
}

std::string tableCsv(const Table& rows)
{
    std::string out = "\xEF\xBB\xBF";
    for (const auto& r : rows) {
        std::vector<std::string> cells;
        for (const auto& c : r) {
            cells.push_back(c);
        }
        out += dict::csvLine(cells);
    }
    return out;
}

std::string tableTsv(const Table& rows)
{
    std::string out;
    for (const auto& r : rows) {
        for (std::size_t c = 0; c < r.size(); ++c) {
            if (c) {
                out += '\t';
            }
            for (char ch : r[c]) {
                out += (ch == '\t' || ch == '\n' || ch == '\r') ? ' ' : ch;
            }
        }
        out += "\r\n";
    }
    return out;
}

std::string xmlEscape(const std::string& utf8)
{
    std::string out;
    out.reserve(utf8.size());
    for (char c : utf8) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 && c != '\t' && c != '\n' && c != '\r') {
            continue;   // XML 1.0 da ruxsat etilmagan
        }
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c;
        }
    }
    return out;
}

std::string columnName(std::size_t index)
{
    std::string s;
    std::size_t n = index + 1;
    while (n > 0) {
        const std::size_t rem = (n - 1) % 26;
        s.insert(s.begin(), char('A' + rem));
        n = (n - 1) / 26;
    }
    return s;
}

std::string tableXlsx(const Table& rows, const std::string& sheetName)
{
    std::string sheet =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData>";
    for (std::size_t r = 0; r < rows.size(); ++r) {
        sheet += "<row r=\"" + std::to_string(r + 1) + "\">";
        for (std::size_t c = 0; c < rows[r].size(); ++c) {
            const std::string& v = rows[r][c];
            if (v.empty()) {
                continue;
            }
            const std::string ref = columnName(c) + std::to_string(r + 1);
            if (looksNumeric(v)) {
                sheet += "<c r=\"" + ref + "\"><v>" + v + "</v></c>";
            } else {
                sheet += "<c r=\"" + ref + "\" t=\"inlineStr\"><is><t xml:space=\"preserve\">" + xmlEscape(v) + "</t></is></c>";
            }
        }
        sheet += "</row>";
    }
    sheet += "</sheetData></worksheet>";

    std::string name = xmlEscape(sheetName.empty() ? std::string("Jadval") : cutUtf8(sheetName, 31));
    for (char& ch : name) {
        if (ch == '/' || ch == '\\' || ch == '?' || ch == '*' || ch == '[' || ch == ']' || ch == ':') {
            ch = ' ';
        }
    }
    const std::vector<ZipEntry> entries = {
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
         "</Types>"},
        {"_rels/.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
         "</Relationships>"},
        {"xl/workbook.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
         "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
         "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
         "<sheets><sheet name=\"" + name + "\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "</Relationships>"},
        {"xl/worksheets/sheet1.xml", sheet},
    };
    return zipStored(entries);
}

std::vector<Swatch> dominantColors(const std::vector<std::uint32_t>& argb, std::size_t maxColors)
{
    // 1-bosqich: 4 bitli (har kanalda 16 daraja) guruhlar, har birida yig'indi.
    struct Acc {
        std::uint64_t r = 0, g = 0, b = 0;
        std::size_t n = 0;
    };
    std::vector<Acc> bins(4096);
    std::size_t total = 0;
    for (const std::uint32_t p : argb) {
        if ((p >> 24) < 128) {
            continue;
        }
        const int r = int((p >> 16) & 0xFF), g = int((p >> 8) & 0xFF), b = int(p & 0xFF);
        Acc& a = bins[std::size_t((r >> 4) << 8 | (g >> 4) << 4 | (b >> 4))];
        a.r += std::uint64_t(r);
        a.g += std::uint64_t(g);
        a.b += std::uint64_t(b);
        ++a.n;
        ++total;
    }
    std::vector<Swatch> cand;
    for (const Acc& a : bins) {
        if (a.n > 0) {
            cand.push_back({int(a.r / a.n), int(a.g / a.n), int(a.b / a.n), a.n});
        }
    }
    std::sort(cand.begin(), cand.end(), [](const Swatch& x, const Swatch& y) { return x.count > y.count; });
    // 2-bosqich: bir-biriga juda yaqin guruhlarni birlashtiramiz (ko'zga bir xil ko'rinadi).
    std::vector<Swatch> out;
    for (const Swatch& c : cand) {
        bool merged = false;
        for (Swatch& o : out) {
            const int dr = o.r - c.r, dg = o.g - c.g, db = o.b - c.b;
            if (dr * dr + dg * dg + db * db <= 28 * 28) {
                const std::size_t n = o.count + c.count;
                o.r = int((std::uint64_t(o.r) * o.count + std::uint64_t(c.r) * c.count) / n);
                o.g = int((std::uint64_t(o.g) * o.count + std::uint64_t(c.g) * c.count) / n);
                o.b = int((std::uint64_t(o.b) * o.count + std::uint64_t(c.b) * c.count) / n);
                o.count = n;
                merged = true;
                break;
            }
        }
        if (!merged) {
            out.push_back(c);
        }
    }
    std::sort(out.begin(), out.end(), [](const Swatch& x, const Swatch& y) { return x.count > y.count; });
    std::vector<Swatch> res;
    for (const Swatch& o : out) {
        if (res.size() >= maxColors || o.count * 100 < total) {
            break;
        }
        res.push_back(o);
    }
    return res;
}

int pixelAt(int logical, double dpr, int size)
{
    if (size <= 0) {
        return -1;
    }
    if (dpr <= 0) {
        dpr = 1.0;
    }
    const int p = static_cast<int>(std::floor((logical + 0.5) * dpr));
    return std::clamp(p, 0, size - 1);
}

PixelRect pixelRect(int x, int y, int w, int h, double dpr, int imageW, int imageH)
{
    if (dpr <= 0) {
        dpr = 1.0;
    }
    constexpr double eps = 1e-6;   // 1.25 * 4 = 5.0000001 kabi suzuvchi xatolar uchun
    const int l = std::clamp(static_cast<int>(std::floor(x * dpr + eps)), 0, std::max(0, imageW));
    const int t = std::clamp(static_cast<int>(std::floor(y * dpr + eps)), 0, std::max(0, imageH));
    const int r = std::clamp(static_cast<int>(std::ceil((x + w) * dpr - eps)), l, std::max(0, imageW));
    const int b = std::clamp(static_cast<int>(std::ceil((y + h) * dpr - eps)), t, std::max(0, imageH));
    return {l, t, r - l, b - t};
}

} // namespace robin::capture
