#include "KidsMode.h"

#include "Settings.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QReadLocker>
#include <QWebEngineDownloadRequest>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>
#include <QWebEngineUrlRequestInfo>
#include <QWebEngineUrlRequestInterceptor>
#include <QWriteLocker>

namespace robin {

namespace {

const QString kActive = QStringLiteral("kids/active");
const QString kSites = QStringLiteral("kids/sites");
const QString kLimit = QStringLiteral("kids/limitMinutes");
const QString kDay = QStringLiteral("kids/day");
const QString kUsed = QStringLiteral("kids/usedSeconds");
const QString kHistory = QStringLiteral("kids/history");
constexpr int kHistoryMax = 100;

QSettings& ini()
{
    return Settings::instance().raw();
}

std::string toStd(const QString& s)
{
    return s.toStdString();
}

} // namespace

// So'rovlar filtri. Chromium'ning IO oqimida ishlaydi, shuning uchun ro'yxat qulf ostida o'qiladi.
class KidsInterceptor : public QWebEngineUrlRequestInterceptor {
public:
    explicit KidsInterceptor(KidsMode* mode)
        : QWebEngineUrlRequestInterceptor(mode)
        , mode_(mode)
    {
    }

    void interceptRequest(QWebEngineUrlRequestInfo& info) override
    {
        const QUrl url = info.requestUrl();
        const QString scheme = url.scheme();
        if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
            return;   // data:, blob: va ichki manzillar — sahifaning o'zi ichida
        }
        const std::string host = toStd(url.host().toLower());
        const std::string path = toStd(url.path());
        const std::string top = toStd(info.firstPartyUrl().host().toLower());
        const auto type = info.resourceType();
        const bool mainFrame = type == QWebEngineUrlRequestInfo::ResourceTypeMainFrame;
        const bool subFrame = type == QWebEngineUrlRequestInfo::ResourceTypeSubFrame;

        // 1. Kattalar uchun saytlar — har qanday so'rov (rasm, video, skript ham) yopiq.
        if (kids::isAdultHost(host)) {
            info.block(true);
            return;
        }
        // 2. Reklama tarmoqlari — hamma sahifada yopiq. YouTube Kids o'z pleyerida faqat
        //    Google bolalar uchun tekshirgan reklamani ko'rsatadi, uni buzmaslik uchun tegilmaydi.
        if (kids::isAdHost(host) && !kids::hostAllowed(top, {"youtubekids.com"})) {
            info.block(true);
            return;
        }

        bool allowed = false;
        {
            QReadLocker lock(&mode_->lock_);
            allowed = kids::hostAllowed(host, mode_->allowedStd_);
        }
        // 3. Sahifaning o'zi — faqat ro'yxatdagi saytlar.
        if (mainFrame && !allowed) {
            info.block(true);
            return;
        }
        // 4. Sahifa ichidagi ramka (iframe) — ro'yxatdagi sayt yoki tekshirilgan yordamchi
        //    (YouTube faqat /embed/ pleyeri, "men robot emasman", Kiddle natijalari).
        if (subFrame && !allowed && !kids::helperFrameAllowed(host, path, top)) {
            info.block(true);
            return;
        }

        // 5. Qidiruv — har bir saytda majburiy xavfsiz rejim.
        if (mainFrame || subFrame || type == QWebEngineUrlRequestInfo::ResourceTypeXhr) {
            const std::string query = toStd(url.query(QUrl::FullyEncoded));
            kids::SafeSearch ss = kids::enforceSafeSearch(host, path, query);
            if (!ss.changed && subFrame) {
                ss = kids::youtubeEmbedQuery(host, path, query);   // 6. YouTube pleyerida tavsiyalar yo'q
            }
            if (ss.changed) {
                QUrl safe(url);
                safe.setQuery(QString::fromStdString(ss.query), QUrl::StrictMode);
                info.redirect(safe);
                return;
            }
        }

        // 7. YouTube — Google tomonidagi «qat'iy cheklangan rejim».
        if (kids::needsYoutubeRestrict(host)) {
            info.setHttpHeader(QByteArrayLiteral("YouTube-Restrict"), QByteArrayLiteral("Strict"));
        }
    }

private:
    KidsMode* mode_;
};

KidsMode& KidsMode::instance()
{
    static KidsMode* m = new KidsMode();   // ilova bilan birga yashaydi
    return *m;
}

KidsMode::KidsMode()
    : QObject(QCoreApplication::instance())
{
    syncFilter();
}

QWebEngineProfile* KidsMode::profile()
{
    if (profile_) {
        return profile_;
    }
    profile_ = new QWebEngineProfile(QStringLiteral("RobinKids"), this);
    const QString dir = QDir(Settings::profileDir()).filePath(QStringLiteral("kids"));
    profile_->setPersistentStoragePath(dir);
    profile_->setCachePath(QDir(dir).filePath(QStringLiteral("cache")));
    profile_->setPersistentCookiesPolicy(QWebEngineProfile::AllowPersistentCookies);
    profile_->setHttpCacheType(QWebEngineProfile::DiskHttpCache);
    profile_->setHttpAcceptLanguage(QStringLiteral("uz-UZ,uz;q=0.9,en;q=0.8,ru;q=0.7"));
    profile_->setSpellCheckEnabled(false);

    QWebEngineSettings* s = profile_->settings();
    s->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, true);   // video to'liq ekranda
    s->setAttribute(QWebEngineSettings::PluginsEnabled, false);
    s->setAttribute(QWebEngineSettings::PdfViewerEnabled, false);
    s->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, false);  // qalqib chiquvchi oynalar yo'q
    s->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, false);
    s->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, false);
    s->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, Settings::instance().smoothScroll());
    s->setAttribute(QWebEngineSettings::FocusOnNavigationEnabled, true);
    s->setAttribute(QWebEngineSettings::ErrorPageEnabled, false);

    // YouTube pleyeri ichida video tugagach yoki to'xtaganda chiqadigan «boshqa videolar» oynalari,
    // YouTube'ga o'tish tugmasi va sarlavha havolasi yashiriladi. Faqat /embed/ pleyerida ishlaydi.
    QWebEngineScript hideEnd;
    hideEnd.setName(QStringLiteral("robin-kids-youtube-embed"));
    hideEnd.setInjectionPoint(QWebEngineScript::DocumentCreation);
    hideEnd.setWorldId(QWebEngineScript::ApplicationWorld);
    hideEnd.setRunsOnSubFrames(true);
    hideEnd.setSourceCode(QStringLiteral(R"JS(
(function () {
  var h = location.hostname.replace(/^www\./, '');
  if ((h !== 'youtube.com' && h !== 'youtube-nocookie.com') || location.pathname.indexOf('/embed/') !== 0) return;
  var css = '.ytp-pause-overlay,.ytp-endscreen-content,.ytp-ce-element,.ytp-suggestion-set,' +
            '.ytp-videowall-still,.ytp-more-videos-view,.ytp-youtube-button,.ytp-title-link,' +
            '.ytp-impression-link,.ytp-watermark,.ytp-show-cards-title,.ytp-cards-button' +
            '{display:none!important;visibility:hidden!important;pointer-events:none!important}';
  function add() {
    var root = document.head || document.documentElement;
    if (!root) { document.addEventListener('readystatechange', add, {once: true}); return; }
    var st = document.createElement('style');
    st.id = 'robin-kids-style';
    st.textContent = css;
    root.appendChild(st);
  }
  add();
})();
)JS"));
    profile_->scripts()->insert(hideEnd);

    interceptor_ = new KidsInterceptor(this);
    profile_->setUrlRequestInterceptor(interceptor_);

    // Yuklab olish bolalar bo'limida yo'q: har bir so'rov darhol bekor qilinadi.
    connect(profile_, &QWebEngineProfile::downloadRequested, this, [this](QWebEngineDownloadRequest* d) {
        const QString name = d->downloadFileName();
        d->cancel();
        emit downloadBlocked(name);
    });
    return profile_;
}

bool KidsMode::active() const
{
    return ini().value(kActive, false).toBool();
}

void KidsMode::setActive(bool on)
{
    ini().setValue(kActive, on);
    ini().sync();
}

// ---------------------------------------------------------------- Saytlar

QStringList KidsMode::allowedSites() const
{
    if (!ini().contains(kSites)) {
        QStringList out;
        for (const std::string& d : kids::starterDomains()) {
            out << QString::fromStdString(d);
        }
        return out;
    }
    // Saqlangan ro'yxat ham tekshiriladi: eski versiyada qo'shilgan umumiy saytlar bu yerda tushib qoladi.
    std::vector<std::string> v;
    for (const QString& s : ini().value(kSites).toStringList()) {
        v.push_back(toStd(s));
    }
    QStringList out;
    for (const std::string& d : kids::sanitizeSites(v)) {
        out << QString::fromStdString(d);
    }
    return out;
}

void KidsMode::storeSites(const QStringList& sites)
{
    ini().setValue(kSites, sites);
    ini().sync();
    syncFilter();
    emit changed();
}

QString KidsMode::addSite(const QString& input, QString* note)
{
    if (note) {
        note->clear();
    }
    const std::string clean = kids::normalizeDomain(toStd(input.trimmed()));
    if (clean.empty()) {
        return {};
    }
    const kids::SiteCheck check = kids::checkSite(clean);
    if (note) {
        *note = QString::fromStdString(check.reason);
    }
    if (check.kind == kids::SiteCheck::Kind::Refused) {
        return {};
    }
    const QString d = QString::fromStdString(check.domain);
    QStringList sites = allowedSites();
    if (!sites.contains(d)) {
        sites << d;
        storeSites(sites);
    }
    return d;
}

void KidsMode::removeSite(const QString& domain)
{
    QStringList sites = allowedSites();
    if (sites.removeAll(domain) > 0) {
        storeSites(sites);
    }
}

void KidsMode::resetSites()
{
    ini().remove(kSites);
    ini().sync();
    syncFilter();
    emit changed();
}

bool KidsMode::isAllowed(const QUrl& url) const
{
    if (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https")) {
        return false;
    }
    QReadLocker lock(&lock_);
    return kids::hostAllowed(toStd(url.host().toLower()), allowedStd_);
}

void KidsMode::syncFilter()
{
    std::vector<std::string> v;
    for (const QString& s : allowedSites()) {
        v.push_back(toStd(s));
    }
    QWriteLocker lock(&lock_);
    allowedStd_ = std::move(v);
}

// ---------------------------------------------------------------- Kunlik vaqt

QString KidsMode::today()
{
    const KidsMode& m = instance();
    if (!m.todayOverride_.isEmpty()) {
        return m.todayOverride_;
    }
    return QDate::currentDate().toString(Qt::ISODate);
}

kids::DayClock KidsMode::clock() const
{
    kids::DayClock c;
    c.limitMinutes = ini().value(kLimit, 0).toInt();
    c.day = toStd(ini().value(kDay).toString());
    c.usedSeconds = ini().value(kUsed, 0).toInt();
    return c;
}

int KidsMode::limitMinutes() const
{
    return clock().limitMinutes;
}

void KidsMode::setLimitMinutes(int m)
{
    ini().setValue(kLimit, qMax(0, m));
    ini().sync();
    emit changed();
}

void KidsMode::addUsage(int seconds)
{
    kids::DayClock c = clock();
    kids::addUsage(c, toStd(today()), seconds);
    ini().setValue(kDay, QString::fromStdString(c.day));
    ini().setValue(kUsed, c.usedSeconds);
}

int KidsMode::remainingSeconds() const
{
    return kids::remainingSeconds(clock(), toStd(today()));
}

int KidsMode::usedSecondsToday() const
{
    const kids::DayClock c = clock();
    return c.day == toStd(today()) ? c.usedSeconds : 0;
}

void KidsMode::resetToday()
{
    ini().setValue(kDay, today());
    ini().setValue(kUsed, 0);
    ini().sync();
    emit changed();
}

// ---------------------------------------------------------------- Tarix

QList<KidsVisit> KidsMode::history() const
{
    QList<KidsVisit> out;
    const QVariantList list = ini().value(kHistory).toList();
    for (const QVariant& v : list) {
        const QVariantMap m = v.toMap();
        out.append({QDateTime::fromString(m.value(QStringLiteral("t")).toString(), Qt::ISODate),
                    QUrl(m.value(QStringLiteral("u")).toString()),
                    m.value(QStringLiteral("n")).toString()});
    }
    return out;
}

void KidsMode::recordVisit(const QUrl& url, const QString& title)
{
    if (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https")) {
        return;
    }
    QVariantList list = ini().value(kHistory).toList();
    // I02: keraklisigina — kirish ma'lumoti va sahifa ichidagi «#…» belgisi yozilmaydi, sarlavha qisqartiriladi.
    const QString u = url.toString(QUrl::RemoveUserInfo | QUrl::RemoveFragment);
    const QString shortTitle = title.left(200);
    // Bir sahifa ketma-ket ikki marta yozilmaydi (sarlavha keyinroq kelsa, yangilanadi).
    if (!list.isEmpty() && list.first().toMap().value(QStringLiteral("u")).toString() == u) {
        QVariantMap m = list.first().toMap();
        if (!shortTitle.isEmpty()) {
            m.insert(QStringLiteral("n"), shortTitle);
        }
        list[0] = m;
    } else {
        QVariantMap m;
        m.insert(QStringLiteral("t"), QDateTime::currentDateTime().toString(Qt::ISODate));
        m.insert(QStringLiteral("u"), u);
        m.insert(QStringLiteral("n"), shortTitle);
        list.prepend(m);
        while (list.size() > kHistoryMax) {
            list.removeLast();
        }
    }
    ini().setValue(kHistory, list);
    emit historyChanged();
}

void KidsMode::clearHistory()
{
    ini().remove(kHistory);
    ini().sync();
    emit historyChanged();
}

} // namespace robin
