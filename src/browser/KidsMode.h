// KidsMode — «Bolalar bo'limi»ning brauzer qismi (oynasiz).
//
//   * Alohida Chromium profili "RobinKids": o'z cookie, kesh va tarixi bor,
//     oddiy Robin profiliga (parollar, tarix, xatcho'plar) umuman tegmaydi.
//   * So'rovlar filtri: faqat ruxsat etilgan saytlar ochiladi, qidiruv tizimlari
//     xavfsiz rejimga majburlanadi, YouTube cheklangan rejimda ishlaydi.
//   * Fayl yuklab olish o'chirilgan; kamera, mikrofon, joylashuv kabi ruxsatlar berilmaydi.
//   * Sozlamalar (ro'yxat, kunlik vaqt, oxirgi ochilgan sahifalar) robin.ini ichida "kids/" bo'limida.
//
// Asosiy qoidalar sof C++ da: src/core/KidsRules.h (sinovlari tests/core/test_kids.cpp).
#pragma once

#include "KidsRules.h"

#include <QDateTime>
#include <QObject>
#include <QReadWriteLock>
#include <QStringList>
#include <QUrl>

#include <string>
#include <vector>

class QWebEngineProfile;

namespace robin {

class KidsInterceptor;

struct KidsVisit {
    QDateTime when;
    QUrl url;
    QString title;
};

class KidsMode : public QObject {
    Q_OBJECT
public:
    static KidsMode& instance();

    // Bolalar uchun alohida profil (birinchi so'ralganda yaratiladi).
    QWebEngineProfile* profile();

    // Bolalar bo'limi ochiq holatda qoldirilganmi (dastur qayta ochilganda shu bo'limdan boshlanadi).
    bool active() const;
    void setActive(bool on);

    // --- Ruxsat etilgan saytlar
    QStringList allowedSites() const;
    // Natija: qo'shilgan toza domen; yaroqsiz yoki rad etilgan bo'lsa bo'sh satr.
    // note (ixtiyoriy) — kattalarga izoh: nega rad etildi yoki nima bilan almashtirildi.
    // Oddiy YouTube o'rniga YouTube Kids qo'shiladi; ijtimoiy tarmoq va umumiy qidiruv rad etiladi.
    QString addSite(const QString& input, QString* note = nullptr);
    void removeSite(const QString& domain);
    void resetSites();                       // boshlang'ich ro'yxatga qaytarish
    bool isAllowed(const QUrl& url) const;   // asosiy sahifa sifatida ochish mumkinmi

    // --- Kunlik vaqt (0 — cheklanmagan)
    int limitMinutes() const;
    void setLimitMinutes(int m);
    void addUsage(int seconds);
    int remainingSeconds() const;            // -1 — cheklanmagan
    int usedSecondsToday() const;
    void resetToday();                       // bugungi hisobni nollash (kattalar sozlamasidan)
    static QString today();

    // --- Oxirgi ochilgan sahifalar (kattalar sozlamalarda ko'radi; faqat shu kompyuterda)
    QList<KidsVisit> history() const;
    void recordVisit(const QUrl& url, const QString& title);
    void clearHistory();

    // Sinovlar uchun: sana o'rniga boshqa kun berish.
    void setTodayOverride(const QString& day) { todayOverride_ = day; }

signals:
    void changed();                          // ro'yxat yoki vaqt sozlamasi o'zgardi
    void historyChanged();
    void downloadBlocked(const QString& fileName);

private:
    KidsMode();
    void storeSites(const QStringList& sites);
    kids::DayClock clock() const;
    void syncFilter();

    QWebEngineProfile* profile_ = nullptr;
    KidsInterceptor* interceptor_ = nullptr;
    QString todayOverride_;
    mutable QReadWriteLock lock_;
    std::vector<std::string> allowedStd_;   // filtr uchun nusxa (qulf ostida)

    friend class KidsInterceptor;
};

} // namespace robin
