// «Bolalar bo'limi» qoidalari sinovlari (Qt talab qilinmaydi).
//
// Ishlatish:
//   robin_kids_tests <sinov_nomi>   — bitta sinov
//   robin_kids_tests                — hammasi
#include "KidsRules.h"

#include <functional>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace robin::kids;

namespace {

int xatolar = 0;

#define TEKSHIR(shart)                                                                       \
    do {                                                                                     \
        if (!(shart)) {                                                                      \
            std::cerr << "  XATO: " << __FILE__ << ":" << __LINE__ << "  " #shart << "\n";   \
            ++xatolar;                                                                       \
        }                                                                                    \
    } while (0)

#define TENG(a, b)                                                                           \
    do {                                                                                     \
        const auto _a = (a);                                                                \
        const auto _b = (b);                                                                \
        if (!(_a == _b)) {                                                                   \
            std::cerr << "  XATO: " << __FILE__ << ":" << __LINE__ << "  " #a " == " #b     \
                      << "  (" << _a << " != " << _b << ")\n";                              \
            ++xatolar;                                                                       \
        }                                                                                    \
    } while (0)

void domen_tozalash()
{
    TENG(normalizeDomain("https://www.Scratch.MIT.edu/projects/1?x=2#y"), std::string("scratch.mit.edu"));
    TENG(normalizeDomain("  code.org  "), std::string("code.org"));
    TENG(normalizeDomain("http://kun.uz:8080/"), std::string("kun.uz"));
    TENG(normalizeDomain("pbskids.org."), std::string("pbskids.org"));
    TENG(normalizeDomain("localhost"), std::string("localhost"));
    TENG(normalizeDomain("127.0.0.1"), std::string("127.0.0.1"));
    TENG(normalizeDomain(""), std::string());
    TENG(normalizeDomain("salom"), std::string());                 // nuqtasiz so'z — domen emas
    TENG(normalizeDomain("https://user@evil.com"), std::string()); // login qismi — rad
    TENG(normalizeDomain("ka..uz"), std::string());
    TENG(normalizeDomain(".kun.uz"), std::string());
    TENG(normalizeDomain("kun_uz.com"), std::string());
    TENG(normalizeDomain("javascript:alert(1)"), std::string());
}

void ruxsatli_saytlar()
{
    const std::vector<std::string> r = {"scratch.mit.edu", "code.org", "127.0.0.1"};
    TEKSHIR(hostAllowed("scratch.mit.edu", r));
    TEKSHIR(hostAllowed("www.scratch.mit.edu", r));
    TEKSHIR(hostAllowed("cdn.scratch.mit.edu", r));       // subdomen
    TEKSHIR(hostAllowed("CODE.ORG", r));
    TEKSHIR(hostAllowed("studio.code.org", r));
    TEKSHIR(hostAllowed("127.0.0.1", r));
    TEKSHIR(!hostAllowed("mit.edu", r));                  // ota domen ruxsat emas
    TEKSHIR(!hostAllowed("notcode.org", r));              // o'xshash nom
    TEKSHIR(!hostAllowed("code.org.evil.com", r));        // aldov
    TEKSHIR(!hostAllowed("youtube.com", r));
    TEKSHIR(!hostAllowed("", r));
    TEKSHIR(!hostAllowed("code.org", {}));
    // Yordamchi freymlar
    TEKSHIR(helperFrameAllowed("www.youtube.com"));
    TEKSHIR(helperFrameAllowed("www.google.com"));
    TEKSHIR(!helperFrameAllowed("ads.example.com"));
    TEKSHIR(!helperFrameAllowed("vimeo.com"));            // faqat pleyer, sayt emas
    // Boshlang'ich ro'yxat: har bir domen o'zi toza va manzili o'sha domenda
    TEKSHIR(starterSites().size() >= 6);
    for (const auto& s : starterSites()) {
        TENG(normalizeDomain(s.domain), s.domain);
        TENG(normalizeDomain(s.url).empty(), false);
        TEKSHIR(hostAllowed(normalizeDomain(s.url), {s.domain}));
        TEKSHIR(s.url.rfind("https://", 0) == 0);
        TEKSHIR(!s.name.empty() && !s.about.empty() && !s.glyph.empty());
    }
    TENG(starterDomains().size(), starterSites().size());
}

void xavfsiz_qidiruv()
{
    // Google: safe=active qo'shiladi yoki almashtiriladi
    SafeSearch g = enforceSafeSearch("www.google.com", "/search", "q=mushuk");
    TEKSHIR(g.changed);
    TENG(g.query, std::string("q=mushuk&safe=active"));
    g = enforceSafeSearch("www.google.co.uz", "/search", "q=it&safe=off&safe=images");
    TEKSHIR(g.changed);
    TENG(g.query, std::string("q=it&safe=active"));
    g = enforceSafeSearch("google.com", "/search", "q=a&safe=active");
    TEKSHIR(!g.changed);                                  // allaqachon xavfsiz
    TEKSHIR(!enforceSafeSearch("www.google.com", "/maps", "q=a").changed);
    TEKSHIR(!enforceSafeSearch("notgoogle.com", "/search", "q=a").changed);
    TEKSHIR(!enforceSafeSearch("google.evil-site.com", "/search", "q=a").changed);
    // Bing
    SafeSearch b = enforceSafeSearch("www.bing.com", "/search", "q=ot&adlt=off");
    TEKSHIR(b.changed);
    TENG(b.query, std::string("q=ot&adlt=strict"));
    TEKSHIR(enforceSafeSearch("bing.com", "/images/search", "q=ot").changed);
    // DuckDuckGo
    SafeSearch d = enforceSafeSearch("duckduckgo.com", "/", "q=quyon");
    TEKSHIR(d.changed);
    TENG(d.query, std::string("q=quyon&kp=1"));
    TEKSHIR(!enforceSafeSearch("duckduckgo.com", "/", "").changed);   // bosh sahifa
    // Boshqa saytlar o'zgarmaydi
    TEKSHIR(!enforceSafeSearch("www.kiddle.co", "/s.php", "q=a").changed);
    // YouTube cheklangan rejimi
    TEKSHIR(needsYoutubeRestrict("www.youtube.com"));
    TEKSHIR(needsYoutubeRestrict("m.youtube.com"));
    TEKSHIR(needsYoutubeRestrict("youtubei.googleapis.com"));
    TEKSHIR(needsYoutubeRestrict("www.youtube-nocookie.com"));
    TEKSHIR(!needsYoutubeRestrict("youtubekids.com"));
    TEKSHIR(!needsYoutubeRestrict("notyoutube.com"));
}

void kunlik_vaqt()
{
    DayClock c;
    // Cheklanmagan
    TENG(remainingSeconds(c, "2026-12-17"), -1);
    TEKSHIR(!timeUp(c, "2026-12-17"));
    addUsage(c, "2026-12-17", 600);
    TENG(c.usedSeconds, 600);
    TENG(remainingSeconds(c, "2026-12-17"), -1);
    // 30 daqiqa cheklov
    c.limitMinutes = 30;
    TENG(remainingSeconds(c, "2026-12-17"), 1200);
    addUsage(c, "2026-12-17", 1199);
    TENG(remainingSeconds(c, "2026-12-17"), 1);
    TEKSHIR(!timeUp(c, "2026-12-17"));
    addUsage(c, "2026-12-17", 50);
    TENG(remainingSeconds(c, "2026-12-17"), 0);      // manfiy bo'lmaydi
    TEKSHIR(timeUp(c, "2026-12-17"));
    // Ertasi kun — hisob noldan
    TENG(remainingSeconds(c, "2026-12-18"), 1800);
    TEKSHIR(!timeUp(c, "2026-12-18"));
    addUsage(c, "2026-12-18", 60);
    TENG(c.day, std::string("2026-12-18"));
    TENG(c.usedSeconds, 60);
    // Manfiy qo'shimcha hisobga olinmaydi, kun 24 soatdan oshmaydi
    addUsage(c, "2026-12-18", -500);
    TENG(c.usedSeconds, 60);
    addUsage(c, "2026-12-18", 100000);
    TENG(c.usedSeconds, 24 * 3600);
    // Ogohlantirish chegarasi
    TEKSHIR(crossedWarning(301, 300));
    TEKSHIR(crossedWarning(400, 120));
    TEKSHIR(!crossedWarning(300, 200));   // allaqachon ogohlantirilgan
    TEKSHIR(!crossedWarning(400, 350));
    TEKSHIR(!crossedWarning(400, 0));     // to'g'ridan tugadi — ogohlantirish emas, tugash ekrani
    TEKSHIR(!crossedWarning(-1, -1));
    // Matn
    TENG(remainingText(-1), std::string("cheklanmagan"));
    TENG(remainingText(30), std::string("1 daqiqadan kam"));
    TENG(remainingText(119), std::string("1 daqiqa"));
    TENG(remainingText(15 * 60), std::string("15 daqiqa"));
    TENG(remainingText(60 * 60), std::string("1 soat"));
    TENG(remainingText(80 * 60 + 5), std::string("1 soat 20 daqiqa"));
}

const std::map<std::string, std::function<void()>>& sinovlar()
{
    static const std::map<std::string, std::function<void()>> s = {
        {"domen_tozalash", domen_tozalash},
        {"ruxsatli_saytlar", ruxsatli_saytlar},
        {"xavfsiz_qidiruv", xavfsiz_qidiruv},
        {"kunlik_vaqt", kunlik_vaqt},
    };
    return s;
}

} // namespace

int main(int argc, char** argv)
{
    std::vector<std::string> tanlangan;
    if (argc >= 2) {
        tanlangan.push_back(argv[1]);
    } else {
        for (const auto& [nom, _] : sinovlar()) {
            tanlangan.push_back(nom);
        }
    }
    for (const auto& nom : tanlangan) {
        auto it = sinovlar().find(nom);
        if (it == sinovlar().end()) {
            std::cerr << "Noma'lum sinov: " << nom << "\n";
            return 2;
        }
        const int oldin = xatolar;
        it->second();
        std::cout << nom << ": " << (xatolar == oldin ? "O'TDI" : "XATO") << "\n";
    }
    return xatolar == 0 ? 0 : 1;
}
