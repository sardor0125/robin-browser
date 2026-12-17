#include "SleepPolicy.h"

namespace robin {

SleepVerdict sleepVerdict(const SleepCandidate& c, std::int64_t thresholdMs, bool manual)
{
    // Tartib muhim: avval «nima uchun umuman mumkin emas», keyin himoyalar, oxirida vaqt.
    if (c.dormant) {
        return SleepVerdict::AllaqachonUxlagan;
    }
    if (c.current) {
        return SleepVerdict::Joriy;
    }
    if (c.newTab) {
        return SleepVerdict::YangiVaraq;
    }
    if (c.capturing) {
        return SleepVerdict::Qongiroq;
    }
    if (c.audible) {
        return SleepVerdict::Ovoz;
    }
    if (c.downloading) {
        return SleepVerdict::Yuklama;
    }
    if (c.loading) {
        return SleepVerdict::Yuklanmoqda;
    }
    if (c.unsavedInput) {
        return SleepVerdict::SaqlanmaganMatn;
    }
    if (!manual && (thresholdMs <= 0 || c.idleMs < thresholdMs)) {
        return SleepVerdict::HaliErta;
    }
    return SleepVerdict::Mumkin;
}

std::string sleepVerdictText(SleepVerdict v)
{
    switch (v) {
    case SleepVerdict::Mumkin: return "Varaq uxlatildi";
    case SleepVerdict::Joriy: return "Ochiq turgan varaqni uxlatib bo'lmaydi";
    case SleepVerdict::AllaqachonUxlagan: return "Varaq allaqachon uxlab turibdi";
    case SleepVerdict::YangiVaraq: return "Yangi varaqni uxlatishdan foyda yo'q";
    case SleepVerdict::Yuklanmoqda: return "Varaq hali yuklanmoqda";
    case SleepVerdict::Ovoz: return "Varaqda ovoz chiqyapti";
    case SleepVerdict::Qongiroq: return "Varaqda kamera, mikrofon yoki ekran ulashish yoqilgan";
    case SleepVerdict::Yuklama: return "Varaqdan fayl yuklanmoqda";
    case SleepVerdict::SaqlanmaganMatn: return "Varaqda saqlanmagan matn bor";
    case SleepVerdict::HaliErta: return "Varaq yaqinda ishlatilgan";
    }
    return {};
}

} // namespace robin
