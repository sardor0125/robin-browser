// ProfileManager — Chromium profillari.
//
//   * Doimiy profil "Robin": cookie, kesh va sayt ma'lumotlari profil papkasida.
//   * Maxfiy (off-the-record) profil: hamma narsa xotirada, diskka yozilmaydi.
//     U maxfiy oynalardagi sahifalardan UZOQROQ yashaydi (ilova yopilguncha),
//     chunki Qt profil sahifalardan oldin o'chirilsa ogohlantiradi va buziladi.
//
// Har profil o'zining FocusController («Faqat keraklisi») va DownloadManager'iga ega.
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

    // Sozlamalar sahifasi uchun
    void clearCache();
    void clearCookies();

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
};

} // namespace robin
