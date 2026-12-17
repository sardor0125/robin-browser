#include "KidsRules.h"

#include <algorithm>
#include <cctype>

namespace robin::kids {

namespace {

std::string lower(std::string s)
{
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

bool endsWith(const std::string& s, const std::string& tail)
{
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

bool startsWith(const std::string& s, const std::string& head)
{
    return s.rfind(head, 0) == 0;
}

std::string stripWww(const std::string& h)
{
    return startsWith(h, "www.") ? h.substr(4) : h;
}

// host == domen yoki host = "<nimadir>.domen"
bool sameOrSub(const std::string& host, const std::string& domain)
{
    if (domain.empty()) {
        return false;
    }
    return host == domain || endsWith(host, "." + domain);
}

} // namespace

// ---------------------------------------------------------------- 1. Saytlar ro'yxati

std::string normalizeDomain(const std::string& input)
{
    std::string s = lower(input);
    // Bo'shliqlarni olib tashlash
    s.erase(std::remove_if(s.begin(), s.end(), [](unsigned char ch) { return std::isspace(ch); }), s.end());
    // Sxema: "https://", "http://"
    if (const auto p = s.find("://"); p != std::string::npos) {
        s = s.substr(p + 3);
    }
    // Yo'l, so'rov va belgi: birinchi '/', '?' yoki '#' dan keyingisi kerak emas
    if (const auto p = s.find_first_of("/?#"); p != std::string::npos) {
        s = s.substr(0, p);
    }
    // Login qismi (user@host) — xavfli, rad etiladi
    if (s.find('@') != std::string::npos) {
        return {};
    }
    // Port
    if (const auto p = s.find(':'); p != std::string::npos) {
        s = s.substr(0, p);
    }
    while (!s.empty() && s.back() == '.') {
        s.pop_back();
    }
    s = stripWww(s);
    if (s.empty() || s.size() > 253) {
        return {};
    }
    // Faqat harf, raqam, nuqta va chiziqcha; nuqta bilan boshlanmaydi, ".." yo'q
    for (unsigned char ch : s) {
        if (!(std::isalnum(ch) || ch == '.' || ch == '-')) {
            return {};
        }
    }
    if (s.front() == '.' || s.front() == '-' || s.find("..") != std::string::npos) {
        return {};
    }
    // "localhost" yoki IP manzildan tashqari domenda kamida bitta nuqta bo'lishi kerak
    if (s.find('.') == std::string::npos && s != "localhost") {
        return {};
    }
    return s;
}

bool hostAllowed(const std::string& rawHost, const std::vector<std::string>& allowed)
{
    const std::string host = stripWww(lower(rawHost));
    if (host.empty()) {
        return false;
    }
    for (const std::string& d : allowed) {
        if (sameOrSub(host, d)) {
            return true;
        }
    }
    return false;
}

bool helperFrameAllowed(const std::string& rawHost)
{
    static const std::vector<std::string> yordamchi = {
        "youtube.com",            // ruxsatli sayt ichidagi video pleyer (cheklangan rejimda)
        "youtube-nocookie.com",
        "google.com",             // "men robot emasman" (reCAPTCHA)
        "gstatic.com",
        "recaptcha.net",
        "player.vimeo.com",
    };
    return hostAllowed(rawHost, yordamchi);
}

const std::vector<StarterSite>& starterSites()
{
    static const std::vector<StarterSite> s = {
        {"youtubekids.com", "YouTube Kids", "Bolalar uchun videolar", "https://www.youtubekids.com/", "play"},
        {"scratch.mit.edu", "Scratch", "O'yin va multfilm yasash", "https://scratch.mit.edu/", "code"},
        {"khanacademy.org", "Khan Academy", "Matematika va fan darslari", "https://www.khanacademy.org/", "book"},
        {"code.org", "Code.org", "Dasturlashni o'ynab o'rganish", "https://code.org/", "star"},
        {"pbskids.org", "PBS Kids", "Qiziqarli o'yinlar", "https://pbskids.org/", "paint"},
        {"kids.nationalgeographic.com", "NatGeo Kids", "Hayvonlar va tabiat", "https://kids.nationalgeographic.com/", "paw"},
        {"spaceplace.nasa.gov", "NASA Space Place", "Koinot va sayyoralar", "https://spaceplace.nasa.gov/", "planet"},
        {"starfall.com", "Starfall", "Harflar va o'qish", "https://www.starfall.com/", "abc"},
        {"kiddle.co", "Kiddle", "Bolalar uchun qidiruv", "https://www.kiddle.co/", "search"},
    };
    return s;
}

std::vector<std::string> starterDomains()
{
    std::vector<std::string> d;
    for (const auto& s : starterSites()) {
        d.push_back(s.domain);
    }
    return d;
}

// ---------------------------------------------------------------- 2. Xavfsiz qidiruv

namespace {

// "a=1&b=2" ichida key ni value ga o'rnatadi (bor bo'lsa almashtiradi, yo'q bo'lsa qo'shadi).
// Qaytadi: natija avvalgidan farq qiladimi.
bool setParam(std::string& query, const std::string& key, const std::string& value)
{
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= query.size()) {
        const std::size_t amp = query.find('&', start);
        const std::string part = query.substr(start, amp == std::string::npos ? std::string::npos : amp - start);
        if (!part.empty()) {
            parts.push_back(part);
        }
        if (amp == std::string::npos) {
            break;
        }
        start = amp + 1;
    }
    const std::string want = key + "=" + value;
    bool found = false;
    bool changed = false;
    std::vector<std::string> out;
    for (const std::string& p : parts) {
        const std::string k = p.substr(0, p.find('='));
        if (k == key) {
            if (found) {          // takroriy kalit — olib tashlanadi
                changed = true;
                continue;
            }
            found = true;
            if (p != want) {
                changed = true;
            }
            out.push_back(want);
        } else {
            out.push_back(p);
        }
    }
    if (!found) {
        out.push_back(want);
        changed = true;
    }
    std::string q;
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (i) {
            q += '&';
        }
        q += out[i];
    }
    query = q;
    return changed;
}

bool isGoogleHost(const std::string& host)
{
    // google.com, www.google.com, google.co.uz, images.google.ru ...
    const std::string h = stripWww(host);
    const auto p = h.find("google.");
    if (p == std::string::npos) {
        return false;
    }
    if (p != 0 && h[p - 1] != '.') {
        return false;        // "notgoogle.com" emas
    }
    const std::string tld = h.substr(p + 7);
    if (tld.empty() || tld.size() > 6) {
        return false;
    }
    // TLD qismi: "com", "co.uz", "ru" — faqat harf va nuqta
    return std::all_of(tld.begin(), tld.end(), [](unsigned char c) { return std::isalpha(c) || c == '.'; });
}

} // namespace

SafeSearch enforceSafeSearch(const std::string& rawHost, const std::string& path, const std::string& rawQuery)
{
    const std::string host = lower(rawHost);
    std::string q = rawQuery;
    bool changed = false;
    if (isGoogleHost(host)) {
        if (path == "/search" || path == "/webhp" || path == "/images" || path == "/imghp") {
            changed = setParam(q, "safe", "active");
        }
    } else if (sameOrSub(host, "bing.com")) {
        if (path == "/search" || path == "/images/search" || path == "/videos/search" || path == "/news/search") {
            changed = setParam(q, "adlt", "strict");
        }
    } else if (sameOrSub(host, "duckduckgo.com")) {
        if (path == "/" || path == "/html" || path == "/html/" || path == "/lite" || path == "/lite/") {
            if (!rawQuery.empty()) {
                changed = setParam(q, "kp", "1");
            }
        }
    }
    if (!changed) {
        return {};
    }
    return {true, q};
}

bool needsYoutubeRestrict(const std::string& rawHost)
{
    const std::string host = lower(rawHost);
    return sameOrSub(host, "youtube.com") || sameOrSub(host, "youtube-nocookie.com")
        || host == "youtubei.googleapis.com" || host == "youtube.googleapis.com";
}

// ---------------------------------------------------------------- 3. Kunlik vaqt

namespace {
void rollDay(DayClock& c, const std::string& today)
{
    if (c.day != today) {
        c.day = today;
        c.usedSeconds = 0;
    }
}
} // namespace

void addUsage(DayClock& c, const std::string& today, int seconds)
{
    rollDay(c, today);
    if (seconds > 0) {
        // Bir kunda 24 soatdan ortiq bo'lishi mumkin emas (soat o'zgarsa ham)
        c.usedSeconds = std::min(c.usedSeconds + seconds, 24 * 3600);
    }
}

int remainingSeconds(const DayClock& c, const std::string& today)
{
    if (c.limitMinutes <= 0) {
        return -1;
    }
    const int used = (c.day == today) ? c.usedSeconds : 0;
    return std::max(0, c.limitMinutes * 60 - used);
}

bool timeUp(const DayClock& c, const std::string& today)
{
    return remainingSeconds(c, today) == 0;
}

bool crossedWarning(int beforeSeconds, int afterSeconds, int warnSeconds)
{
    if (beforeSeconds < 0 || afterSeconds < 0) {
        return false;    // cheklanmagan
    }
    return beforeSeconds > warnSeconds && afterSeconds <= warnSeconds && afterSeconds > 0;
}

std::string remainingText(int seconds)
{
    if (seconds < 0) {
        return "cheklanmagan";
    }
    if (seconds < 60) {
        return "1 daqiqadan kam";
    }
    const int min = seconds / 60;            // to'liq daqiqalar: 119 soniya — "1 daqiqa"
    const int h = min / 60;
    const int m = min % 60;
    std::string t;
    if (h > 0) {
        t = std::to_string(h) + " soat";
        if (m > 0) {
            t += " " + std::to_string(m) + " daqiqa";
        }
    } else {
        t = std::to_string(m) + " daqiqa";
    }
    return t;
}

} // namespace robin::kids
