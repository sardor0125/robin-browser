#include "DictRules.h"

#include "SiteRules.h"

namespace robin::dict {

namespace {

struct LevelName {
    Level l;
    const char* key;
};
constexpr LevelName kLevels[] = {
    {Level::New, "yangi"}, {Level::Learning, "organyapman"}, {Level::Known, "bilaman"}};

// UTF-8 ketma-ketlikdan bitta kod nuqtasini o'qish; noto'g'ri bayt — U+FFFD, 1 bayt.
char32_t next(const std::string& s, std::size_t& i)
{
    const auto b = static_cast<unsigned char>(s[i]);
    auto cont = [&](std::size_t k) { return i + k < s.size() && (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80; };
    if (b < 0x80) {
        ++i;
        return b;
    }
    if ((b & 0xE0) == 0xC0 && cont(1)) {
        const char32_t c = ((b & 0x1F) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3F);
        i += 2;
        return c;
    }
    if ((b & 0xF0) == 0xE0 && cont(1) && cont(2)) {
        const char32_t c = ((b & 0x0F) << 12) | ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6)
                           | (static_cast<unsigned char>(s[i + 2]) & 0x3F);
        i += 3;
        return c;
    }
    if ((b & 0xF8) == 0xF0 && cont(1) && cont(2) && cont(3)) {
        const char32_t c = ((b & 0x07) << 18) | ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 12)
                           | ((static_cast<unsigned char>(s[i + 2]) & 0x3F) << 6)
                           | (static_cast<unsigned char>(s[i + 3]) & 0x3F);
        i += 4;
        return c;
    }
    ++i;
    return 0xFFFD;
}

void put(std::string& out, char32_t c)
{
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (c >> 18));
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

bool isApostrophe(char32_t c)
{
    return c == U'\u2019' || c == U'\u2018' || c == U'\u02BB' || c == U'\u02BC' || c == U'`' || c == U'\u00B4';
}

// So'z chetidan kesiladigan belgilar: tinish, qavs, qo'shtirnoq, tire, apostrof.
bool isEdgePunct(char32_t c)
{
    if (c < 0x80) {
        return c != '#' && c != '+' && c != '&' && c != '%' && c != '$' && (c == '\'' || c == '"' || c == '.' || c == ','
               || c == ';' || c == ':' || c == '!' || c == '?' || c == '(' || c == ')' || c == '[' || c == ']'
               || c == '{' || c == '}' || c == '<' || c == '>' || c == '-' || c == '_' || c == '*' || c == '/'
               || c == '\\' || c == '|' || c == '~');
    }
    switch (c) {
    case U'\u00AB': case U'\u00BB': case U'\u201C': case U'\u201D': case U'\u201E': case U'\u2026':
    case U'\u2014': case U'\u2013': case U'\u00A1': case U'\u00BF': case U'\u2039': case U'\u203A':
    case U'\u3001': case U'\u3002': case U'\uFF0C': case U'\uFF01': case U'\uFF1F':
        return true;
    default:
        return false;
    }
}

} // namespace

std::optional<Level> parseLevel(const std::string& s)
{
    for (const LevelName& n : kLevels) {
        if (s == n.key) {
            return n.l;
        }
    }
    return std::nullopt;
}

const char* levelKey(Level l)
{
    for (const LevelName& n : kLevels) {
        if (n.l == l) {
            return n.key;
        }
    }
    return "yangi";
}

std::string normalizeApostrophes(const std::string& utf8)
{
    std::string out;
    out.reserve(utf8.size());
    for (std::size_t i = 0; i < utf8.size();) {
        const char32_t c = next(utf8, i);
        put(out, isApostrophe(c) ? char32_t('\'') : c);
    }
    return out;
}

std::string cleanNote(const std::string& utf8, std::size_t maxChars)
{
    std::vector<std::string> lines;
    std::string cur;
    for (char ch : utf8) {
        if (ch == '\n') {
            lines.push_back(cur);
            cur.clear();
        } else if (ch != '\r') {
            cur += ch;
        }
    }
    lines.push_back(cur);
    std::string out;
    std::size_t chars = 0;
    bool pendingBlank = false;
    for (const std::string& raw : lines) {
        const std::string line = site::cleanText(raw, maxChars);
        if (line.empty()) {
            pendingBlank = !out.empty();
            continue;
        }
        std::string sep;
        if (!out.empty()) {
            sep = pendingBlank ? "\n\n" : "\n";
        }
        pendingBlank = false;
        const std::size_t lineChars = charCount(line);
        if (chars + sep.size() + lineChars > maxChars) {
            const std::size_t room = maxChars > chars + sep.size() ? maxChars - chars - sep.size() : 0;
            if (room > 0) {
                out += sep + site::cleanText(line, room);
            }
            break;
        }
        out += sep + line;
        chars += sep.size() + lineChars;
    }
    return out;
}

std::string cleanWord(const std::string& utf8)
{
    // Boshqaruv belgilari va bo'shliqlarni site::cleanText tozalaydi (uzunlikni cheklamaymiz).
    const std::string base = normalizeApostrophes(site::cleanText(utf8, 4096));
    std::vector<char32_t> cps;
    for (std::size_t i = 0; i < base.size();) {
        cps.push_back(next(base, i));
    }
    // Qavs ichidagi qismga tegishli yopuvchi qavs saqlanadi: «f(x)» → «f(x)», «(so'z)» → «so'z».
    auto pairOf = [](char32_t c) -> char32_t {
        switch (c) {
        case U')': return U'(';
        case U']': return U'[';
        case U'}': return U'{';
        default: return 0;
        }
    };
    auto balanced = [&](std::size_t from, std::size_t to, char32_t open, char32_t close) {
        int depth = 0;
        for (std::size_t k = from; k < to; ++k) {
            if (cps[k] == open) {
                ++depth;
            } else if (cps[k] == close && depth > 0) {
                --depth;
            }
        }
        return depth > 0;   // ochilgan, lekin yopilmagan qavs bor
    };
    std::size_t a = 0, b = cps.size();
    for (bool changed = true; changed;) {
        changed = false;
        while (a < b && (isEdgePunct(cps[a]) || cps[a] == U' ' || cps[a] == U'=')) {   // «=SUM(A1)» → «SUM(A1)»
            ++a;
            changed = true;
        }
        while (b > a && (isEdgePunct(cps[b - 1]) || cps[b - 1] == U' ')) {
            const char32_t open = pairOf(cps[b - 1]);
            if (open != 0 && balanced(a, b - 1, open, cps[b - 1])) {
                break;
            }
            --b;
            changed = true;
        }
    }
    std::string out;
    for (std::size_t k = a; k < b; ++k) {
        put(out, cps[k]);
    }
    return out;
}

std::size_t wordCount(const std::string& cleaned)
{
    std::size_t n = 0;
    bool in = false;
    for (char c : cleaned) {
        if (c == ' ') {
            in = false;
        } else if (!in) {
            in = true;
            ++n;
        }
    }
    return n;
}

std::size_t charCount(const std::string& utf8)
{
    std::size_t n = 0;
    for (std::size_t i = 0; i < utf8.size();) {
        next(utf8, i);
        ++n;
    }
    return n;
}

std::string wordProblem(const std::string& cleaned)
{
    if (cleaned.empty()) {
        return "Belgilangan matnda so'z yo'q.";
    }
    if (wordCount(cleaned) > kMaxPhraseWords) {
        return "Lug'atga 6 so'zgacha bo'lgan so'z yoki ibora qo'shiladi.";
    }
    if (charCount(cleaned) > kMaxWordChars) {
        return "So'z yoki ibora 80 belgidan oshmasin.";
    }
    return {};
}

std::string cleanLang(const std::string& s)
{
    if (s.size() < 2 || s.size() > 20) {
        return {};
    }
    for (char c : s) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
        if (!ok) {
            return {};
        }
    }
    return s;
}

namespace {
// «-15.4», «-3», «-0.5»: jadval dasturi son deb o'qiydigan aniq manfiy son (H06).
// Bosh nol («-007»), 15 dan ortiq raqam, ko'rsatkich (1e5) va vergulli shakllar — son emas, himoyalanadi.
bool plainNegativeNumber(const std::string& v)
{
    if (v.size() < 2 || v[0] != '-') {
        return false;
    }
    std::size_t i = 1;
    std::size_t digits = 0;
    const std::size_t intStart = i;
    while (i < v.size() && v[i] >= '0' && v[i] <= '9') {
        ++i;
        ++digits;
    }
    const std::size_t intLen = i - intStart;
    if (intLen == 0 || (intLen > 1 && v[intStart] == '0')) {
        return false;
    }
    if (i < v.size()) {
        if (v[i] != '.') {
            return false;
        }
        ++i;
        const std::size_t frac = i;
        while (i < v.size() && v[i] >= '0' && v[i] <= '9') {
            ++i;
            ++digits;
        }
        if (i == frac || i != v.size()) {
            return false;
        }
    }
    return digits <= 15;
}
} // namespace

std::string csvField(const std::string& value)
{
    std::string v = value;
    // Formula himoyasi: «= + - @ TAB CR» bilan boshlangan qiymat oldiga «'» qo'yiladi. Asl «'» bilan
    // boshlangan qiymatga ham bitta «'» qo'shiladi — shunda import har doim faqat bitta «'» ni oladi
    // va asl matn belgima-belgi qaytadi (H03). Aniq manfiy son himoyalanmaydi (H06).
    if (!v.empty() && (v[0] == '=' || v[0] == '+' || v[0] == '@' || v[0] == '\t' || v[0] == '\r' || v[0] == '\''
                       || (v[0] == '-' && !plainNegativeNumber(v)))) {
        v.insert(v.begin(), '\'');
    }
    const bool quote = v.find_first_of(",\"\r\n") != std::string::npos || (!v.empty() && (v.front() == ' ' || v.back() == ' '));
    if (!quote) {
        return v;
    }
    std::string out = "\"";
    for (char c : v) {
        if (c == '"') {
            out += '"';
        }
        out += c;
    }
    out += '"';
    return out;
}

std::string csvLine(const std::vector<std::string>& fields)
{
    std::string out;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i) {
            out += ',';
        }
        out += csvField(fields[i]);
    }
    out += "\r\n";
    return out;
}

std::optional<std::vector<std::vector<std::string>>> parseCsv(const std::string& data)
{
    std::size_t i = 0;
    if (data.size() >= 3 && static_cast<unsigned char>(data[0]) == 0xEF && static_cast<unsigned char>(data[1]) == 0xBB
        && static_cast<unsigned char>(data[2]) == 0xBF) {
        i = 3;
    }
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string field;
    bool quoted = false, fieldStarted = false, any = false;
    auto endField = [&] {
        row.push_back(field);
        field.clear();
        fieldStarted = false;
    };
    auto endRow = [&] {
        endField();
        // Butunlay bo'sh qatorlar tashlanadi.
        if (!(row.size() == 1 && row[0].empty())) {
            rows.push_back(row);
        }
        row.clear();
    };
    for (; i < data.size(); ++i) {
        const char c = data[i];
        any = true;
        if (quoted) {
            if (c == '"') {
                if (i + 1 < data.size() && data[i + 1] == '"') {
                    field += '"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field += c;
            }
            continue;
        }
        if (c == '"' && !fieldStarted && field.empty()) {
            quoted = true;
            fieldStarted = true;
        } else if (c == ',') {
            endField();
        } else if (c == '\r') {
            if (i + 1 < data.size() && data[i + 1] == '\n') {
                ++i;
            }
            endRow();
            any = false;
        } else if (c == '\n') {
            endRow();
            any = false;
        } else {
            field += c;
            fieldStarted = true;
        }
    }
    if (quoted) {
        return std::nullopt;
    }
    if (any || !row.empty() || !field.empty()) {
        endRow();
    }
    return rows;
}

std::string uncsvField(const std::string& value, bool reversible)
{
    if (reversible) {
        return !value.empty() && value[0] == '\'' ? value.substr(1) : value;
    }
    // Eski (1-format) fayllar: «'» faqat formula belgisi oldida qo'yilgan.
    if (value.size() >= 2 && value[0] == '\'') {
        const char c = value[1];
        if (c == '=' || c == '+' || c == '-' || c == '@' || c == '\t' || c == '\r') {
            return value.substr(1);
        }
    }
    return value;
}

} // namespace robin::dict
