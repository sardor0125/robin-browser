// SleepPolicy — varaqni «uxlatish» (tejamkorlik) mumkinmi, shuni hal qiladi.
// Sof C++: Qt'ga bog'liq emas, shuning uchun yadro sinovlarida tekshiriladi.
//
// Uxlagan varaqning sahifasi (Chromium jarayoni) yopiladi, sarlavha va tarix
// saqlanib qoladi. Varaq ochilganda sahifa qaytadan yaratiladi.
// Ovoz, qo'ng'iroq, yuklama yoki saqlanmagan matn bor varaq hech qachon uxlatilmaydi.
#pragma once

#include <cstdint>
#include <string>

namespace robin {

struct SleepCandidate {
    bool current = false;          // hozir ko'rinib turgan varaq
    bool dormant = false;          // allaqachon uxlagan
    bool newTab = false;           // yangi varaq sahifasi (uxlatishdan foyda yo'q)
    bool loading = false;          // yuklanmoqda
    bool audible = false;          // ovoz chiqaryapti
    bool capturing = false;        // kamera/mikrofon/ekran ulashish ruxsati berilgan
    bool downloading = false;      // shu varaqdan boshlangan yuklama davom etyapti
    bool unsavedInput = false;     // formada saqlanmagan matn bor
    std::int64_t idleMs = 0;       // oxirgi marta ochilganidan beri o'tgan vaqt
};

enum class SleepVerdict {
    Mumkin,
    Joriy,
    AllaqachonUxlagan,
    YangiVaraq,
    Yuklanmoqda,
    Ovoz,
    Qongiroq,
    Yuklama,
    SaqlanmaganMatn,
    HaliErta,                      // belgilangan vaqt o'tmagan (faqat avtomatik rejimda)
};

// manual=true — foydalanuvchi o'zi «Uxlatish»ni bosdi: vaqt chegarasi hisobga olinmaydi,
// lekin himoyalar (ovoz, qo'ng'iroq, yuklama, saqlanmagan matn) baribir ishlaydi.
SleepVerdict sleepVerdict(const SleepCandidate& c, std::int64_t thresholdMs, bool manual);

// Foydalanuvchiga ko'rsatiladigan qisqa sabab (o'zbekcha).
std::string sleepVerdictText(SleepVerdict v);

} // namespace robin
