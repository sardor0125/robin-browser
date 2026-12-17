// MemoryCapture — sahifadan «Brauzer xotirasi» uchun matn olish va eslab qolingan joyga qaytish.
//   • Oddiy sahifa: ko'rinib turgan sarlavha/xatboshi/ro'yxat matnlari (forma, parol maydoni,
//     tahrirlanadigan bloklar, navigatsiya olinmaydi; parol maydoni bor sahifa umuman olinmaydi).
//   • Video: sahifadagi <video>/<audio> ning mavjud subtitr treklari (WebVTT) — daqiqasi bilan.
//   • PDF: Qt PDF orqali har bir bet matni — bet raqami bilan.
//   • Oxirgi o'qilgan joy: ekran o'rtasidagi xatbosh boshi va aylantirish ulushi.
// Barcha skriptlar alohida (ApplicationWorld) muhitda ishlaydi va sahifaga hech narsa qo'shmaydi
// (faqat topilgan joy 1.5 soniya belgilanadi va belgi olib tashlanadi).
#pragma once

#include "MemoryStore.h"

#include <QObject>
#include <QPointer>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;
class QTemporaryFile;

namespace robin {

class BrowserTab;

struct MemoryTarget {
    QString url;
    MemoryKind kind = MemoryKind::Sahifa;
    QString anchor;     // topilishi kerak bo'lgan matn boshi
    qint64 loc = -1;    // PDF beti / video soniyasi
    double fraction = -1;
};

class MemoryCapture : public QObject {
    Q_OBJECT
public:
    explicit MemoryCapture(QObject* parent = nullptr);

    // Xotira yoqilgan, oyna maxfiy emas, sahifa maxfiy turdagi emas va (force bo'lmasa) sayt ruxsat etilgan.
    static bool allowed(const QUrl& url, bool privateWindow, bool force);
    static bool isPdfUrl(const QUrl& url);
    // Kechikkan saqlash hali yozishi mumkinmi: xotira yoqilgan, ochiq, shu orada tozalanmagan,
    // sayt ruxsati olinmagan (force bo'lmasa).
    static bool stillValid(quint64 generation, bool force, const QString& cleanUrl);

    // Natija: saqlangan parchalar soni yoki xato matni.
    using Done = std::function<void(int chunks, const QString& error)>;
    void capture(BrowserTab* tab, bool force, Done done = {});

    void savePlace(BrowserTab* tab, std::function<void()> done = {});
    // found=false — eski joy topilmadi (matn o'zgargan).
    void restore(BrowserTab* tab, const MemoryTarget& target, std::function<void(bool found)> done = {});

    // Sinovlar uchun: mahalliy PDF faylni xuddi ochilgandek (ruxsat so'ramasdan) eslab qolish.
    void indexPdfForTest(const QString& path, Done done);

private:
    void capturePdf(QPointer<BrowserTab> tab, const QUrl& url, const QString& title, quint64 gen, bool force, Done done);
    void indexPdfFile(const QString& path, const QString& url, const QString& title, quint64 gen, bool force,
                      Done done, QTemporaryFile* tmp);
    QNetworkAccessManager* net();

    QNetworkAccessManager* net_ = nullptr;
};

} // namespace robin
