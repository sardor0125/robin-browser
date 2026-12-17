#include "SiteRules.h"

#include <cctype>
#include <vector>

namespace robin::site {

namespace {

struct ActionName {
    Action a;
    const char* name;
};
constexpr ActionName kNames[] = {
    {Action::Hide, "hide"},     {Action::Color, "color"},     {Action::Highlight, "highlight"},
    {Action::Note, "note"},     {Action::Heading, "heading"}, {Action::Divider, "divider"},
};

bool isLower(char c) { return c >= 'a' && c <= 'z'; }
bool isAlpha(char c) { return isLower(c) || (c >= 'A' && c <= 'Z'); }
bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool validSegment(const std::string& s)
{
    if (s.empty()) {
        return false;
    }
    if (s[0] == '#') {
        if (s.size() < 2 || s.size() > 65 || !isAlpha(s[1])) {
            return false;
        }
        for (std::size_t i = 2; i < s.size(); ++i) {
            const char c = s[i];
            if (!isAlpha(c) && !isDigit(c) && c != '_' && c != '-') {
                return false;
            }
        }
        return true;
    }
    // teg
    std::size_t i = 0;
    if (!isLower(s[0])) {
        return false;
    }
    while (i < s.size() && (isLower(s[i]) || isDigit(s[i]) || s[i] == '-')) {
        ++i;
    }
    if (i > 40) {
        return false;
    }
    if (i == s.size()) {
        return true;
    }
    static const std::string kNth = ":nth-of-type(";
    if (s.compare(i, kNth.size(), kNth) != 0) {
        return false;
    }
    i += kNth.size();
    const std::size_t start = i;
    while (i < s.size() && isDigit(s[i])) {
        ++i;
    }
    if (i == start || i - start > 4 || s[start] == '0') {
        return false;
    }
    return i + 1 == s.size() && s[i] == ')';
}

} // namespace

std::optional<Action> parseAction(const std::string& s)
{
    for (const ActionName& n : kNames) {
        if (s == n.name) {
            return n.a;
        }
    }
    return std::nullopt;
}

const char* actionName(Action a)
{
    for (const ActionName& n : kNames) {
        if (n.a == a) {
            return n.name;
        }
    }
    return "";
}

bool isBlock(Action a)
{
    return a == Action::Note || a == Action::Heading || a == Action::Divider;
}

bool validSelector(const std::string& s)
{
    if (s.empty() || s.size() > kMaxSelectorLen) {
        return false;
    }
    static const std::string kSep = " > ";
    std::vector<std::string> parts;
    std::size_t pos = 0;
    while (true) {
        const std::size_t k = s.find(kSep, pos);
        parts.push_back(s.substr(pos, k == std::string::npos ? std::string::npos : k - pos));
        if (k == std::string::npos) {
            break;
        }
        pos = k + kSep.size();
    }
    if (parts.size() > kMaxSelectorParts) {
        return false;
    }
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (!validSegment(parts[i])) {
            return false;
        }
        // #id faqat yo'lning boshida bo'lishi mumkin (generator shunday yozadi).
        if (i > 0 && parts[i][0] == '#') {
            return false;
        }
    }
    // html/body/head ni o'zini o'zgartirish mumkin emas.
    const std::string& last = parts.back();
    for (const char* bad : {"html", "body", "head"}) {
        if (last == bad || last.rfind(std::string(bad) + ":", 0) == 0) {
            return false;
        }
    }
    return true;
}

bool validColor(const std::string& s)
{
    if (s.size() != 7 || s[0] != '#') {
        return false;
    }
    for (std::size_t i = 1; i < 7; ++i) {
        if (!std::isxdigit(static_cast<unsigned char>(s[i]))) {
            return false;
        }
    }
    return true;
}

bool validDomain(const std::string& s)
{
    if (s.empty() || s.size() > 253 || s.front() == '.' || s.back() == '.' || s.front() == '-') {
        return false;
    }
    if (s.rfind("www.", 0) == 0) {
        return false;
    }
    char prev = 0;
    for (const char c : s) {
        if (!isLower(c) && !isDigit(c) && c != '-' && c != '.') {
            return false;
        }
        if (c == '.' && prev == '.') {
            return false;
        }
        prev = c;
    }
    return true;
}

std::string domainKey(const std::string& host)
{
    std::string h;
    h.reserve(host.size());
    for (const char c : host) {
        h.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    if (h.rfind("www.", 0) == 0) {
        h.erase(0, 4);
    }
    return h;
}

std::string cleanText(const std::string& utf8, std::size_t maxChars)
{
    std::string out;
    std::size_t chars = 0;
    bool space = false;
    for (std::size_t i = 0; i < utf8.size();) {
        const unsigned char c = static_cast<unsigned char>(utf8[i]);
        std::size_t len = 1;
        if (c >= 0xF0) {
            len = 4;
        } else if (c >= 0xE0) {
            len = 3;
        } else if (c >= 0xC0) {
            len = 2;
        } else if (c >= 0x80) {
            ++i;   // yolg'iz davom bayti — tashlanadi
            continue;
        }
        if (i + len > utf8.size()) {
            break;
        }
        if (len == 1 && (c < 0x20 || c == 0x7F)) {
            space = !out.empty();   // yangi qator, tab va boshqaruv belgilari — bitta bo'shliq
            i += 1;
            continue;
        }
        if (len == 1 && c == ' ') {
            space = !out.empty();
            i += 1;
            continue;
        }
        if (chars >= maxChars) {
            break;
        }
        if (space) {
            if (chars + 1 >= maxChars) {
                break;
            }
            out.push_back(' ');
            ++chars;
            space = false;
        }
        out.append(utf8, i, len);
        ++chars;
        i += len;
    }
    return out;
}

} // namespace robin::site
