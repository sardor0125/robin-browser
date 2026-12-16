#include "HistoryModel.h"

#include <iterator>
#include <utility>

namespace robin {

HistoryModel::HistoryModel(HistoryModel&& boshqa) noexcept
    : sahifalar(std::move(boshqa.sahifalar)),
      indeks(boshqa.indeks),
      keyingiId(boshqa.keyingiId)
{
    // std::list ko'chirilganda tugunlar shu obyektga o'tadi va end() dan boshqa
    // iteratorlar yaroqli qoladi. end() esa har ro'yxatniki alohida, shuning uchun
    // bo'sh holatda iteratorni o'zimizning end() ga qayta qo'yamiz.
    joriy = sahifalar.empty() ? sahifalar.end() : boshqa.joriy;
    boshqa.sahifalar.clear();
    boshqa.joriy = boshqa.sahifalar.end();
    boshqa.indeks = 0;
}

HistoryModel& HistoryModel::operator=(HistoryModel&& boshqa) noexcept
{
    if (this == &boshqa) {
        return *this;
    }
    const bool boshEdi = boshqa.sahifalar.empty();
    const auto boshqaJoriy = boshqa.joriy;
    sahifalar = std::move(boshqa.sahifalar);   // std::allocator: tugunlar ko'chadi
    joriy = boshEdi ? sahifalar.end() : boshqaJoriy;
    indeks = boshqa.indeks;
    keyingiId = boshqa.keyingiId;
    boshqa.sahifalar.clear();
    boshqa.joriy = boshqa.sahifalar.end();
    boshqa.indeks = 0;
    return *this;
}

std::uint64_t HistoryModel::ochish(const std::string& url, const std::string& title)
{
    if (!sahifalar.empty()) {
        // 1-qadam: oldinga yo'lni kesamiz. joriy dan keyingi k ta yozuv o'chadi — O(k).
        // joriy o'zi o'chmaydi, shuning uchun iterator yaroqli qoladi.
        sahifalar.erase(std::next(joriy), sahifalar.end());
    }

    // 2-qadam: yangi yozuv ro'yxat oxiriga qo'shiladi — O(1).
    const std::uint64_t id = keyingiId++;
    sahifalar.push_back(Entry{id, url, title});

    // 3-qadam: iterator oxirgi elementga o'tadi. end() oxirgidan keyin turadi,
    // uning oldingisi — hozir qo'shilgan yozuv.
    joriy = std::prev(sahifalar.end());
    indeks = sahifalar.size() - 1;   // list::size() C++11 dan beri O(1)
    return id;
}

bool HistoryModel::orqaga()
{
    // Chap chegara. Bo'sh ro'yxatda ham begin() == end(), ikkalasida yurmaymiz.
    if (joriy == sahifalar.begin()) {
        return false;
    }
    --joriy;   // bir qadam — O(1)
    --indeks;
    return true;
}

bool HistoryModel::oldinga()
{
    // O'ng chegara. Avval bo'shlikni tekshiramiz, shunda end() dan keyin so'ralmaydi.
    if (sahifalar.empty() || std::next(joriy) == sahifalar.end()) {
        return false;
    }
    ++joriy;   // bir qadam — O(1)
    ++indeks;
    return true;
}

const Entry* HistoryModel::hozir() const
{
    // end() ga qiymat kabi murojaat qilmaymiz.
    if (sahifalar.empty()) {
        return nullptr;
    }
    return &*joriy;
}

std::vector<Entry> HistoryModel::tarix() const
{
    return std::vector<Entry>(sahifalar.begin(), sahifalar.end());
}

bool HistoryModel::canBack() const
{
    return !sahifalar.empty() && joriy != sahifalar.begin();
}

bool HistoryModel::canForward() const
{
    return !sahifalar.empty() && std::next(joriy) != sahifalar.end();
}

std::optional<std::size_t> HistoryModel::joriyIndeks() const
{
    if (sahifalar.empty()) {
        return std::nullopt;
    }
    return indeks;
}

bool HistoryModel::joriyniAlmashtirish(const std::string& url)
{
    if (sahifalar.empty()) {
        return false;
    }
    joriy->url = url;   // iterator joyida qoladi, oldinga yo'l o'chmaydi
    return true;
}

bool HistoryModel::sarlavhaQoy(const std::string& title)
{
    if (sahifalar.empty()) {
        return false;
    }
    joriy->title = title;
    return true;
}

bool HistoryModel::otish(std::uint64_t id)
{
    if (sahifalar.empty()) {
        return false;
    }
    if (joriy->id == id) {
        return true;
    }
    // Ikki tomonga navbat bilan qaraymiz: eng yaqin yozuv birinchi topiladi.
    auto chap = joriy;
    auto ong = joriy;
    std::size_t qadam = 0;
    bool chapTugadi = false;
    bool ongTugadi = false;
    while (!chapTugadi || !ongTugadi) {
        ++qadam;
        if (!chapTugadi) {
            if (chap == sahifalar.begin()) {
                chapTugadi = true;
            } else {
                --chap;
                if (chap->id == id) {
                    joriy = chap;
                    indeks -= qadam;
                    return true;
                }
            }
        }
        if (!ongTugadi) {
            auto keyingi = std::next(ong);
            if (keyingi == sahifalar.end()) {
                ongTugadi = true;
            } else {
                ong = keyingi;
                if (ong->id == id) {
                    joriy = ong;
                    indeks += qadam;
                    return true;
                }
            }
        }
    }
    return false;
}

bool HistoryModel::siljish(long long qadam)
{
    if (sahifalar.empty()) {
        return qadam == 0;
    }
    // Avval chegarani tekshiramiz: yarim yo'lda to'xtab qolmaslik uchun.
    if (qadam < 0 && static_cast<std::size_t>(-qadam) > indeks) {
        return false;
    }
    if (qadam > 0 && indeks + static_cast<std::size_t>(qadam) >= sahifalar.size()) {
        return false;
    }
    if (qadam < 0) {
        for (long long i = 0; i < -qadam; ++i) {
            orqaga();
        }
    } else {
        for (long long i = 0; i < qadam; ++i) {
            oldinga();
        }
    }
    return true;
}

std::vector<Entry> HistoryModel::oldingilar(std::size_t soni) const
{
    std::vector<Entry> natija;
    if (sahifalar.empty()) {
        return natija;
    }
    auto it = List::const_iterator(joriy);
    while (natija.size() < soni && it != sahifalar.cbegin()) {
        --it;
        natija.push_back(*it);
    }
    return natija;
}

std::vector<Entry> HistoryModel::keyingilar(std::size_t soni) const
{
    std::vector<Entry> natija;
    if (sahifalar.empty()) {
        return natija;
    }
    auto it = std::next(List::const_iterator(joriy));
    while (natija.size() < soni && it != sahifalar.cend()) {
        natija.push_back(*it);
        ++it;
    }
    return natija;
}

void HistoryModel::tiklash(const std::vector<Entry>& yozuvlar, std::size_t joriyOrin)
{
    tozalash();
    for (const auto& yozuv : yozuvlar) {
        sahifalar.push_back(Entry{keyingiId++, yozuv.url, yozuv.title});
    }
    if (sahifalar.empty()) {
        return;
    }
    if (joriyOrin >= sahifalar.size()) {
        joriyOrin = sahifalar.size() - 1;
    }
    joriy = std::next(sahifalar.begin(), static_cast<long>(joriyOrin));   // tiklashda bir marta O(n)
    indeks = joriyOrin;
}

void HistoryModel::tozalash()
{
    sahifalar.clear();
    joriy = sahifalar.end();
    indeks = 0;
}

} // namespace robin
