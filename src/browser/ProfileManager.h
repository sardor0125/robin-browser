// ProfileManager — Chromium profillari.
//
//   * Doimiy profil "Robin": cookie, kesh va sayt ma'lumotlari profil papkasida.
//   * Maxfiy (off-the-record) profil: hamma narsa xotirada, diskka yozilmaydi.
//     U maxfiy oynalardagi sahifalardan UZOQROQ yashaydi: oxirgi maxfiy oyna yopilganda
//     (sahifalar o'chgandan keyin) releasePrivate() uni tozalab tashlaydi. Keyingi maxfiy
//     oyna butunlay yangi, toza profil oladi (cookie, kesh, yuklamalar ro'yxati — bo'sh).
//
// Har profil o'zining FocusController (Robin Focus) va DownloadManager'iga ega.
#pragma once

#include <QObject>

class QWebEngineProfile;

namespace robin {

class FocusController;
class DownloadManager;
class SiteStyleController;

class ProfileManager : public QObject {
    Q_OBJECT
public:
    static ProfileManager& instance();

    QWebEngineProfile* profile(bool maxfiy);
    FocusController* focus(bool maxfiy);
    DownloadManager* downloads(bool maxfiy);
    SiteStyleController* siteStyle(bool maxfiy);   // «Saytni moslash» qoidalari

    // Ilova yopilishidan oldin: maxfiy ma'lumotlarni darhol tashlab yuborish.
    void shutdown();

    // Oxirgi maxfiy oyna yopildi: maxfiy yuklamalar bekor qilinadi, cookie/kesh/tashrif
    // belgilari tozalanadi va profil (boshqaruvchilari bilan) o'chiriladi. Sahifalar
    // allaqachon o'chirilgan bo'lishi kerak. Maxfiy profil bo'lmasa — hech narsa qilmaydi.
    void releasePrivate();
    // Hozir maxfiy profil bormi va u nechanchi marta yaratilgan (sinovlar uchun).
    bool hasPrivate() const { return maxfiy_ != nullptr; }
    int privateGeneration() const { return privateGen_; }

    // Sozlamalar sahifasi uchun (faqat oddiy profil). J03: ikkalasi ham asinxron.
    // clearCache() keshni tozalash tugashini aniqlay olsa true qaytaradi va tugaganda
    // cacheCleared() chiqaradi (Qt 6.7+). Aks holda false — faqat so'rov yuborilgan.
    // Cookie o'chirishning tugashini Qt bildirmaydi: clearCookies() faqat so'rov yuboradi.
    bool clearCache();
    void clearCookies();

signals:
    void cacheCleared();

private:
    ProfileManager();
    void configure(QWebEngineProfile* p, bool maxfiy);

    QWebEngineProfile* doimiy_ = nullptr;
    QWebEngineProfile* maxfiy_ = nullptr;
    FocusController* focusDoimiy_ = nullptr;
    FocusController* focusMaxfiy_ = nullptr;
    DownloadManager* dlDoimiy_ = nullptr;
    DownloadManager* dlMaxfiy_ = nullptr;
    SiteStyleController* siteDoimiy_ = nullptr;
    SiteStyleController* siteMaxfiy_ = nullptr;
    int privateGen_ = 0;
};

} // namespace robin
