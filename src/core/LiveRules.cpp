#include "LiveRules.h"

#include <algorithm>
#include <cmath>

namespace robin::live {

namespace {

// UTF-8 dagi «bo'shliq» belgilarini oddiy bo'shliqqa, minus belgisini '-' ga almashtiradi.
std::string simplify(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA0) {   // NBSP
            out += ' ';
            ++i;
        } else if (c == 0xE2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x80
                   && (static_cast<unsigned char>(s[i + 2]) == 0xAF || static_cast<unsigned char>(s[i + 2]) == 0x89
                       || static_cast<unsigned char>(s[i + 2]) == 0x88)) {   // tor bo'shliqlar
            out += ' ';
            i += 2;
        } else if (c == 0xE2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x88
                   && static_cast<unsigned char>(s[i + 2]) == 0x92) {   // U+2212 minus
            out += '-';
            i += 2;
        } else if (c == '\t' || c == '\n' || c == '\r') {
            out += ' ';
        } else {
            out += static_cast<char>(c);
        }
    }
    return out;
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }

struct Found {
    size_t start = std::string::npos;
    size_t end = 0;
    std::string raw;   // raqamlar, bo'shliq guruhlari, ',' va '.'
};

// Matndagi birinchi son ketma-ketligini topadi: «12 500», «1,299.99», «1.234,50».
Found firstNumber(const std::string& s, size_t from = 0)
{
    Found f;
    size_t i = from;
    while (i < s.size() && !isDigit(s[i])) {
        ++i;
    }
    if (i >= s.size()) {
        return f;
    }
    f.start = i;
    size_t j = i;
    while (j < s.size()) {
        if (isDigit(s[j])) {
            f.raw += s[j++];
            continue;
        }
        // Ajratgich faqat orqasidan raqam kelsa davom etadi. Bo'shliq — faqat ming guruhi (3 raqam).
        if ((s[j] == ',' || s[j] == '.') && j + 1 < s.size() && isDigit(s[j + 1])) {
            f.raw += s[j++];
            continue;
        }
        if (s[j] == ' ' && j + 3 < s.size() && isDigit(s[j + 1]) && isDigit(s[j + 2]) && isDigit(s[j + 3])
            && (j + 4 >= s.size() || !isDigit(s[j + 4]))) {
            ++j;   // ming ajratgich bo'shliq — tashlab ketamiz
            continue;
        }
        break;
    }
    f.end = j;
    return f;
}

// Ajratgichlardan qaysi biri kasr ekanini topadi (npos — kasr yo'q).
size_t decimalPosition(const std::string& raw, DecimalMark mark)
{
    const size_t lastComma = raw.rfind(',');
    const size_t lastDot = raw.rfind('.');
    if (lastComma == std::string::npos && lastDot == std::string::npos) {
        return std::string::npos;
    }
    if (mark == DecimalMark::Point) {
        // Nuqta kasr, vergul — ming. Bir necha nuqta bo'lsa («1.234.567») ular ming ajratgich.
        return std::count(raw.begin(), raw.end(), '.') == 1 ? lastDot : std::string::npos;
    }
    if (mark == DecimalMark::Comma) {
        return std::count(raw.begin(), raw.end(), ',') == 1 ? lastComma : std::string::npos;
    }
    if (lastComma != std::string::npos && lastDot != std::string::npos) {
        return std::max(lastComma, lastDot);   // ikkalasi bo'lsa — oxirgisi kasr
    }
    const size_t sep = lastComma != std::string::npos ? lastComma : lastDot;
    const char ch = raw[sep];
    const auto count = std::count(raw.begin(), raw.end(), ch);
    if (count != 1) {
        return std::string::npos;   // «1 234 567» yoki «1,234,567» — faqat ming guruhlari
    }
    // Butun qismi 0 bo'lsa («0.125», «0,005») — bu albatta kasr: ming guruhi 0 bilan boshlanmaydi.
    const std::string intPart = raw.substr(0, sep);
    if (!intPart.empty() && intPart.find_first_not_of('0') == std::string::npos) {
        return sep;
    }
    const size_t after = raw.size() - sep - 1;
    // Bitta ajratgich va orqasida aynan 3 raqam — ming ajratgichi («1,299», «12.500»).
    return after != 3 ? sep : std::string::npos;
}

std::optional<double> toNumber(const std::string& raw, DecimalMark mark)
{
    const size_t decimalPos = decimalPosition(raw, mark);
    std::string digits;
    for (size_t k = 0; k < raw.size(); ++k) {
        if (isDigit(raw[k])) {
            digits += raw[k];
        } else if (k == decimalPos) {
            digits += '.';
        }
    }
    if (digits.empty() || digits == ".") {
        return std::nullopt;
    }
    try {
        return std::stod(digits);
    } catch (...) {
        return std::nullopt;
    }
}

} // namespace

std::optional<double> parseNumber(const std::string& utf8, DecimalMark mark)
{
    const std::string s = simplify(utf8);
    const Found f = firstNumber(s);
    if (f.start == std::string::npos) {
        return std::nullopt;
    }
    auto v = toNumber(f.raw, mark);
    if (!v) {
        return v;
    }
    // Minus belgisi son oldida (orasida valyuta belgisi yoki bo'shliq bo'lishi mumkin: «-$5», «- 3»).
    size_t k = f.start;
    int skipped = 0;
    while (k > 0 && skipped < 3) {
        const char c = s[k - 1];
        if (c == '-') {
            return -*v;
        }
        if (c == ' ' || c == '$') {
            --k;
            ++skipped;
            continue;
        }
        break;
    }
    return v;
}

bool ambiguousNumber(const std::string& utf8)
{
    const Found f = firstNumber(simplify(utf8));
    if (f.start == std::string::npos) {
        return false;
    }
    const std::string& raw = f.raw;
    const auto commas = std::count(raw.begin(), raw.end(), ',');
    const auto dots = std::count(raw.begin(), raw.end(), '.');
    if (commas + dots != 1) {
        return false;
    }
    const size_t sep = raw.find_first_of(",.");
    const std::string intPart = raw.substr(0, sep);
    const bool zero = !intPart.empty() && intPart.find_first_not_of('0') == std::string::npos;
    return !zero && raw.size() - sep - 1 == 3;
}

bool looksNumeric(const std::string& utf8)
{
    const std::string s = simplify(utf8);
    if (s.size() > 60) {
        return false;
    }
    const Found f = firstNumber(s);
    if (f.start == std::string::npos) {
        return false;
    }
    // Ikkinchi son bo'lmasin (masalan «12:30 — 14:45» vaqt oralig'i son emas).
    const Found g = firstNumber(s, f.end);
    if (g.start != std::string::npos) {
        return false;
    }
    if (f.end < s.size() && s[f.end] == ':') {
        return false;
    }
    return true;
}

bool thresholdCrossed(std::optional<double> before, double now, const Threshold& t)
{
    if (!t.enabled) {
        return false;
    }
    auto meets = [&](double v) { return t.below ? v <= t.limit : v >= t.limit; };
    if (!meets(now)) {
        return false;
    }
    return !before || !meets(*before);
}

std::optional<double> percentChange(double before, double now)
{
    if (std::fabs(before) < 1e-12) {
        return std::nullopt;
    }
    return (now - before) / std::fabs(before) * 100.0;
}

int clampInterval(int intervalMin)
{
    return std::clamp(intervalMin, kMinIntervalMin, kMaxIntervalMin);
}

std::int64_t nextDelaySec(int intervalMin, int failCount, std::int64_t retryAfterSec)
{
    std::int64_t sec = std::int64_t(clampInterval(intervalMin)) * 60;
    for (int i = 0; i < failCount && sec < std::int64_t(kMaxIntervalMin) * 60; ++i) {
        sec *= 2;
    }
    sec = std::min<std::int64_t>(sec, std::int64_t(kMaxIntervalMin) * 60);
    if (retryAfterSec > 0) {
        sec = std::max(sec, std::min<std::int64_t>(retryAfterSec, 7LL * 24 * 3600));
    }
    return sec;
}

int changedCells(const Table& before, const Table& now)
{
    const size_t rows = std::max(before.size(), now.size());
    int changed = 0;
    for (size_t r = 0; r < rows; ++r) {
        const std::vector<std::string> empty;
        const auto& a = r < before.size() ? before[r] : empty;
        const auto& b = r < now.size() ? now[r] : empty;
        const size_t cols = std::max(a.size(), b.size());
        for (size_t c = 0; c < cols; ++c) {
            const bool ina = c < a.size();
            const bool inb = c < b.size();
            if (ina != inb || (ina && a[c] != b[c])) {
                ++changed;
            }
        }
    }
    return changed;
}

} // namespace robin::live
