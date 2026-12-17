// LiveChecker — «Jonli bosh sahifa» qiymatlarini orqa fonda tekshiradi.
//   • Har daqiqada vaqti kelgan yozuvlar navbatga olinadi; bir vaqtda faqat bitta sahifa ochiladi,
//     bir sahifadagi bir nechta qiymat bitta yuklashda olinadi (saytga ortiqcha so'rov yo'q).
//   • Sahifa ko'rinmas QWebEnginePage'da (oddiy profil, ovozsiz, oynasiz, dialoglarsiz) ochiladi.
//   • Muvaffaqiyatda: qiymat yangilanadi, o'zgargan bo'lsa oldingisi saqlanadi; foydalanuvchi
//     so'ragan bo'lsa — bildirishnoma. Xatoda: eski qiymat tegilmaydi, holat «xato» va sababi
//     yoziladi, keyingi tekshiruv uzaytiriladi (429/503 bo'lsa — kamida 1 soat).
//   • Sozlamalarda «to'xtatib turish» yoqilgan bo'lsa — avtomatik tekshiruv bo'lmaydi.
#pragma once

#include "LiveStore.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QPointer>

class QTimer;
class QWebEnginePage;
class QWebEngineProfile;
class QWebEngineLoadingInfo;

namespace robin {

struct LiveResult {
    bool ok = false;
    QString value;            // matn yoki jadval JSON
    QString error;            // foydalanuvchiga ko'rsatiladigan sabab
    qint64 retryAfterSec = 0;
};

class LiveChecker : public QObject {
    Q_OBJECT
public:
    static LiveChecker& instance();

    void start();                     // dastur ishga tushganda (avtomatik tekshiruvlar)
    void shutdown();                  // profil yopilishidan oldin
    void checkNow(qint64 id);         // foydalanuvchi «Hozir yangilash» bosdi
    bool busy() const { return !batch_.isEmpty(); }

    // Natijani yozuvga qo'llaydi: qiymat/oldingi qiymat/holat/keyingi vaqt; ogohlantirish matni
    // qaytadi (bo'sh — xabar kerak emas). Sinovlar to'g'ridan-to'g'ri chaqiradi.
    static QString apply(LiveItem& item, const LiveResult& r, const QDateTime& now);

    // Sinovlar uchun: sahifa yuklangach kutish va profil.
    void setSettleMs(int ms) { settleMs_ = ms; }
    void setProfile(QWebEngineProfile* p) { profile_ = p; }
    // Sinovlar uchun: vaqti kelgan (avtomatik) tekshiruvlarni navbatga qo'yib, ishni boshlash.
    void enqueueAutoForTest(const QList<qint64>& ids);

signals:
    void checked(qint64 id, bool ok);
    void alert(qint64 id, const QString& title, const QString& text);

private:
    LiveChecker() = default;
    void tick();
    void enqueue(qint64 id, bool front);
    void runNext();
    void onLoading(const QWebEngineLoadingInfo& info);
    void extractAll(int attempt);
    void finishBatch(const QHash<qint64, LiveResult>& results);
    void failBatch(const QString& error, qint64 retryAfter = 0);

    QTimer* timer_ = nullptr;
    QList<qint64> queue_;
    QSet<qint64> manual_;   // foydalanuvchi o'zi so'ragan (pauzada ham bajariladi)
    QList<qint64> batch_;             // hozir tekshirilayotgan (bir xil manzildagi) yozuvlar
    QPointer<QWebEnginePage> page_;
    QTimer* timeout_ = nullptr;
    QWebEngineProfile* profile_ = nullptr;
    int settleMs_ = 2500;
    bool loadDone_ = false;
};

} // namespace robin
