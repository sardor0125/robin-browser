// «Robin Kids» qoidalari sinovlari (Qt talab qilinmaydi).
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
    // Yordamchi freymlar: faqat aniq yo'llar
    TEKSHIR(helperFrameAllowed("www.youtube.com", "/embed/abc123", "scratch.mit.edu"));
    TEKSHIR(helperFrameAllowed("www.youtube-nocookie.com", "/embed/abc123", "khanacademy.org"));
    TEKSHIR(!helperFrameAllowed("www.youtube.com", "/watch", "scratch.mit.edu"));      // video sahifasi emas
    TEKSHIR(!helperFrameAllowed("www.youtube.com", "/", "scratch.mit.edu"));
    TEKSHIR(!helperFrameAllowed("www.youtube.com", "/embed/", "scratch.mit.edu"));     // bo'sh embed
    TEKSHIR(!helperFrameAllowed("m.youtube.com", "/embed/abc", "scratch.mit.edu"));
    TEKSHIR(helperFrameAllowed("www.google.com", "/recaptcha/api2/anchor", "code.org"));
    TEKSHIR(!helperFrameAllowed("www.google.com", "/search", "code.org"));             // qidiruv ramkada ham yo'q
    TEKSHIR(helperFrameAllowed("cse.google.com", "/cse", "www.kiddle.co"));
    TEKSHIR(!helperFrameAllowed("cse.google.com", "/cse", "code.org"));                // faqat Kiddle ichida
    TEKSHIR(helperFrameAllowed("www.youtube.com", "/watch", "www.youtubekids.com"));   // YouTube Kids o'zi
    TEKSHIR(!helperFrameAllowed("ads.example.com", "/", "code.org"));
    TEKSHIR(!helperFrameAllowed("player.vimeo.com", "/video/1", "code.org"));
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

void umumiy_saytlar()
{
    // Oddiy YouTube — YouTube Kids bilan almashadi
    SiteCheck c = checkSite("youtube.com");
    TEKSHIR(c.kind == SiteCheck::Kind::Replaced);
    TENG(c.domain, std::string("youtubekids.com"));
    TEKSHIR(!c.reason.empty());
    TEKSHIR(checkSite("m.youtube.com").kind == SiteCheck::Kind::Replaced);
    TEKSHIR(checkSite("youtu.be").kind == SiteCheck::Kind::Replaced);
    // Ijtimoiy tarmoq, umumiy qidiruv, kattalar saytlari — rad
    for (const char* d : {"tiktok.com", "www.instagram.com", "m.facebook.com", "x.com", "reddit.com", "t.me",
                          "google.com", "google.co.uz", "images.google.ru", "bing.com", "yandex.ru",
                          "duckduckgo.com", "en.wikipedia.org", "vimeo.com", "porn-site.com", "free.casino",
                          "best-bet.uz", "xvideos.com"}) {
        const SiteCheck r = checkSite(d);
        if (r.kind != SiteCheck::Kind::Refused || !r.domain.empty() || r.reason.empty()) {
            std::cerr << "  rad etilishi kerak edi: " << d << "\n";
            ++xatolar;
        }
    }
    // Bolalar saytlari va o'xshash nomlar — joyida
    for (const char* d : {"youtubekids.com", "scratch.mit.edu", "kiddle.co", "code.org", "alphabet.com",
                          "sussex.ac.uk", "notgoogle.com", "betterworld.org"}) {
        const SiteCheck r = checkSite(d);
        if (r.kind != SiteCheck::Kind::Ok || r.domain != d) {
            std::cerr << "  qabul qilinishi kerak edi: " << d << "\n";
            ++xatolar;
        }
    }
    // Eski ro'yxatni tozalash
    const std::vector<std::string> eski = {"code.org", "youtube.com", "google.com", "youtubekids.com", "tiktok.com",
                                           "kiddle.co"};
    const std::vector<std::string> yangi = {"code.org", "youtubekids.com", "kiddle.co"};
    TEKSHIR(sanitizeSites(eski) == yangi);
    // Boshlang'ich ro'yxatdagi hamma sayt tekshiruvdan o'tadi
    for (const auto& s : starterSites()) {
        TEKSHIR(checkSite(s.domain).kind == SiteCheck::Kind::Ok);
    }
}

void reklama_va_kattalar()
{
    TEKSHIR(isAdHost("googleads.g.doubleclick.net"));
    TEKSHIR(isAdHost("pagead2.googlesyndication.com"));
    TEKSHIR(isAdHost("syndicatedsearch.goog"));
    TEKSHIR(isAdHost("cdn.taboola.com"));
    TEKSHIR(!isAdHost("scratch.mit.edu"));
    TEKSHIR(!isAdHost("www.youtube.com"));
    TEKSHIR(!isAdHost("notdoubleclick.net"));
    TEKSHIR(isAdultHost("www.pornhub.com"));
    TEKSHIR(isAdultHost("cdn.xvideos-cdn.com"));
    TEKSHIR(isAdultHost("sex.example.com"));
    TEKSHIR(isAdultHost("my-casino.uz"));
    TEKSHIR(!isAdultHost("sussex.ac.uk"));
    TEKSHIR(!isAdultHost("alphabet.com"));
    TEKSHIR(!isAdultHost("scratch.mit.edu"));
    TEKSHIR(!isAdultHost("essex.gov.uk"));
}

void youtube_pleyer()
{
    SafeSearch e = youtubeEmbedQuery("www.youtube.com", "/embed/abc", "autoplay=1");
    TEKSHIR(e.changed);
    TENG(e.query, std::string("autoplay=1&rel=0&iv_load_policy=3&modestbranding=1"));
    e = youtubeEmbedQuery("www.youtube.com", "/embed/abc", "rel=1&iv_load_policy=1");
    TEKSHIR(e.changed);
    TENG(e.query, std::string("rel=0&iv_load_policy=3&modestbranding=1"));
    // Allaqachon to'g'ri — qayta yo'naltirish halqasi bo'lmaydi
    TEKSHIR(!youtubeEmbedQuery("www.youtube.com", "/embed/abc", "rel=0&iv_load_policy=3&modestbranding=1").changed);
    TEKSHIR(!youtubeEmbedQuery("www.youtube.com", "/watch", "v=abc").changed);
    TEKSHIR(!youtubeEmbedQuery("example.com", "/embed/abc", "").changed);
    TEKSHIR(isYoutubeEmbed("youtube-nocookie.com", "/embed/x"));
    TEKSHIR(!isYoutubeEmbed("youtube.com", "/embedx"));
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
        {"umumiy_saytlar", umumiy_saytlar},
        {"reklama_va_kattalar", reklama_va_kattalar},
        {"youtube_pleyer", youtube_pleyer},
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
