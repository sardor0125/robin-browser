// HistoryModel — bitta varaqning «Orqaga / Oldinga» tarixi.
//
// Bu fayl sof standart C++20. Qt, tarmoq yoki interfeysga bog'liq emas,
// shuning uchun -DROBIN_BUILD_GUI=OFF bilan ham yig'iladi va sinaladi.
//
// Asl metod nomlari materials/reference/main.cpp dagi Brauzer klassidan olingan:
//   ochish(url)  — yangi sahifa ochish (oldinga yo'l kesiladi)
//   orqaga()     — bir qadam orqaga
//   oldinga()    — bir qadam oldinga
//   hozir()      — joriy yozuv
//   tarix()      — barcha yozuvlar ro'yxati
// Qo'shimcha: canBack(), canForward(), joriyIndeks(), otish(id) va boshqalar.
#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <optional>
#include <string>
#include <vector>

namespace robin {

// Tarixdagi bitta tashrif. Bir xil URL ikki marta ochilsa, ikkita alohida
// yozuv bo'ladi va ularni faqat `id` farqlaydi.
struct Entry {
    std::uint64_t id = 0;   // Shu varaq ichida takrorlanmaydigan raqam
    std::string url;
    std::string title;
};

class HistoryModel {
public:
    using List = std::list<Entry>;

    HistoryModel() = default;

    // Nusxalash taqiqlangan: nusxadagi iterator eski ro'yxatni ko'rsatib qolishi
    // mumkin edi. Varaq tarixini nusxalash kerak bo'lsa, tarix() orqali qiling.
    HistoryModel(const HistoryModel&) = delete;
    HistoryModel& operator=(const HistoryModel&) = delete;

    // Ko'chirish xavfsiz: tugunlar yangi egaga o'tadi va iterator yangi
    // ro'yxatni ko'rsatadi. Eski obyekt bo'sh, lekin to'g'ri holatda qoladi.
    HistoryModel(HistoryModel&& boshqa) noexcept;
    HistoryModel& operator=(HistoryModel&& boshqa) noexcept;

    // Yangi navigatsiya. Joriy sahifadan keyingi yozuvlar o'chadi. Qaytaradi: yangi yozuv ID si.
    std::uint64_t ochish(const std::string& url, const std::string& title = {});

    // Bir qadam orqaga / oldinga. Chegarada hech narsa o'zgarmaydi va false qaytadi.
    bool orqaga();
    bool oldinga();

    // Joriy yozuv. Tarix bo'sh bo'lsa nullptr.
    const Entry* hozir() const;

    // Barcha yozuvlar boshidan oxirigacha (n ta element uchun O(n)).
    std::vector<Entry> tarix() const;

    bool canBack() const;
    bool canForward() const;
    bool bosh() const { return sahifalar.empty(); }
    std::size_t hajm() const { return sahifalar.size(); }

    // Joriy yozuv o'rni (0 dan). Tarix bo'sh bo'lsa std::nullopt.
    // Indeks iterator bilan birga yangilanadi, uni topish uchun ro'yxat aylanmaydi.
    std::optional<std::size_t> joriyIndeks() const;

    // Joriy yozuvning manzilini almashtiradi (redirect yoki history.replaceState).
    // Yangi yozuv qo'shilmaydi, oldinga yo'l saqlanadi.
    bool joriyniAlmashtirish(const std::string& url);

    // Joriy yozuv sarlavhasini yangilaydi.
    bool sarlavhaQoy(const std::string& title);

    // ID bo'yicha yozuvga o'tish (masalan, «Orqaga» tugmasining ro'yxatidan).
    // Joriy joydan ikki tomonga qadam-baqadam yuradi: k qadam uchun O(k).
    bool otish(std::uint64_t id);

    // `qadam` manfiy bo'lsa orqaga, musbat bo'lsa oldinga shuncha qadam.
    // Hammasi bajarilmasa hech narsa o'zgarmaydi.
    bool siljish(long long qadam);

    // Joriydan oldingi (eng yaqini birinchi) yoki keyingi yozuvlar, ko'pi bilan `soni` ta.
    std::vector<Entry> oldingilar(std::size_t soni) const;
    std::vector<Entry> keyingilar(std::size_t soni) const;

    // Tarixni butunlay almashtirish (sessiyani tiklashda).
    // `joriyOrin` yozuvlar soni ichida bo'lishi kerak, aks holda oxirgisi tanlanadi.
    void tiklash(const std::vector<Entry>& yozuvlar, std::size_t joriyOrin);

    void tozalash();

private:
    List sahifalar;
    // Bo'sh ro'yxatda joriy == sahifalar.end(). Aks holda haqiqiy yozuvni ko'rsatadi.
    List::iterator joriy = sahifalar.end();
    std::size_t indeks = 0;        // joriy yozuvning o'rni (bo'sh bo'lsa ma'nosiz)
    std::uint64_t keyingiId = 1;   // har bir yangi yozuvga beriladigan ID
};

} // namespace robin
