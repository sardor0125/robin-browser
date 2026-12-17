#include "ProfileManager.h"

#include "DownloadManager.h"
#include "FocusController.h"
#include "SiteStyleController.h"
#include "Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QTimer>
#include <QWebEngineCookieStore>
#include <QWebEngineProfile>
#include <QWebEngineSettings>

namespace robin {

ProfileManager& ProfileManager::instance()
{
    static ProfileManager* pm = new ProfileManager();   // ilova bilan birga yashaydi
    return *pm;
}

ProfileManager::ProfileManager()
    : QObject(QCoreApplication::instance())
{
    connect(&Settings::instance(), &Settings::changed, this, [this](const QString& key) {
        if (key != QLatin1String("ui/smoothScroll")) {
            return;
        }
        const bool on = Settings::instance().smoothScroll();
        for (QWebEngineProfile* p : {doimiy_, maxfiy_}) {
            if (p) {
                p->settings()->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, on);
            }
        }
    });
}

void ProfileManager::configure(QWebEngineProfile* p, bool maxfiy)
{
    QWebEngineSettings* s = p->settings();
    s->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, true);
    s->setAttribute(QWebEngineSettings::PluginsEnabled, true);          // ichki PDF ko'rish uchun
    s->setAttribute(QWebEngineSettings::PdfViewerEnabled, true);
    // Silliq aylantirish standart o'chiq: kuchsiz yoki band kompyuterda har bir g'ildirak
    // qadami animatsiyaga aylanib, sahifa barmoqdan orqada qoladi. Sozlamalarda yoqiladi.
    s->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, Settings::instance().smoothScroll());
    s->setAttribute(QWebEngineSettings::FocusOnNavigationEnabled, true);
    s->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, true);  // qalqib chiquvchilarni o'zimiz nazorat qilamiz
    s->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, false);
    s->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);
    s->setAttribute(QWebEngineSettings::DnsPrefetchEnabled, !maxfiy);
    s->setAttribute(QWebEngineSettings::ErrorPageEnabled, false);       // xatoni o'zimizning sahifada ko'rsatamiz
    p->setHttpAcceptLanguage(QStringLiteral("uz-UZ,uz;q=0.9,en;q=0.8,ru;q=0.7"));
    p->setSpellCheckEnabled(false);
}

QWebEngineProfile* ProfileManager::profile(bool maxfiy)
{
    if (maxfiy) {
        if (!maxfiy_) {
            // Nomsiz profil — off-the-record: hech narsa diskka yozilmaydi.
            maxfiy_ = new QWebEngineProfile(this);
            configure(maxfiy_, true);
            ++privateGen_;
        }
        return maxfiy_;
    }
    if (!doimiy_) {
        doimiy_ = new QWebEngineProfile(QStringLiteral("Robin"), this);
        const QString web = QDir(Settings::profileDir()).filePath(QStringLiteral("web"));
        doimiy_->setPersistentStoragePath(web);
        doimiy_->setCachePath(QDir(web).filePath(QStringLiteral("cache")));
        doimiy_->setPersistentCookiesPolicy(QWebEngineProfile::AllowPersistentCookies);
        doimiy_->setHttpCacheType(QWebEngineProfile::DiskHttpCache);
        configure(doimiy_, false);
    }
    return doimiy_;
}

FocusController* ProfileManager::focus(bool maxfiy)
{
    FocusController*& f = maxfiy ? focusMaxfiy_ : focusDoimiy_;
    if (!f) {
        f = new FocusController(profile(maxfiy), maxfiy, this);
    }
    return f;
}

DownloadManager* ProfileManager::downloads(bool maxfiy)
{
    DownloadManager*& d = maxfiy ? dlMaxfiy_ : dlDoimiy_;
    if (!d) {
        d = new DownloadManager(profile(maxfiy), maxfiy, this);
    }
    return d;
}

SiteStyleController* ProfileManager::siteStyle(bool maxfiy)
{
    SiteStyleController*& c = maxfiy ? siteMaxfiy_ : siteDoimiy_;
    if (!c) {
        c = new SiteStyleController(profile(maxfiy), this);
    }
    return c;
}

bool ProfileManager::clearCache()
{
    QWebEngineProfile* p = profile(false);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    connect(p, &QWebEngineProfile::clearHttpCacheCompleted, this, &ProfileManager::cacheCleared,
            Qt::SingleShotConnection);
    p->clearHttpCache();
    return true;
#else
    p->clearHttpCache();
    return false;
#endif
}

void ProfileManager::clearCookies()
{
    profile(false)->cookieStore()->deleteAllCookies();
}

void ProfileManager::releasePrivate()
{
    if (!maxfiy_) {
        return;
    }
    if (dlMaxfiy_) {
        dlMaxfiy_->cancelActive();
    }
    // Off-the-record profil diskka yozmaydi, lekin xotiradagi holatni ham darhol tashlaymiz.
    maxfiy_->clearHttpCache();
    maxfiy_->cookieStore()->deleteAllCookies();
    maxfiy_->clearAllVisitedLinks();
    QObject* eski[] = {focusMaxfiy_, dlMaxfiy_, siteMaxfiy_};
    QWebEngineProfile* p = maxfiy_;
    maxfiy_ = nullptr;
    focusMaxfiy_ = nullptr;
    dlMaxfiy_ = nullptr;
    siteMaxfiy_ = nullptr;
    for (QObject* o : eski) {
        if (o) {
            o->deleteLater();
        }
    }
    // Profil sahifalardan keyin o'chishi kerak: o'chirilishi kutilayotgan sahifalar
    // (deleteLater) avval ketsin, keyin profil.
    QTimer::singleShot(0, p, [p] { p->deleteLater(); });
}

void ProfileManager::shutdown()
{
    if (dlMaxfiy_) {
        dlMaxfiy_->cancelActive();
    }
    if (dlDoimiy_) {
        dlDoimiy_->cancelActive();
    }
}

} // namespace robin
