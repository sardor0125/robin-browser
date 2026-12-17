#include "HistorySync.h"

namespace robin {

bool HistorySync::modelMos(const EngineSnapshot& s) const
{
    if (s.soni <= 0) {
        return model_.bosh();
    }
    const auto idx = model_.joriyIndeks();
    return model_.hajm() == static_cast<std::size_t>(s.soni) && idx.has_value()
           && *idx == static_cast<std::size_t>(s.joriy);
}

SyncNatija HistorySync::qaytaTiklash(const EngineSnapshot& s,
                                     const std::function<std::vector<std::string>()>& dvigatelUrllari)
{
    // Kutilmagan holat (masalan, dvigatel eski yozuvlarni o'zi qisqartirdi).
    // Bunday paytda dvigatel ro'yxatini haqiqat deb olib, modelni qayta quramiz.
    std::vector<Entry> yozuvlar;
    if (dvigatelUrllari) {
        for (const auto& url : dvigatelUrllari()) {
            yozuvlar.push_back(Entry{0, url, {}});
        }
    }
    if (yozuvlar.empty() && s.soni > 0) {
        yozuvlar.push_back(Entry{0, s.url, {}});
    }
    model_.tiklash(yozuvlar, s.joriy < 0 ? 0 : static_cast<std::size_t>(s.joriy));
    oldingi_ = s;
    kutilayotgan_.reset();
    hint_ = NavHint::Noaniq;
    return SyncNatija::QaytaTiklandi;
}

SyncNatija HistorySync::qabul(const EngineSnapshot& s,
                              const std::function<std::vector<std::string>()>& dvigatelUrllari)
{
    const EngineSnapshot old = oldingi_;

    // Dvigatel hali hech narsa qayd etmagan (masalan, birinchi sahifa yuklanmoqda
    // yoki yuklanmay xato berdi). Model bo'sh qoladi.
    if (s.soni <= 0) {
        if (!model_.bosh()) {
            return qaytaTiklash(s, dvigatelUrllari);
        }
        oldingi_ = s;
        return SyncNatija::OzgarishYoq;
    }

    // Oldingi qadamda model va dvigatel mos bo'lmasa, darhol tiklaymiz.
    if (!modelMos(old)) {
        return qaytaTiklash(s, dvigatelUrllari);
    }

    SyncNatija natija = SyncNatija::OzgarishYoq;

    const bool joyidaQoldi = (s.soni == old.soni && s.joriy == old.joriy);
    const bool yangiBolishiMumkin = (s.joriy == old.joriy + 1 && s.soni == s.joriy + 1);
    const bool siljishBolishiMumkin = (s.soni == old.soni && s.joriy != old.joriy
                                       && s.joriy >= 0 && s.joriy < s.soni);

    if (joyidaQoldi) {
        // Qayta yuklash, xato, iframe yoki bekor qilish: yozuvlar soni o'zgarmaydi.
        // Faqat URL o'zgargan bo'lsa (redirect yoki replaceState) joriyni almashtiramiz.
        const Entry* hozir = model_.hozir();
        if (hozir && hozir->url != s.url) {
            // B02: yangi navigatsiya, lekin son ham o'rin ham o'zgarmadi — dvigatel tarixi to'lgan
            // bo'lib eng eski yozuvni tashlagan bo'lishi mumkin ([A,B2] → [B2,C]). Oldingi qo'shni
            // dvigateldagidan farq qilsa ro'yxat qayta olinadi. Oddiy redirectda tez yo'l qoladi.
            if (hint_ == NavHint::Yangi && s.joriy > 0 && dvigatelUrllari) {
                const auto urls = dvigatelUrllari();
                const auto oldingi = model_.oldingilar(1);
                if (urls.size() == static_cast<std::size_t>(s.soni)
                    && (oldingi.empty() || oldingi.front().url != urls[static_cast<std::size_t>(s.joriy) - 1])) {
                    return qaytaTiklash(s, [urls] { return urls; });
                }
            }
            model_.joriyniAlmashtirish(s.url);
            natija = SyncNatija::Almashtirildi;
        }
    } else if (yangiBolishiMumkin && siljishBolishiMumkin) {
        // Ikki xil tushunish mumkin: oldinga bir qadam yoki orqaga qaytgach yangi
        // sahifa ochildi (dvigatel eski «oldinga» yozuvini almashtirdi).
        bool tarixBoylab = false;
        if (hint_ == NavHint::TarixBoylab || kutilayotgan_ == s.joriy) {
            tarixBoylab = true;
        } else if (hint_ == NavHint::Yangi) {
            tarixBoylab = false;
        } else {
            const auto keyingi = model_.keyingilar(1);
            tarixBoylab = !keyingi.empty() && keyingi.front().url == s.url;
        }
        if (tarixBoylab) {
            model_.siljish(1);
            // B03: oldinga o'tilgan sahifa boshqa manzilga yo'naltirgan bo'lsa joriy yozuv shu
            // signalning o'zidayoq yangilanadi (ikkinchi signal kutilmaydi).
            const Entry* hozir = model_.hozir();
            if (hozir && hozir->url != s.url) {
                model_.joriyniAlmashtirish(s.url);
            }
            natija = SyncNatija::Siljidi;
        } else {
            model_.ochish(s.url);
            natija = SyncNatija::YangiYozuv;
        }
    } else if (yangiBolishiMumkin) {
        // Yangi tashrif: oldinga yo'l (bo'lsa) kesiladi, yozuv oxiriga qo'shiladi.
        model_.ochish(s.url);
        natija = SyncNatija::YangiYozuv;
    } else if (siljishBolishiMumkin) {
        // Mavjud yozuvlar orasida yurish: orqaga, oldinga yoki ro'yxatdan tanlash.
        model_.siljish(static_cast<long long>(s.joriy) - old.joriy);
        const Entry* hozir = model_.hozir();
        if (hozir && hozir->url != s.url) {
            // Qaytilgan sahifa boshqa manzilga yo'naltirgan bo'lishi mumkin.
            model_.joriyniAlmashtirish(s.url);
        }
        natija = SyncNatija::Siljidi;
    } else {
        return qaytaTiklash(s, dvigatelUrllari);
    }

    oldingi_ = s;
    if (natija != SyncNatija::OzgarishYoq) {
        hint_ = NavHint::Noaniq;
    }
    if (kutilayotgan_ && *kutilayotgan_ == s.joriy) {
        kutilayotgan_.reset();
    }
    if (!modelMos(s)) {
        return qaytaTiklash(s, dvigatelUrllari);
    }
    return natija;
}

} // namespace robin
