// Tarix yadrosi sinovlari (Qt talab qilinmaydi).
//
// Ishlatish:
//   robin_core_tests case <id> <HistoryCases.json yo'li>   — JSON dagi bitta holat
//   robin_core_tests <sinov_nomi>                          — qo'shimcha sinov
//   robin_core_tests list                                  — sinovlar ro'yxati
#include "HistoryModel.h"
#include "SleepPolicy.h"
#include "LiveRules.h"
#include "SiteRules.h"
#include "DictRules.h"
#include "CaptureRules.h"
#include "HistorySync.h"
#include "MiniJson.h"

#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <random>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using robin::Entry;
using robin::EngineSnapshot;
using robin::HistoryModel;
using robin::HistorySync;
using robin::NavHint;
using robin::SyncNatija;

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

std::vector<std::string> urllar(const HistoryModel& m)
{
    std::vector<std::string> r;
    for (const auto& e : m.tarix()) {
        r.push_back(e.url);
    }
    return r;
}

std::string qator(const std::vector<std::string>& v)
{
    std::string r = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        r += (i ? "," : "") + v[i];
    }
    return r + "]";
}

void urllarTeng(const HistoryModel& m, const std::vector<std::string>& kutilgan, int satr)
{
    const auto haqiqiy = urllar(m);
    if (haqiqiy != kutilgan) {
        std::cerr << "  XATO: satr " << satr << " tarix " << qator(haqiqiy) << " != " << qator(kutilgan) << "\n";
        ++xatolar;
    }
}
#define TARIX(m, ...) urllarTeng((m), std::vector<std::string>{__VA_ARGS__}, __LINE__)

// ---------------------------------------------------------------- JSON holatlari

int jsonHolat(int id, const std::string& yol)
{
    std::ifstream f(yol, std::ios::binary);
    if (!f) {
        std::cerr << "Fayl ochilmadi: " << yol << "\n";
        return 2;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    const auto ildiz = minijson::parse(ss.str());
    TENG(ildiz["index_base"].son, 0.0);

    for (const auto& holat : ildiz["cases"].massiv) {
        if (static_cast<int>(holat["id"].son) != id) {
            continue;
        }
        HistoryModel m;   // har holat bo'sh modeldan boshlanadi
        std::vector<bool> harakatlar;
        for (const auto& b : holat["commands"].massiv) {
            const std::string& buyruq = b.matn;
            if (buyruq.rfind("ochish ", 0) == 0) {
                m.ochish(buyruq.substr(7));   // xom manzil o'zgartirilmaydi
            } else if (buyruq == "orqaga") {
                harakatlar.push_back(m.orqaga());
            } else if (buyruq == "oldinga") {
                harakatlar.push_back(m.oldinga());
            } else if (buyruq == "hozir") {
                (void)m.hozir();
            } else if (buyruq == "tarix") {
                (void)m.tarix();
            } else {
                std::cerr << "Noma'lum buyruq: " << buyruq << "\n";
                return 2;
            }
        }
        const auto& k = holat["expected"];
        std::vector<std::string> kutilganYozuv;
        for (const auto& e : k["entries"].massiv) {
            kutilganYozuv.push_back(e.matn);
        }
        urllarTeng(m, kutilganYozuv, __LINE__);

        if (k["currentIndex"].isNull()) {
            TEKSHIR(!m.joriyIndeks().has_value());
        } else {
            TEKSHIR(m.joriyIndeks().has_value());
            if (m.joriyIndeks()) {
                TENG(*m.joriyIndeks(), static_cast<std::size_t>(k["currentIndex"].son));
            }
        }
        if (k["currentUrl"].isNull()) {
            TEKSHIR(m.hozir() == nullptr);
        } else {
            TEKSHIR(m.hozir() != nullptr);
            if (m.hozir()) {
                TENG(m.hozir()->url, k["currentUrl"].matn);
            }
        }
        TENG(m.canBack(), k["canBack"].b);
        TENG(m.canForward(), k["canForward"].b);

        std::vector<bool> kutilganHarakat;
        for (const auto& h : k["moves"].massiv) {
            kutilganHarakat.push_back(h.b);
        }
        TENG(harakatlar.size(), kutilganHarakat.size());
        for (std::size_t i = 0; i < std::min(harakatlar.size(), kutilganHarakat.size()); ++i) {
            TENG(harakatlar[i], kutilganHarakat[i]);
        }
        return xatolar == 0 ? 0 : 1;
    }
    std::cerr << "Holat topilmadi: " << id << "\n";
    return 2;
}

// ---------------------------------------------------------------- Qo'shimcha sinovlar

void bosh_tarix()
{
    HistoryModel m;
    TEKSHIR(m.bosh());
    TEKSHIR(m.hozir() == nullptr);
    TEKSHIR(!m.joriyIndeks());
    TEKSHIR(!m.orqaga());
    TEKSHIR(!m.oldinga());
    TEKSHIR(!m.canBack());
    TEKSHIR(!m.canForward());
    TEKSHIR(m.tarix().empty());
    TEKSHIR(!m.joriyniAlmashtirish("x"));
    TEKSHIR(!m.otish(1));
    TEKSHIR(!m.siljish(1));
    TEKSHIR(m.siljish(0));
    TEKSHIR(m.oldingilar(5).empty());
    TEKSHIR(m.keyingilar(5).empty());
}

void bitta_element()
{
    HistoryModel m;
    m.ochish("a");
    TENG(m.hajm(), std::size_t{1});
    TENG(*m.joriyIndeks(), std::size_t{0});
    TEKSHIR(!m.orqaga());
    TEKSHIR(!m.oldinga());
    TENG(m.hozir()->url, std::string("a"));
}

void chap_chegara()
{
    HistoryModel m;
    m.ochish("a");
    m.ochish("b");
    TEKSHIR(m.orqaga());
    TEKSHIR(!m.orqaga());
    TEKSHIR(!m.orqaga());
    TENG(m.hozir()->url, std::string("a"));
    TENG(*m.joriyIndeks(), std::size_t{0});
    TEKSHIR(m.canForward());
}

void ong_chegara()
{
    HistoryModel m;
    m.ochish("a");
    m.ochish("b");
    TEKSHIR(!m.oldinga());
    TEKSHIR(m.orqaga());
    TEKSHIR(m.oldinga());
    TEKSHIR(!m.oldinga());
    TENG(m.hozir()->url, std::string("b"));
    TENG(*m.joriyIndeks(), std::size_t{1});
}

void bitta_kesish()
{
    HistoryModel m;
    m.ochish("a");
    m.ochish("b");
    m.orqaga();
    m.ochish("c");
    TARIX(m, "a", "c");
    TEKSHIR(!m.canForward());
}

void ikkita_kesish()
{
    HistoryModel m;
    for (auto u : {"a", "b", "c"}) {
        m.ochish(u);
    }
    m.orqaga();
    m.orqaga();
    m.ochish("d");
    TARIX(m, "a", "d");
    TENG(*m.joriyIndeks(), std::size_t{1});
}

void takroriy_url()
{
    HistoryModel m;
    const auto id1 = m.ochish("a");
    m.ochish("b");
    const auto id3 = m.ochish("a");
    TEKSHIR(id1 != id3);
    TARIX(m, "a", "b", "a");
    // ID bo'yicha aynan birinchi «a» ga o'tamiz, URL bir xil bo'lsa ham.
    TEKSHIR(m.otish(id1));
    TENG(*m.joriyIndeks(), std::size_t{0});
    TENG(m.hozir()->id, id1);
    TEKSHIR(m.otish(id3));
    TENG(*m.joriyIndeks(), std::size_t{2});
    TEKSHIR(!m.otish(999));
    TENG(*m.joriyIndeks(), std::size_t{2});
}

void yangilash_qoshmaydi()
{
    HistoryModel m;
    HistorySync s(m);
    s.qabul({1, 0, "a"}, nullptr);
    // Qayta yuklash: dvigatel holati o'zgarmaydi -> model ham o'zgarmaydi.
    s.ishora(NavHint::QaytaYuklash);
    TENG(static_cast<int>(s.qabul({1, 0, "a"}, nullptr)), static_cast<int>(SyncNatija::OzgarishYoq));
    TENG(m.hajm(), std::size_t{1});
}

void redirect_bitta_yozuv()
{
    HistoryModel m;
    HistorySync s(m);
    s.qabul({1, 0, "http://a/"}, nullptr);
    // http://b -> 301 -> https://b/final: dvigatel bitta yozuv qayd etadi.
    s.qabul({2, 1, "https://b/final"}, nullptr);
    TARIX(m, "http://a/", "https://b/final");
    // JS redirect / replaceState: o'rin o'zgarmaydi, URL o'zgaradi.
    TENG(static_cast<int>(s.qabul({2, 1, "https://b/final2"}, nullptr)),
         static_cast<int>(SyncNatija::Almashtirildi));
    TARIX(m, "http://a/", "https://b/final2");
}

void xato_va_bekor()
{
    HistoryModel m;
    HistorySync s(m);
    s.qabul({1, 0, "a"}, nullptr);
    s.qabul({2, 1, "b"}, nullptr);
    s.qabul({3, 2, "c"}, nullptr);
    // Orqaga bosildi, lekin yuklash to'xtatildi (Esc) — dvigatel joyida qoldi.
    s.kutish(1);
    s.bekorQilish();
    s.qabul({3, 2, "c"}, nullptr);
    TARIX(m, "a", "b", "c");
    TENG(*m.joriyIndeks(), std::size_t{2});
    // Yangi manzil xato bilan tugadi va dvigatel yozuv qo'shmadi.
    s.ishora(NavHint::Yangi);
    s.qabul({3, 2, "c"}, nullptr);
    TENG(m.hajm(), std::size_t{3});
    // Oldinga yo'l ham buzilmaydi: orqaga qaytib, xatoli yuklashdan keyin.
    s.qabul({3, 1, "b"}, nullptr);
    s.qabul({3, 1, "b"}, nullptr);   // iframe yuklandi — asosiy freym o'zgarmadi
    TEKSHIR(m.canForward());
    TARIX(m, "a", "b", "c");
}

void yangi_vs_oldinga()
{
    // [a,b,c] da b turibmiz. Dvigatel: soni 3, o'rin 2.
    {
        HistoryModel m;
        HistorySync s(m);
        s.qabul({1, 0, "a"}, nullptr);
        s.qabul({2, 1, "b"}, nullptr);
        s.qabul({3, 2, "c"}, nullptr);
        s.qabul({3, 1, "b"}, nullptr);
        // URL c ga teng — bu «oldinga».
        TENG(static_cast<int>(s.qabul({3, 2, "c"}, nullptr)), static_cast<int>(SyncNatija::Siljidi));
        TARIX(m, "a", "b", "c");
    }
    {
        HistoryModel m;
        HistorySync s(m);
        s.qabul({1, 0, "a"}, nullptr);
        s.qabul({2, 1, "b"}, nullptr);
        s.qabul({3, 2, "c"}, nullptr);
        s.qabul({3, 1, "b"}, nullptr);
        // URL d — bu yangi sahifa, c o'chadi.
        TENG(static_cast<int>(s.qabul({3, 2, "d"}, nullptr)), static_cast<int>(SyncNatija::YangiYozuv));
        TARIX(m, "a", "b", "d");
        TEKSHIR(!m.canForward());
    }
    {
        // Dvigatel «yangi navigatsiya» degan bo'lsa, URL bir xil bo'lsa ham yangi yozuv.
        HistoryModel m;
        HistorySync s(m);
        s.qabul({1, 0, "a"}, nullptr);
        s.qabul({2, 1, "b"}, nullptr);
        s.qabul({2, 0, "a"}, nullptr);
        const auto eskiId = m.keyingilar(1).front().id;
        s.ishora(NavHint::Yangi);
        s.qabul({2, 1, "b"}, nullptr);
        TEKSHIR(m.hozir()->id != eskiId);
    }
}

void kutilgan_otish()
{
    HistoryModel m;
    HistorySync s(m);
    for (int i = 0; i < 5; ++i) {
        s.qabul({i + 1, i, std::string(1, static_cast<char>('a' + i))}, nullptr);
    }
    // Foydalanuvchi «Orqaga» ro'yxatidan 3 qadam orqadagini tanladi.
    s.kutish(1);
    TEKSHIR(s.kutilayotgan().has_value());
    s.qabul({5, 1, "b"}, nullptr);
    TENG(*m.joriyIndeks(), std::size_t{1});
    TEKSHIR(!s.kutilayotgan().has_value());
    TEKSHIR(m.canForward());
}

void spa_tarixi()
{
    // Bir hujjat ichidagi navigatsiya (#bo'lim, history.pushState) dvigatelda
    // alohida yozuv bo'ladi — demak modelda ham alohida yozuv: Orqaga uni qaytaradi.
    HistoryModel m;
    HistorySync s(m);
    s.qabul({1, 0, "https://yt/"}, nullptr);
    s.qabul({2, 1, "https://yt/watch?v=1"}, nullptr);   // pushState
    s.qabul({3, 2, "https://yt/watch?v=2"}, nullptr);   // pushState
    s.qabul({3, 2, "https://yt/watch?v=2&t=5"}, nullptr);   // replaceState
    TARIX(m, "https://yt/", "https://yt/watch?v=1", "https://yt/watch?v=2&t=5");
    s.qabul({3, 1, "https://yt/watch?v=1"}, nullptr);   // sahifa history.back() chaqirdi
    TEKSHIR(m.canForward());
    TENG(*m.joriyIndeks(), std::size_t{1});
}

void qayta_tiklash()
{
    HistoryModel m;
    HistorySync s(m);
    s.qabul({1, 0, "a"}, nullptr);
    s.qabul({2, 1, "b"}, nullptr);
    // Kutilmagan sakrash: dvigatelda 4 ta yozuv paydo bo'ldi.
    auto natija = s.qabul({4, 3, "z"}, [] { return std::vector<std::string>{"a", "b", "y", "z"}; });
    TENG(static_cast<int>(natija), static_cast<int>(SyncNatija::QaytaTiklandi));
    TARIX(m, "a", "b", "y", "z");
    TENG(*m.joriyIndeks(), std::size_t{3});
}

void takroriy_signal()
{
    // urlChanged, titleChanged, loadFinished — bitta navigatsiya uchun 3 signal.
    // Har birida surat olinadi, lekin yozuv faqat bir marta qo'shiladi.
    HistoryModel m;
    HistorySync s(m);
    for (int i = 0; i < 3; ++i) {
        s.qabul({1, 0, "a"}, nullptr);
    }
    for (int i = 0; i < 3; ++i) {
        s.qabul({2, 1, "b"}, nullptr);
    }
    TARIX(m, "a", "b");
}

void varaqlar_mustaqil()
{
    HistoryModel birinchi;
    HistoryModel ikkinchi;
    birinchi.ochish("a");
    birinchi.ochish("b");
    ikkinchi.ochish("x");
    birinchi.orqaga();
    birinchi.ochish("c");
    TARIX(birinchi, "a", "c");
    TARIX(ikkinchi, "x");
    TEKSHIR(!ikkinchi.canBack());
}

void iterator_umri()
{
    HistoryModel m;
    m.ochish("a");
    const Entry* a = m.hozir();
    m.ochish("b");
    m.ochish("c");
    m.orqaga();
    m.orqaga();
    // «a» yozuvining manzili o'zgarmagan: list tugunlari qo'shish/o'chirishda joyida qoladi.
    TEKSHIR(m.hozir() == a);
    m.ochish("d");   // b va c o'chdi, a qoldi
    m.orqaga();
    TEKSHIR(m.hozir() == a);

    // Ko'chirish: iterator yangi egasining ro'yxatini ko'rsatadi.
    HistoryModel yangi(std::move(m));
    TEKSHIR(yangi.hozir() == a);
    TEKSHIR(yangi.oldinga());
    TENG(yangi.hozir()->url, std::string("d"));
    TEKSHIR(m.bosh());
    TEKSHIR(!m.orqaga());
    TEKSHIR(!m.oldinga());
    m.ochish("q");   // eski obyekt qayta ishlatilishi mumkin
    TARIX(m, "q");

    // Bo'sh modelni ko'chirish: joriy yangi egasining end() iga teng bo'lishi kerak.
    HistoryModel bosh1;
    HistoryModel bosh2(std::move(bosh1));
    TEKSHIR(!bosh2.oldinga());
    bosh2.ochish("z");
    TARIX(bosh2, "z");

    // Ko'chirib tayinlash.
    HistoryModel t;
    t.ochish("t1");
    t = std::move(yangi);
    TARIX(t, "a", "d");
    TEKSHIR(t.orqaga());
    TENG(t.hozir()->url, std::string("a"));
}

void siljish_va_qoshnilar()
{
    HistoryModel m;
    for (auto u : {"a", "b", "c", "d", "e"}) {
        m.ochish(u);
    }
    TEKSHIR(!m.siljish(-5));
    TENG(*m.joriyIndeks(), std::size_t{4});
    TEKSHIR(m.siljish(-3));
    TENG(m.hozir()->url, std::string("b"));
    auto old = m.oldingilar(10);
    TENG(old.size(), std::size_t{1});
    TENG(old.front().url, std::string("a"));
    auto kel = m.keyingilar(2);
    TENG(kel.size(), std::size_t{2});
    TENG(kel[0].url, std::string("c"));
    TENG(kel[1].url, std::string("d"));
    TEKSHIR(!m.siljish(4));
    TEKSHIR(m.siljish(3));
    TENG(m.hozir()->url, std::string("e"));
}

// B01: tasodifiy 100 000 amal (boshlang'ich qiymat 1037) oddiy vektor etaloni bilan qiyoslanadi.
// Har qadamda qaytgan qiymat, uzunlik, joriy o'rin, joriy manzil va sarlavha; har 97 qadamda
// va oxirida butun ro'yxat (id, manzil, sarlavha) solishtiriladi.
void tasodifiy_etalon()
{
    std::mt19937 rng(1037);
    auto son = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); };
    HistoryModel m;
    std::vector<Entry> e;   // etalon
    std::size_t ej = 0;
    std::uint64_t eId = 1;
    int farq = 0;
    int joriyQadam = 0;
    int joriyAmal = 0;
    auto hisob = [&](bool shart) {
        if (!shart) {
            if (farq < 5) {
                std::cerr << "  farq qadam " << joriyQadam << " amal " << joriyAmal << " hajm " << e.size() << " ej " << ej << "\n";
            }
            ++farq;
        }
    };
    auto toliq = [&] {
        const auto t = m.tarix();
        hisob(t.size() == e.size());
        for (std::size_t i = 0; i < std::min(t.size(), e.size()); ++i) {
            hisob(t[i].id == e[i].id && t[i].url == e[i].url && t[i].title == e[i].title);
        }
    };
    for (int qadam = 0; qadam < 100000; ++qadam) {
        joriyQadam = qadam;
        const int amal = son(0, 99);
        joriyAmal = amal;
        if (amal < 30) {
            const std::string url = "https://s" + std::to_string(son(0, 40)) + ".test/";
            const std::string sarlavha = "S" + std::to_string(qadam);
            const auto id = m.ochish(url, sarlavha);
            if (!e.empty()) {
                e.erase(e.begin() + std::ptrdiff_t(ej) + 1, e.end());
            }
            e.push_back({eId, url, sarlavha});
            hisob(id == eId);
            ++eId;
            ej = e.size() - 1;
        } else if (amal < 48) {
            const bool k = !e.empty() && ej > 0;
            hisob(m.orqaga() == k);
            if (k) {
                --ej;
            }
        } else if (amal < 64) {
            const bool k = !e.empty() && ej + 1 < e.size();
            hisob(m.oldinga() == k);
            if (k) {
                ++ej;
            }
        } else if (amal < 76) {
            const long long q = son(-6, 6);
            const long long yangi = (long long)ej + q;
            // Nol qadam bo'sh tarixda ham bajarilgan hisoblanadi (hech narsa o'zgarmaydi).
            const bool k = q == 0 || (!e.empty() && yangi >= 0 && yangi < (long long)e.size());
            hisob(m.siljish(q) == k);
            if (k) {
                ej = std::size_t(yangi);
            }
        } else if (amal < 82) {
            const std::string url = "https://r" + std::to_string(son(0, 9)) + ".test/yangi";
            hisob(m.joriyniAlmashtirish(url) == !e.empty());
            if (!e.empty()) {
                e[ej].url = url;
            }
        } else if (amal < 88) {
            const std::string sarlavha = "T" + std::to_string(qadam);
            hisob(m.sarlavhaQoy(sarlavha) == !e.empty());
            if (!e.empty()) {
                e[ej].title = sarlavha;
            }
        } else if (amal < 99) {
            // Mavjud yozuvga yoki mavjud bo'lmagan ID ga o'tish.
            std::uint64_t id = eId + 5;
            std::size_t topildi = e.size();
            if (!e.empty() && son(0, 3) > 0) {
                topildi = std::size_t(son(0, int(e.size()) - 1));
                id = e[topildi].id;
            }
            const bool k = topildi < e.size();
            hisob(m.otish(id) == k);
            if (k) {
                ej = topildi;
            }
        } else if (son(0, 9) == 0) {
            m.tozalash();
            e.clear();
            ej = 0;
        }
        hisob(m.hajm() == e.size());
        hisob(m.bosh() == e.empty());
        if (e.empty()) {
            hisob(m.hozir() == nullptr && !m.joriyIndeks());
        } else {
            hisob(m.joriyIndeks() && *m.joriyIndeks() == ej);
            hisob(m.hozir() && m.hozir()->url == e[ej].url && m.hozir()->title == e[ej].title && m.hozir()->id == e[ej].id);
            hisob(m.canBack() == (ej > 0) && m.canForward() == (ej + 1 < e.size()));
        }
        if (qadam % 97 == 0) {
            toliq();
        }
    }
    toliq();
    TENG(farq, 0);
}

void sarlavha_va_tiklash()
{
    HistoryModel m;
    m.ochish("a", "A sahifa");
    m.sarlavhaQoy("Yangi sarlavha");
    TENG(m.hozir()->title, std::string("Yangi sarlavha"));
    m.tiklash({{0, "x", "X"}, {0, "y", "Y"}, {0, "z", "Z"}}, 1);
    TARIX(m, "x", "y", "z");
    TENG(*m.joriyIndeks(), std::size_t{1});
    TEKSHIR(m.canBack());
    TEKSHIR(m.canForward());
    m.tiklash({{0, "x", "X"}}, 99);   // chegaradan tashqari o'rin -> oxirgisi
    TENG(*m.joriyIndeks(), std::size_t{0});
    m.tiklash({}, 0);
    TEKSHIR(m.bosh());
}


// ------------------------------------------------------------------ tejamkorlik (uxlatish)

void uxlatish_qoidasi()
{
    using robin::SleepCandidate;
    using robin::SleepVerdict;
    using robin::sleepVerdict;
    const std::int64_t chegara = 30LL * 60 * 1000;
    SleepCandidate c;
    c.idleMs = chegara + 1;
    TEKSHIR(sleepVerdict(c, chegara, false) == SleepVerdict::Mumkin);
    // Vaqt o'tmagan: avtomatik — yo'q, qo'lda — ha.
    SleepCandidate yangi = c;
    yangi.idleMs = 1000;
    TEKSHIR(sleepVerdict(yangi, chegara, false) == SleepVerdict::HaliErta);
    TEKSHIR(sleepVerdict(yangi, chegara, true) == SleepVerdict::Mumkin);
    // Chegara o'chirilgan (0) — avtomatik hech qachon.
    TEKSHIR(sleepVerdict(c, 0, false) == SleepVerdict::HaliErta);
    // Himoyalar qo'lda bosilganda ham ishlaydi.
    auto bilan = [&](auto f, SleepVerdict kutilgan) {
        SleepCandidate x = c;
        f(x);
        TEKSHIR(sleepVerdict(x, chegara, false) == kutilgan);
        TEKSHIR(sleepVerdict(x, chegara, true) == kutilgan);
    };
    bilan([](SleepCandidate& x) { x.current = true; }, SleepVerdict::Joriy);
    bilan([](SleepCandidate& x) { x.dormant = true; }, SleepVerdict::AllaqachonUxlagan);
    bilan([](SleepCandidate& x) { x.newTab = true; }, SleepVerdict::YangiVaraq);
    bilan([](SleepCandidate& x) { x.loading = true; }, SleepVerdict::Yuklanmoqda);
    bilan([](SleepCandidate& x) { x.audible = true; }, SleepVerdict::Ovoz);
    bilan([](SleepCandidate& x) { x.capturing = true; }, SleepVerdict::Qongiroq);
    bilan([](SleepCandidate& x) { x.downloading = true; }, SleepVerdict::Yuklama);
    bilan([](SleepCandidate& x) { x.unsavedInput = true; }, SleepVerdict::SaqlanmaganMatn);
    // Bir nechta sabab bo'lsa, qo'ng'iroq ovozdan ustun (foydalanuvchi uchun muhimroq).
    bilan([](SleepCandidate& x) { x.audible = true; x.capturing = true; }, SleepVerdict::Qongiroq);
    // Har bir hukm uchun matn bor.
    for (int v = 0; v <= int(SleepVerdict::HaliErta); ++v) {
        TEKSHIR(!robin::sleepVerdictText(SleepVerdict(v)).empty());
    }
}


// ------------------------------------------------------------------ jonli bosh sahifa

bool yaqin(std::optional<double> v, double kutilgan)
{
    return v && std::fabs(*v - kutilgan) < 1e-9;
}

void jonli_son_ajratish()
{
    using robin::live::parseNumber;
    TEKSHIR(yaqin(parseNumber("12 500 so'm"), 12500));
    TEKSHIR(yaqin(parseNumber("12\xC2\xA0" "500\xC2\xA0so\xCA\xBCm"), 12500));   // NBSP
    TEKSHIR(yaqin(parseNumber("1\xE2\x80\xAF" "299,90 \xE2\x82\xAC"), 1299.90));   // tor bo'shliq, €
    TEKSHIR(yaqin(parseNumber("$1,299.99"), 1299.99));
    TEKSHIR(yaqin(parseNumber("1.234,50 €"), 1234.50));
    TEKSHIR(yaqin(parseNumber("Narxi: 1,299"), 1299));
    TEKSHIR(yaqin(parseNumber("12.500 so'm"), 12500));
    TEKSHIR(yaqin(parseNumber("3,5 %"), 3.5));
    TEKSHIR(yaqin(parseNumber("0.75"), 0.75));
    TEKSHIR(yaqin(parseNumber("\xE2\x88\x92" "3,5%"), -3.5));   // U+2212 minus
    TEKSHIR(yaqin(parseNumber("- $5"), -5));
    TEKSHIR(yaqin(parseNumber("1 234 567 so'm"), 1234567));
    TEKSHIR(yaqin(parseNumber("2024 yil 15 ta"), 2024));   // birinchi son
    // E01: bosh 0 dan keyingi ajratgich — kasr.
    TEKSHIR(yaqin(parseNumber("0.125"), 0.125));
    TEKSHIR(yaqin(parseNumber("0,005"), 0.005));
    TEKSHIR(yaqin(parseNumber("0.050 kg"), 0.05));
    TEKSHIR(yaqin(parseNumber("1,299.50"), 1299.50));
    TEKSHIR(yaqin(parseNumber("1.234,56"), 1234.56));
    // Noaniq «1,299»: avtomatik — ming; foydalanuvchi tanlasa — kasr.
    TEKSHIR(robin::live::ambiguousNumber("1,299"));
    TEKSHIR(robin::live::ambiguousNumber("1.250 so'm"));
    TEKSHIR(!robin::live::ambiguousNumber("0.125"));
    TEKSHIR(!robin::live::ambiguousNumber("1,299.50"));
    TEKSHIR(!robin::live::ambiguousNumber("12 500"));
    TEKSHIR(yaqin(parseNumber("1,299", robin::live::DecimalMark::Point), 1299));
    TEKSHIR(yaqin(parseNumber("1,299", robin::live::DecimalMark::Comma), 1.299));
    TEKSHIR(yaqin(parseNumber("1.250", robin::live::DecimalMark::Point), 1.25));
    TEKSHIR(yaqin(parseNumber("1.250", robin::live::DecimalMark::Comma), 1250));
    TEKSHIR(yaqin(parseNumber("1.234.567", robin::live::DecimalMark::Comma), 1234567));
    // Chegara: 0.125 → 0.050 tushsa (chegara 0.1) xabar bor; noto'g'ri o'qilsa 125/50 bo'lardi.
    TEKSHIR(robin::live::thresholdCrossed(parseNumber("0.125"), *parseNumber("0.050 kg"), {true, 0.1, true}));
    TEKSHIR(!parseNumber("narx yo'q"));
    TEKSHIR(!parseNumber(""));
    using robin::live::looksNumeric;
    TEKSHIR(looksNumeric("12 500 so'm"));
    TEKSHIR(looksNumeric("$1,299.99"));
    TEKSHIR(!looksNumeric("12:30"));
    TEKSHIR(!looksNumeric("12:30 - 14:45"));
    TEKSHIR(!looksNumeric("Toshkent - Samarqand, 2 ta joy, 3-vagon"));
    TEKSHIR(!looksNumeric("Kechikmoqda"));
}

void jonli_chegara_va_oraliq()
{
    using namespace robin::live;
    Threshold t{true, 10000, true};
    TEKSHIR(!thresholdCrossed(12000.0, 11000, t));
    TEKSHIR(thresholdCrossed(12000.0, 9500, t));
    TEKSHIR(thresholdCrossed(12000.0, 10000, t));      // teng — yetdi
    TEKSHIR(!thresholdCrossed(9500.0, 9000, t));       // allaqachon past edi: qayta xabar yo'q
    TEKSHIR(thresholdCrossed(std::nullopt, 9000, t));  // birinchi qiymat ham hisoblanadi
    TEKSHIR(!thresholdCrossed(12000.0, 9000, Threshold{}));
    Threshold up{true, 100, false};
    TEKSHIR(thresholdCrossed(90.0, 101, up));
    TEKSHIR(!thresholdCrossed(101.0, 120, up));
    TEKSHIR(yaqin(percentChange(200, 150), -25));
    TEKSHIR(!percentChange(0, 5));
    // Oraliq: 15 daqiqadan kam emas, 24 soatdan ko'p emas; xatoda ikki baravar.
    TENG(nextDelaySec(1, 0), std::int64_t(15 * 60));
    TENG(nextDelaySec(60, 0), std::int64_t(3600));
    TENG(nextDelaySec(60, 1), std::int64_t(7200));
    TENG(nextDelaySec(60, 3), std::int64_t(8 * 3600));
    TENG(nextDelaySec(60, 30), std::int64_t(24 * 3600));
    TENG(nextDelaySec(100000, 0), std::int64_t(24 * 3600));
    // Server «2 soatdan keyin» desa — undan oldin so'ralmaydi.
    TENG(nextDelaySec(15, 0, 7200), std::int64_t(7200));
    TENG(nextDelaySec(60 * 5, 0, 60), std::int64_t(5 * 3600));
    // Jadval farqi
    Table a{{"Poyezd", "Jo'nash"}, {"Afrosiyob", "07:28"}, {"Sharq", "08:05"}};
    Table b = a;
    TENG(changedCells(a, b), 0);
    b[1][1] = "07:45";
    TENG(changedCells(a, b), 1);
    b.push_back({"Nasaf", "09:10"});
    TENG(changedCells(a, b), 3);
}


void hudud_qoidalari()
{
    using namespace robin::capture;
    // Matn: chekinish saqlanadi, oxiridagi bo'shliq va ortiqcha bo'sh qatorlar olinadi.
    TENG(cleanTextBlock("\n\nint main() {   \r\n    return 0;\r\n}\n\n\n\nkeyin\n"),
         std::string("int main() {\n    return 0;\n}\n\nkeyin"));
    TENG(cleanTextBlock("a\xC2\xA0" "b\x01" "c"), std::string("a bc"));
    TENG(cleanTextBlock("\t\tx\t"), std::string("\t\tx"));
    TENG(cleanTextBlock("abcdef", 3), std::string("abc"));
    TENG(cleanTextBlock("\xD0\xBA\xD0\xB8\xD1\x82", 2), std::string("\xD0\xBA\xD0\xB8"));   // UTF-8 buzilmaydi
    // Rang
    TENG(hexColor(43, 108, 176), std::string("#2B6CB0"));
    TENG(rgbColor(43, 108, 176), std::string("rgb(43, 108, 176)"));
    TENG(hexColor(-5, 300, 0), std::string("#00FF00"));
    // Sonlar
    TEKSHIR(looksNumeric("12"));
    TEKSHIR(looksNumeric("-3.25"));
    TEKSHIR(looksNumeric("0.5"));
    TEKSHIR(looksNumeric("0"));
    TEKSHIR(!looksNumeric("007"));
    TEKSHIR(!looksNumeric("1e5"));
    TEKSHIR(!looksNumeric("12,5"));
    TEKSHIR(!looksNumeric("3."));
    TEKSHIR(!looksNumeric("=1+1"));
    TEKSHIR(!looksNumeric("12345678901234567"));
    // Jadvalni tartiblash
    const Table t = normalizeTable({{"Shahar", "", "Aholi"}, {" Toshkent\n", "", "3 000 000"}, {"", "", ""}, {"Samarqand"}});
    TENG(t.size(), std::size_t(3));
    TENG(t[0].size(), std::size_t(2));
    TENG(t[1][0], std::string("Toshkent"));
    TENG(t[2][1], std::string());
    // CSV va TSV
    const Table f = {{"=SUM(A1)", "a,b"}, {"1", "x\ty"}};
    const std::string csv = tableCsv(f);
    TEKSHIR(csv.rfind("\xEF\xBB\xBF", 0) == 0);
    TEKSHIR(csv.find("'=SUM(A1)") != std::string::npos);
    TEKSHIR(csv.find("\"a,b\"") != std::string::npos);
    TENG(tableTsv(f), std::string("=SUM(A1)\ta,b\r\n1\tx y\r\n"));
    // H06: CSV'da -15.4 ham son bo'lib qoladi (XLSX bilan bir xil hisob), 007 va uzun ID matn sifatida aynan.
    const std::string sonlar = tableCsv({{"-15.4", "20.4", "007", "1234567890123456789", "-007"}});
    TENG(sonlar, std::string("\xEF\xBB\xBF-15.4,20.4,007,1234567890123456789,'-007\r\n"));
    // Yordamchilar
    TENG(crc32("123456789"), std::uint32_t(0xCBF43926u));
    TENG(columnName(0), std::string("A"));
    TENG(columnName(25), std::string("Z"));
    TENG(columnName(26), std::string("AA"));
    TENG(columnName(701), std::string("ZZ"));
    TENG(xmlEscape("a<b & \"c\"\x02"), std::string("a&lt;b &amp; &quot;c&quot;"));
    // XLSX: ZIP tuzilmasi, fayl nomlari, son va matn kataklari, formula yo'q.
    const std::string x = tableXlsx({{"Nom", "Narx"}, {"Olma <qizil>", "12.5"}, {"=HYPERLINK(1)", "007"}});
    TEKSHIR(x.rfind("PK\x03\x04", 0) == 0);
    TEKSHIR(x.find("PK\x05\x06") != std::string::npos);
    for (const char* n : {"[Content_Types].xml", "_rels/.rels", "xl/workbook.xml", "xl/_rels/workbook.xml.rels", "xl/worksheets/sheet1.xml"}) {
        TEKSHIR(x.find(n) != std::string::npos);
    }
    TEKSHIR(x.find("<c r=\"B2\"><v>12.5</v></c>") != std::string::npos);
    TEKSHIR(x.find("Olma &lt;qizil&gt;") != std::string::npos);
    TEKSHIR(x.find("<c r=\"B3\" t=\"inlineStr\"><is><t xml:space=\"preserve\">007</t>") != std::string::npos);
    TEKSHIR(x.find("<f>") == std::string::npos);
    // Asosiy ranglar: 70% ko'k, 25% to'q sariq (biroz farqli tuslar bitta bo'ladi), 4% yashil, 1% dan kam qizil, shaffof hisobga olinmaydi.
    {
        std::vector<std::uint32_t> px;
        for (int i = 0; i < 700; ++i) px.push_back(0xFF2B6CB0u);
        for (int i = 0; i < 200; ++i) px.push_back(0xFFDD6B20u);
        for (int i = 0; i < 50; ++i) px.push_back(0xFFE06E22u);
        for (int i = 0; i < 45; ++i) px.push_back(0xFF38A169u);
        for (int i = 0; i < 5; ++i) px.push_back(0xFFFF0000u);
        for (int i = 0; i < 3000; ++i) px.push_back(0x00FFFFFFu);
        const std::vector<Swatch> d = dominantColors(px, 5);
        TENG(d.size(), std::size_t(3));
        TENG(hexColor(d[0].r, d[0].g, d[0].b), std::string("#2B6CB0"));
        TENG(d[0].count, std::size_t(700));
        TENG(d[1].count, std::size_t(250));
        TEKSHIR(d[1].r >= 0xDD && d[1].r <= 0xE0);
        TENG(d[2].count, std::size_t(45));
        TENG(dominantColors({}, 5).size(), std::size_t(0));
        TENG(dominantColors(px, 1).size(), std::size_t(1));
    }
    // Birinchi yozuvning CRC'si haqiqiy ma'lumotga mos.
    {
        auto rd32 = [&x](std::size_t p) {
            return std::uint32_t(static_cast<unsigned char>(x[p])) | std::uint32_t(static_cast<unsigned char>(x[p + 1])) << 8 |
                   std::uint32_t(static_cast<unsigned char>(x[p + 2])) << 16 | std::uint32_t(static_cast<unsigned char>(x[p + 3])) << 24;
        };
        const std::uint32_t crc = rd32(14), size = rd32(18);
        const std::size_t nameLen = std::size_t(static_cast<unsigned char>(x[26])) | std::size_t(static_cast<unsigned char>(x[27])) << 8;
        TENG(crc32(x.substr(30 + nameLen, size)), crc);
    }
}

void lugat_qoidalari()
{
    using namespace robin::dict;
    // So'zni tozalash: chetidagi tinish va qo'shtirnoqlar, apostroflar.
    TENG(cleanWord("  «o\xE2\x80\x98qish»,  "), std::string("o'qish"));
    TENG(cleanWord("(Erithacus rubecula)."), std::string("Erithacus rubecula"));
    TENG(cleanWord("don't"), std::string("don't"));
    TENG(cleanWord("C++"), std::string("C++"));
    TENG(cleanWord("C#"), std::string("C#"));
    TENG(cleanWord("\xE2\x80\x9CHello\xE2\x80\x9D \xE2\x80\x94"), std::string("Hello"));
    TENG(cleanWord("  bir\n\tikki   uch "), std::string("bir ikki uch"));
    TENG(cleanWord("...!!!"), std::string());
    TENG(cleanWord("f(x)"), std::string("f(x)"));
    TENG(cleanWord("=SUM(A1)."), std::string("SUM(A1)"));
    TENG(cleanWord("((a(b)))"), std::string("a(b)"));
    TENG(cleanWord("arr[i]"), std::string("arr[i]"));
    TENG(normalizeApostrophes("o\xCA\xBBzbek ma\xCA\xBCno"), std::string("o'zbek ma'no"));
    // Izoh: qatorlar saqlanadi, ortiqcha bo'sh qatorlar va bo'shliqlar yig'iladi, uzunlik cheklanadi.
    TENG(cleanNote("  bir   ikki \r\n\r\n\r\n  uch\n\t"), std::string("bir ikki\n\nuch"));
    TENG(cleanNote("\n\nfaqat\n"), std::string("faqat"));
    TENG(cleanNote(std::string(600, 'a')).size(), kMaxNoteChars);
    TENG(cleanNote("abc\ndefgh", 6), std::string("abc\nde"));
    TENG(wordCount("bir ikki uch"), std::size_t(3));
    TENG(charCount("o\xE2\x80\x98q"), std::size_t(3));
    TENG(charCount("\xD0\xBA\xD0\xB8\xD1\x82\xD0\xBE\xD0\xB1"), std::size_t(5));   // kitob (kirill)
    // Cheklovlar
    TEKSHIR(wordProblem("robin").empty());
    TEKSHIR(wordProblem("bir ikki uch tort besh olti").empty());
    TEKSHIR(!wordProblem("bir ikki uch tort besh olti yetti").empty());
    TEKSHIR(!wordProblem("").empty());
    TEKSHIR(!wordProblem(std::string(81, 'a')).empty());
    TEKSHIR(wordProblem(std::string(80, 'a')).empty());
    // Daraja
    TEKSHIR(parseLevel("yangi") == Level::New);
    TEKSHIR(parseLevel("organyapman") == Level::Learning);
    TEKSHIR(parseLevel("bilaman") == Level::Known);
    TEKSHIR(!parseLevel("Bilaman").has_value());
    TENG(std::string(levelKey(Level::Learning)), std::string("organyapman"));
    // Til belgisi
    TENG(cleanLang("en"), std::string("en"));
    TENG(cleanLang("uz-Latn"), std::string("uz-Latn"));
    TENG(cleanLang("e"), std::string());
    TENG(cleanLang("en\"><script"), std::string());
    // CSV: qo'shtirnoq, vergul, qator uzilishi va formula himoyasi
    TENG(csvField("oddiy"), std::string("oddiy"));
    TENG(csvField("a,b"), std::string("\"a,b\""));
    TENG(csvField("u \"dedi\""), std::string("\"u \"\"dedi\"\"\""));
    TENG(csvField("=HYPERLINK(1)"), std::string("'=HYPERLINK(1)"));
    TENG(csvField("+1,2"), std::string("\"'+1,2\""));
    // H06: aniq manfiy son son bo'lib qoladi; bosh nol, uzun ID va boshqa «-» matnlar himoyalanadi.
    TENG(csvField("-5"), std::string("-5"));
    TENG(csvField("-15.4"), std::string("-15.4"));
    TENG(csvField("-0.5"), std::string("-0.5"));
    TENG(csvField("-007"), std::string("'-007"));
    TENG(csvField("-1234567890123456"), std::string("'-1234567890123456"));
    TENG(csvField("-15,4"), std::string("\"'-15,4\""));
    TENG(csvField("-1e5"), std::string("'-1e5"));
    TENG(csvField("-"), std::string("'-"));
    TENG(csvField("- ro'yxat"), std::string("'- ro'yxat"));
    TENG(csvField("+998901234567"), std::string("'+998901234567"));
    // H03: asl «'» bilan boshlangan qiymat qaytariluvchi saqlanadi.
    TENG(csvField("'+998"), std::string("''+998"));
    TENG(csvField("'@book"), std::string("''@book"));
    TENG(csvField("'oddiy"), std::string("''oddiy"));
    TENG(uncsvField("'=HYPERLINK(1)"), std::string("=HYPERLINK(1)"));
    TENG(uncsvField("''+998"), std::string("'+998"));
    TENG(uncsvField("-15.4"), std::string("-15.4"));
    for (const std::string& asl : {std::string("'+998"), std::string("'@book"), std::string("'oddiy"), std::string("''ikki"),
                                   std::string("+998"), std::string("@book"), std::string("=1+1"), std::string("-15.4"),
                                   std::string("-007"), std::string("'"), std::string("o'zbek"), std::string("\tTAB")}) {
        const auto back = parseCsv(csvLine({asl}));
        TEKSHIR(back.has_value() && back->size() == 1 && (*back)[0].size() == 1);
        if (back && !back->empty() && !(*back)[0].empty()) {
            TENG(uncsvField((*back)[0][0]), asl);
        }
    }
    // Eski (1-format) fayllar: faqat formula belgisi oldidagi «'» olinadi.
    TENG(uncsvField("'oddiy", false), std::string("'oddiy"));
    TENG(uncsvField("'+998", false), std::string("+998"));
    const std::string line = csvLine({"so'z", "izoh, vergul bilan", "ikki\nqator", "=1+1"});
    TENG(line, std::string("so'z,\"izoh, vergul bilan\",\"ikki\nqator\",'=1+1\r\n"));
    const auto rows = parseCsv("\xEF\xBB\xBF" "a,b\r\n" + line + "\n\"oxiri\",\"\"\"q\"\"\"");
    TEKSHIR(rows.has_value());
    if (rows) {
        TENG(rows->size(), std::size_t(3));
        TENG((*rows)[0].size(), std::size_t(2));
        TENG((*rows)[0][0], std::string("a"));
        TENG((*rows)[1].size(), std::size_t(4));
        TENG((*rows)[1][1], std::string("izoh, vergul bilan"));
        TENG((*rows)[1][2], std::string("ikki\nqator"));
        TENG(uncsvField((*rows)[1][3]), std::string("=1+1"));
        TENG((*rows)[2][1], std::string("\"q\""));
    }
    TEKSHIR(!parseCsv("a,\"yopilmagan\nqator").has_value());
    const auto empty = parseCsv("");
    TEKSHIR(empty.has_value() && empty->empty());
}

void sayt_qoidalari()
{
    using namespace robin::site;
    TEKSHIR(validSelector("#main > div:nth-of-type(2) > aside:nth-of-type(1)"));
    TEKSHIR(validSelector("main:nth-of-type(1) > section:nth-of-type(3)"));
    TEKSHIR(validSelector("#tavsiyalar"));
    TEKSHIR(validSelector("my-widget:nth-of-type(12)"));
    TEKSHIR(!validSelector(""));
    TEKSHIR(!validSelector("body:nth-of-type(1)"));
    TEKSHIR(!validSelector("html"));
    TEKSHIR(!validSelector("div{color:red}"));
    TEKSHIR(!validSelector("div:nth-of-type(1) > #b"));
    TEKSHIR(!validSelector("div:nth-of-type(0)"));
    TEKSHIR(!validSelector("div, script"));
    TEKSHIR(!validSelector("[onclick]"));
    TEKSHIR(!validSelector("div:nth-of-type(1)>p:nth-of-type(1)"));
    TEKSHIR(!validSelector("div:has(input)"));
    TEKSHIR(!validSelector(".reklama"));
    TEKSHIR(validColor("#1A2b3c"));
    TEKSHIR(!validColor("red"));
    TEKSHIR(!validColor("#12345"));
    TEKSHIR(!validColor("#12345g"));
    TEKSHIR(!validColor("url(x)"));
    TEKSHIR(validDomain("kun.uz"));
    TEKSHIR(validDomain("m.youtube.com"));
    TEKSHIR(!validDomain("www.kun.uz"));
    TEKSHIR(!validDomain("Kun.uz"));
    TEKSHIR(!validDomain("kun..uz"));
    TEKSHIR(!validDomain("kun.uz/yangilik"));
    TEKSHIR(domainKey("WWW.Kun.UZ") == "kun.uz");
    TEKSHIR(parseAction("hide") == Action::Hide);
    TEKSHIR(!parseAction("script").has_value());
    TEKSHIR(std::string(actionName(Action::Divider)) == "divider");
    TEKSHIR(isBlock(Action::Note) && !isBlock(Action::Hide));
    TEKSHIR(cleanText("  Salom\n\tdunyo  ") == "Salom dunyo");
    TEKSHIR(cleanText("abc\x01" "def") == "abc def");
    TEKSHIR(cleanText("o\xCA\xBBzbek tili", 6) == "o\xCA\xBBzbek");   // 6 ta kod nuqtasi
    TEKSHIR(cleanText(std::string(500, 'a')).size() == kMaxTextChars);
    TEKSHIR(cleanText("<script>alert(1)</script>") == "<script>alert(1)</script>");   // matn sifatida qoladi
}

// B02: dvigatel tarixi to'lib eng eski yozuvni tashladi: [A,B2] → [B2,C].
void tarix_tolganda()
{
    HistoryModel m;
    HistorySync s(m);
    s.qabul({1, 0, "A"}, nullptr);
    s.qabul({2, 1, "B2"}, nullptr);
    TARIX(m, "A", "B2");
    s.ishora(NavHint::Yangi);
    s.qabul({2, 1, "C"}, [] { return std::vector<std::string>{"B2", "C"}; });
    TARIX(m, "B2", "C");
    TENG(*m.joriyIndeks(), std::size_t{1});
    // Oddiy qayta yuklash yangi yozuv yaratmaydi.
    s.ishora(NavHint::QaytaYuklash);
    TENG(static_cast<int>(s.qabul({2, 1, "C"}, [] { return std::vector<std::string>{"B2", "C"}; })),
         static_cast<int>(SyncNatija::OzgarishYoq));
    TARIX(m, "B2", "C");
    // Yangi navigatsiyada redirect (qo'shni o'zgarmagan) — tez yo'l: almashtiriladi.
    s.ishora(NavHint::Yangi);
    TENG(static_cast<int>(s.qabul({2, 1, "C2"}, [] { return std::vector<std::string>{"B2", "C2"}; })),
         static_cast<int>(SyncNatija::Almashtirildi));
    TARIX(m, "B2", "C2");
}

// B03: oldinga o'tilgan B sahifasi B2 ga yo'naltirdi — bitta signal yetarli.
void oldinga_redirect()
{
    HistoryModel m;
    HistorySync s(m);
    s.qabul({1, 0, "A"}, nullptr);
    s.qabul({2, 1, "B"}, nullptr);
    s.kutish(0);
    s.qabul({2, 0, "A"}, nullptr);
    s.kutish(1);
    s.qabul({2, 1, "B2"}, nullptr);
    TARIX(m, "A", "B2");
    TENG(*m.joriyIndeks(), std::size_t{1});
    TENG(m.oldingilar(1).front().url, std::string("A"));
}

// H08: kasrli masshtabda mantiqiy nuqta va hudud rasm piksellariga to'g'ri o'tadi.
void hudud_masshtab()
{
    using namespace robin::capture;
    // 100%: o'zgarishsiz.
    TENG(pixelAt(0, 1.0, 100), 0);
    TENG(pixelAt(57, 1.0, 100), 57);
    // 125%: mantiqiy piksel markazi ((x+0.5)*1.25).
    TENG(pixelAt(0, 1.25, 200), 0);
    TENG(pixelAt(1, 1.25, 200), 1);
    TENG(pixelAt(2, 1.25, 200), 3);
    TENG(pixelAt(3, 1.25, 200), 4);
    TENG(pixelAt(4, 1.25, 200), 5);
    // 150% va 200%.
    TENG(pixelAt(1, 1.5, 200), 2);
    TENG(pixelAt(2, 1.5, 200), 3);
    TENG(pixelAt(3, 2.0, 200), 7);
    // Chegara: rasmdan tashqariga chiqmaydi.
    TENG(pixelAt(99, 1.5, 150), 149);
    TENG(pixelAt(-3, 1.5, 150), 0);
    TENG(pixelAt(5, 1.5, 0), -1);
    // Hudud: 125% da x=2..5 (eni 4) → [2.5, 7.5) → 2..7 piksel (6 ta), siljishsiz.
    PixelRect r = pixelRect(2, 2, 4, 4, 1.25, 100, 100);
    TENG(r.x, 2);
    TENG(r.w, 6);
    // Butun songa tushadigan chegara ortiqcha piksel qo'shmaydi: 4*1.25 = 5, 8*1.25 = 10.
    r = pixelRect(4, 0, 4, 8, 1.25, 100, 100);
    TENG(r.x, 5);
    TENG(r.w, 5);
    TENG(r.h, 10);
    // 150%: 10×10 → 15×15; ketma-ket ikki hudud orasida bo'shliq yo'q.
    r = pixelRect(10, 10, 10, 10, 1.5, 100, 100);
    TENG(r.x, 15);
    TENG(r.w, 15);
    const PixelRect a = pixelRect(0, 0, 3, 1, 1.5, 100, 100);
    const PixelRect b = pixelRect(3, 0, 3, 1, 1.5, 100, 100);
    TEKSHIR(a.x + a.w >= b.x);
    // Rasm chetida kesiladi.
    r = pixelRect(90, 90, 20, 20, 1.5, 140, 140);
    TENG(r.x, 135);
    TENG(r.w, 5);
    r = pixelRect(200, 0, 5, 5, 1.5, 140, 140);
    TENG(r.w, 0);
}

const std::map<std::string, std::function<void()>>& sinovlar()
{
    static const std::map<std::string, std::function<void()>> s = {
        {"bosh_tarix", bosh_tarix},
        {"bitta_element", bitta_element},
        {"chap_chegara", chap_chegara},
        {"ong_chegara", ong_chegara},
        {"bitta_kesish", bitta_kesish},
        {"ikkita_kesish", ikkita_kesish},
        {"takroriy_url", takroriy_url},
        {"yangilash_qoshmaydi", yangilash_qoshmaydi},
        {"redirect_bitta_yozuv", redirect_bitta_yozuv},
        {"xato_va_bekor", xato_va_bekor},
        {"yangi_vs_oldinga", yangi_vs_oldinga},
        {"kutilgan_otish", kutilgan_otish},
        {"spa_tarixi", spa_tarixi},
        {"qayta_tiklash", qayta_tiklash},
        {"takroriy_signal", takroriy_signal},
        {"varaqlar_mustaqil", varaqlar_mustaqil},
        {"iterator_umri", iterator_umri},
        {"siljish_va_qoshnilar", siljish_va_qoshnilar},
        {"sarlavha_va_tiklash", sarlavha_va_tiklash},
        {"tasodifiy_etalon", tasodifiy_etalon},
        {"uxlatish_qoidasi", uxlatish_qoidasi},
        {"jonli_son_ajratish", jonli_son_ajratish},
        {"jonli_chegara_va_oraliq", jonli_chegara_va_oraliq},
        {"sayt_qoidalari", sayt_qoidalari},
        {"lugat_qoidalari", lugat_qoidalari},
        {"hudud_qoidalari", hudud_qoidalari},
        {"hudud_masshtab", hudud_masshtab},
        {"tarix_tolganda", tarix_tolganda},
        {"oldinga_redirect", oldinga_redirect},
    };
    return s;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc >= 2 && std::string(argv[1]) == "list") {
        for (const auto& [nom, _] : sinovlar()) {
            std::cout << nom << "\n";
        }
        return 0;
    }
    if (argc >= 4 && std::string(argv[1]) == "case") {
        const int natija = jsonHolat(std::stoi(argv[2]), argv[3]);
        std::cout << "JSON holat " << argv[2] << ": " << (natija == 0 ? "O'TDI" : "XATO") << "\n";
        return natija;
    }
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
