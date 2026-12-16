// HistorySync — brauzer dvigateli (Chromium) xabar bergan holatni HistoryModel ga
// to'g'ri yozuv sifatida tushiradi.
//
// Nega kerak: dvigatel bitta navigatsiya uchun urlChanged, loadFinished,
// titleChanged kabi bir nechta signal yuboradi. Har signalda ro'yxatga yozuv
// qo'shsak, tarix buziladi. Shuning uchun har safar dvigatelning «tarix
// surati»ni (yozuvlar soni, joriy o'rin, joriy URL) oldingi surat bilan
// solishtiramiz va faqat haqiqiy o'zgarishni modelga yozamiz:
//
//   soni va o'rin o'zgarmagan, URL o'zgargan  -> joriy yozuv almashtirildi
//                                                (redirect, history.replaceState)
//   o'rin +1 va u oxirgi yozuv                -> yangi tashrif: model.ochish()
//   soni o'zgarmagan, o'rin siljigan          -> orqaga/oldinga: model.siljish()
//   hech narsa o'zgarmagan                    -> qayta yuklash, xato, bekor qilish,
//                                                iframe: tarixga tegilmaydi
//   boshqa har qanday holat                   -> dvigatel ro'yxatidan qayta tiklash
//
// Bu klass ham sof C++ — uni Qt'siz sinash mumkin.
#pragma once

#include "HistoryModel.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace robin {

// Dvigatel tarixining bir lahzadagi holati.
struct EngineSnapshot {
    int soni = 0;          // dvigatel tarixidagi yozuvlar soni
    int joriy = -1;        // joriy o'rin (bo'sh bo'lsa -1)
    std::string url;       // joriy yozuvning manzili
};

// Navigatsiya boshlanganda dvigatel aytgan turi (bo'lsa).
enum class NavHint {
    Noaniq,         // ma'lumot yo'q
    Yangi,          // havola, manzil satri, forma — yangi tashrif
    TarixBoylab,    // orqaga/oldinga (tugma yoki sahifaning history.back())
    QaytaYuklash    // F5 / Ctrl+R
};

enum class SyncNatija {
    OzgarishYoq,
    YangiYozuv,
    Almashtirildi,
    Siljidi,
    QaytaTiklandi
};

class HistorySync {
public:
    explicit HistorySync(HistoryModel& model) : model_(model) {}

    // Navigatsiya boshlanishida chaqiriladi (asosiy freym uchun).
    void ishora(NavHint hint) { hint_ = hint; }

    // Foydalanuvchi orqaga/oldinga/ro'yxatdan tanlaganda kutilayotgan o'rin.
    void kutish(int dvigatelOrni) { kutilayotgan_ = dvigatelOrni; hint_ = NavHint::TarixBoylab; }
    std::optional<int> kutilayotgan() const { return kutilayotgan_; }

    // Yuklash to'xtatildi yoki xato bilan tugadi va o'tish sodir bo'lmadi.
    // Kutilayotgan holat bekor qilinadi, model esa joyida qoladi.
    void bekorQilish() { kutilayotgan_.reset(); hint_ = NavHint::Noaniq; }

    // Asosiy funksiya. `dvigatelUrllari` faqat qayta tiklash kerak bo'lganda chaqiriladi.
    SyncNatija qabul(const EngineSnapshot& s,
                     const std::function<std::vector<std::string>()>& dvigatelUrllari);

    // Dvigatel tarixi tashqaridan almashtirilganda (sessiya tiklandi) boshlang'ich surat.
    void suratniQayta(const EngineSnapshot& s) { oldingi_ = s; kutilayotgan_.reset(); hint_ = NavHint::Noaniq; }

    const EngineSnapshot& oldingiSurat() const { return oldingi_; }

private:
    SyncNatija qaytaTiklash(const EngineSnapshot& s,
                            const std::function<std::vector<std::string>()>& dvigatelUrllari);
    bool modelMos(const EngineSnapshot& s) const;

    HistoryModel& model_;
    EngineSnapshot oldingi_;
    NavHint hint_ = NavHint::Noaniq;
    std::optional<int> kutilayotgan_;
};

} // namespace robin
