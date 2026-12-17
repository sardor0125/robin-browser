#include "BrowserTab.h"

#include "AuthDialog.h"

#include "ErrorView.h"
#include "FocusController.h"
#include "Graphics.h"
#include "NewTabPage.h"
#include "ProcessStats.h"
#include "ProfileManager.h"
#include "Settings.h"
#include "Storage.h"
#include "UrlInput.h"
#include "WebPage.h"
#include "WebView.h"

#include <algorithm>

#include <QAuthenticator>

#include <QDataStream>
#include <QDir>
#include <QStackedLayout>
#include <QWebEngineFullScreenRequest>
#include <QWebEngineHistory>
#include <QWebEngineLoadingInfo>
#include <QWebEngineNewWindowRequest>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QWebEnginePermission>
#endif

namespace robin {

BrowserTab::BrowserTab(bool maxfiy, QWidget* parent)
    : QWidget(parent), maxfiy_(maxfiy)
{
    setObjectName(QStringLiteral("BrowserTab"));
    stack_ = new QStackedLayout(this);
    stack_->setContentsMargins(0, 0, 0, 0);
    zoom_ = Settings::instance().defaultZoom();
    connect(&nav_, &NavigationController::changed, this, &BrowserTab::changed);
    connect(&nav_, &NavigationController::synced, this, &BrowserTab::onSynced);
    showNewTab();
}

BrowserTab::~BrowserTab()
{
    // Sahifa ko'rinishning bolasi: ko'rinish bilan birga, profildan OLDIN o'chadi.
    delete view_;
}

// ------------------------------------------------------------------ holat

bool BrowserTab::isNewTab() const
{
    return !dormant_ && ntp_ && stack_->currentWidget() == ntp_;
}

QString BrowserTab::title() const
{
    if (dormant_) {
        return dormantState_.title.isEmpty() ? QUrl(dormantState_.url).host() : dormantState_.title;
    }
    if (isNewTab()) {
        return tr("Yangi varaq");
    }
    if (errorShown_ && error_) {
        const QUrl eu = error_->url();
        return eu.host().isEmpty() ? eu.toDisplayString() : eu.host();
    }
    if (view_) {
        const QString t = view_->page()->title();
        const QUrl u = view_->page()->url();
        if (!t.isEmpty() && t != u.toString() && t != u.toDisplayString()) {
            return t;
        }
        if (!u.host().isEmpty()) {
            return u.host();
        }
        if (!u.isEmpty()) {
            return u.toDisplayString();
        }
    }
    if (pendingUrl_.isValid()) {
        return pendingUrl_.host().isEmpty() ? pendingUrl_.toDisplayString() : pendingUrl_.host();
    }
    return tr("Yangi varaq");
}

QUrl BrowserTab::url() const
{
    if (dormant_) {
        return QUrl(dormantState_.url);
    }
    if (isNewTab()) {
        return {};
    }
    if (errorShown_ && error_) {
        return error_->url();
    }
    if (view_ && !view_->page()->url().isEmpty()) {
        return view_->page()->url();
    }
    return pendingUrl_;
}

WebPage* BrowserTab::page() const
{
    return view_ ? static_cast<WebPage*>(view_->page()) : nullptr;
}

void BrowserTab::setMuted(bool on)
{
    muted_ = on;
    if (view_) {
        view_->page()->setAudioMuted(on);
    }
    emit changed();
}

void BrowserTab::setZoom(double z)
{
    zoom_ = std::clamp(z, 0.25, 5.0);
    if (view_) {
        view_->page()->setZoomFactor(zoom_);
    }
    emit changed();
}

// ------------------------------------------------------------------ ko'rinishlar

void BrowserTab::showNewTab()
{
    if (!ntp_) {
        ntp_ = new NewTabPage(maxfiy_, this);
        stack_->addWidget(ntp_);
        connect(ntp_, &NewTabPage::submitted, this, &BrowserTab::navigateInput);
        connect(ntp_, &NewTabPage::openUrl, this, &BrowserTab::load);
        connect(ntp_, &NewTabPage::resumeRequested, this, &BrowserTab::ntpResumeRequested);
        connect(ntp_, &NewTabPage::resumeDismissed, this, &BrowserTab::ntpResumeDismissed);
        connect(ntp_, &NewTabPage::tabRequested, this, &BrowserTab::tabSwitchRequested);
        if (tabProvider_) {
            ntp_->suggestions()->setTabProvider(tabProvider_);
        }
    }
    stack_->setCurrentWidget(ntp_);
}

void BrowserTab::showWeb()
{
    if (!view_) {
        return;
    }
    errorShown_ = false;
    stack_->setCurrentWidget(view_);
    if (ntp_) {
        // Yangi varaq sahifasi endi kerak emas: xotirani bo'shatamiz.
        ntp_->deleteLater();
        ntp_ = nullptr;
    }
}

void BrowserTab::showError(const QString& title, const QString& text, const QUrl& url)
{
    if (!error_) {
        error_ = new ErrorView(this);
        stack_->addWidget(error_);
        connect(error_, &ErrorView::retryRequested, this, [this] {
            const QUrl u = error_->url();
            if (postEntries_.contains(nav_.currentId()) || nav_.isEmpty()) {
                load(u);   // forma qayta yuborilmaydi — oddiy GET bilan ochamiz
            } else if (view_) {
                view_->page()->triggerAction(QWebEnginePage::Reload);
            }
        });
    }
    error_->setError(title, text, url);
    errorShown_ = true;
    stack_->setCurrentWidget(error_);
    if (ntp_) {
        ntp_->deleteLater();
        ntp_ = nullptr;
    }
    emit changed();
}

// ------------------------------------------------------------------ dvigatel

void BrowserTab::createView()
{
    if (view_) {
        return;
    }
    view_ = new WebView(this);
    auto* p = new WebPage(ProfileManager::instance().profile(maxfiy_), view_);
    view_->setPage(p);
    view_->localizeActions();
    stack_->addWidget(view_);
    installEditTracker(p);
    setupPage(p);
    nav_.attach(p);
    p->setZoomFactor(zoom_);
    p->setAudioMuted(muted_);
    connect(view_, &WebView::backRequested, this, &BrowserTab::back);
    connect(view_, &WebView::forwardRequested, this, &BrowserTab::forward);
    connect(view_, &WebView::liveAddRequested, this, &BrowserTab::liveAddRequested);
    connect(view_, &WebView::siteEditRequested, this, &BrowserTab::siteEditRequested);
    connect(view_, &WebView::dictAddRequested, this, &BrowserTab::dictAddRequested);
    connect(view_, &WebView::captureRequested, this, &BrowserTab::captureRequested);
}

WebPage* BrowserTab::ensurePage()
{
    if (dormant_) {
        wake();
    }
    createView();
    showWeb();
    return page();
}

void BrowserTab::setupPage(WebPage* p)
{
    connect(p, &QWebEnginePage::loadingChanged, this, &BrowserTab::onLoading);
    connect(p, &QWebEnginePage::loadFinished, this, [](bool ok) {
        if (ok) {
            graphics::noteWebPageShown();   // video karta yo'li ishlayotganini belgilash uchun
            ProcessStats::markFirstPageReady();   // D06: «birinchi sahifa tayyor» o'lchovi
        }
    });
    connect(p, &QWebEnginePage::loadProgress, this, [this](int v) {
        progress_ = v;
        emit loadProgress(v);
    });
    connect(p, &QWebEnginePage::titleChanged, this, [this](const QString& t) {
        if (!maxfiy_ && lastVisitId_ > 0 && nav_.currentId() == lastVisitEntry_) {
            Storage::instance().updateVisitTitle(lastVisitId_, t);
        }
        emit changed();
    });
    // J04: HTTP autentifikatsiya (login/parol so'raydigan saytlar va proksilar).
    connect(p, &QWebEnginePage::authenticationRequired, this, [this](const QUrl& url, QAuthenticator* auth) {
        askAuth(url, auth, QString());
    });
    connect(p, &QWebEnginePage::proxyAuthenticationRequired, this,
            [this](const QUrl& url, QAuthenticator* auth, const QString& proxyHost) { askAuth(url, auth, proxyHost); });
    connect(p, &QWebEnginePage::urlChanged, this, [this](const QUrl& u) {
        // Boshqa saytga o'tilsa, oldingi sahifaning qo'ng'irog'i tugagan bo'ladi.
        if (capturing_ && view_ && QUrl(u).adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment)
                != capturedOrigin_) {
            capturing_ = false;
        }
        emit changed();
    });
    connect(p, &QWebEnginePage::iconChanged, this, [this](const QIcon& icon) {
        icon_ = icon;
        saveFavicon(icon);
        emit changed();
    });
    connect(p, &QWebEnginePage::recentlyAudibleChanged, this, [this](bool on) {
        audible_ = on;
        emit changed();
    });
    connect(p, &QWebEnginePage::linkHovered, this, &BrowserTab::linkHovered);
    connect(p, &QWebEnginePage::newWindowRequested, this, [this](QWebEngineNewWindowRequest& req) {
        emit newWindowRequested(req);
    });
    connect(p, &QWebEnginePage::fullScreenRequested, this, &BrowserTab::fullScreenRequested);
    connect(p, &QWebEnginePage::renderProcessTerminated, this,
            [this](QWebEnginePage::RenderProcessTerminationStatus st, int) {
                if (st == QWebEnginePage::NormalTerminationStatus) {
                    return;
                }
                loading_ = false;
                showError(tr("Sahifa ishdan chiqdi"),
                          tr("Bu sahifani ko'rsatayotgan jarayon kutilmaganda to'xtadi. Qayta yuklab ko'ring."),
                          url());
            });
    connect(p, &WebPage::mainFrameNavigation, this, [this](QWebEnginePage::NavigationType t, bool, const QUrl&) {
        switch (t) {
        case QWebEnginePage::NavigationTypeBackForward: nav_.hint(NavHint::TarixBoylab); break;
        case QWebEnginePage::NavigationTypeReload: nav_.hint(NavHint::QaytaYuklash); break;
        case QWebEnginePage::NavigationTypeRedirect: break;
        default: nav_.hint(NavHint::Yangi); break;
        }
    });
    connect(p, &WebPage::blockedScheme, this, [this](const QUrl& u) {
        emit message(tr("«%1:» turidagi manzillarni Robin ochmaydi.").arg(u.scheme()));
    });

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    connect(p, &QWebEnginePage::permissionRequested, this, [this](QWebEnginePermission perm) {
        QString what;
        switch (perm.permissionType()) {
        case QWebEnginePermission::PermissionType::Geolocation: what = tr("joylashuvingizni bilish"); break;
        case QWebEnginePermission::PermissionType::MediaAudioCapture: what = tr("mikrofondan foydalanish"); break;
        case QWebEnginePermission::PermissionType::MediaVideoCapture: what = tr("kameradan foydalanish"); break;
        case QWebEnginePermission::PermissionType::MediaAudioVideoCapture: what = tr("kamera va mikrofondan foydalanish"); break;
        case QWebEnginePermission::PermissionType::Notifications: what = tr("bildirishnoma yuborish"); break;
        case QWebEnginePermission::PermissionType::DesktopVideoCapture:
        case QWebEnginePermission::PermissionType::DesktopAudioVideoCapture: what = tr("ekraningizni ko'rish"); break;
        case QWebEnginePermission::PermissionType::MouseLock: what = tr("sichqoncha ko'rsatkichini qulflash"); break;
        case QWebEnginePermission::PermissionType::ClipboardReadWrite: what = tr("almashuv buferini o'qish"); break;
        default: what = tr("qo'shimcha ruxsat"); break;
        }
        using PT = QWebEnginePermission::PermissionType;
        const PT type = perm.permissionType();
        const bool capture = type == PT::MediaAudioCapture || type == PT::MediaVideoCapture
            || type == PT::MediaAudioVideoCapture || type == PT::DesktopVideoCapture
            || type == PT::DesktopAudioVideoCapture;
        QPointer<BrowserTab> self(this);
        setPermission({perm.origin(), what,
                       [perm, capture, self]() mutable {
                           perm.grant();
                           if (capture && self) {
                               self->startCapture(perm.origin());
                           }
                       },
                       [perm]() mutable { perm.deny(); }});
    });
#else
    connect(p, &QWebEnginePage::featurePermissionRequested, this,
            [this, p](const QUrl& origin, QWebEnginePage::Feature f) {
                QString what;
                switch (f) {
                case QWebEnginePage::Geolocation: what = tr("joylashuvingizni bilish"); break;
                case QWebEnginePage::MediaAudioCapture: what = tr("mikrofondan foydalanish"); break;
                case QWebEnginePage::MediaVideoCapture: what = tr("kameradan foydalanish"); break;
                case QWebEnginePage::MediaAudioVideoCapture: what = tr("kamera va mikrofondan foydalanish"); break;
                case QWebEnginePage::Notifications: what = tr("bildirishnoma yuborish"); break;
                case QWebEnginePage::DesktopVideoCapture:
                case QWebEnginePage::DesktopAudioVideoCapture: what = tr("ekraningizni ko'rish"); break;
                case QWebEnginePage::MouseLock: what = tr("sichqoncha ko'rsatkichini qulflash"); break;
                default: what = tr("qo'shimcha ruxsat"); break;
                }
                QPointer<QWebEnginePage> pp(p);
                const bool capture = f == QWebEnginePage::MediaAudioCapture || f == QWebEnginePage::MediaVideoCapture
                    || f == QWebEnginePage::MediaAudioVideoCapture || f == QWebEnginePage::DesktopVideoCapture
                    || f == QWebEnginePage::DesktopAudioVideoCapture;
                QPointer<BrowserTab> self(this);
                setPermission({origin, what,
                               [pp, origin, f, capture, self] {
                                   if (pp) {
                                       pp->setFeaturePermission(origin, f, QWebEnginePage::PermissionGrantedByUser);
                                   }
                                   if (capture && self) {
                                       self->startCapture(origin);
                                   }
                               },
                               [pp, origin, f] {
                                   if (pp) {
                                       pp->setFeaturePermission(origin, f, QWebEnginePage::PermissionDeniedByUser);
                                   }
                               }});
            });
    connect(p, &QWebEnginePage::featurePermissionRequestCanceled, this, [this](const QUrl& origin, QWebEnginePage::Feature) {
        // Sayt so'rovini o'zi qaytarib oldi — shu manbaning birinchi so'rovi navbatdan olinadi.
        for (auto it = permissions_.begin(); it != permissions_.end(); ++it) {
            if (it->origin == origin) {
                permissions_.erase(it);
                emit permissionChanged();
                break;
            }
        }
    });
#endif
}

void BrowserTab::startCapture(const QUrl& origin)
{
    capturing_ = true;
    capturedOrigin_ = origin.adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment);
}

void BrowserTab::setPermission(PermissionRequest req)
{
    // A08: so'rovlar navbatda turadi, ikkinchisi birinchisini rad etmaydi. Bir xil manba
    // aynan shu ruxsatni qayta so'rasa — eskisi o'rniga yangisi turadi (eskisi rad).
    for (auto it = permissions_.begin(); it != permissions_.end(); ++it) {
        if (it->origin == req.origin && it->what == req.what) {
            if (it->deny) {
                it->deny();
            }
            *it = std::move(req);
            emit permissionChanged();
            return;
        }
    }
    if (static_cast<int>(permissions_.size()) >= kMaxPendingPermissions) {
        // Sahifa juda ko'p so'rayapti: ortiqchasi darhol rad etiladi (xavfsiz tanlov).
        if (req.deny) {
            req.deny();
        }
        emit message(tr("Sayt juda ko'p ruxsat so'radi — ortiqchasi rad etildi."));
        return;
    }
    permissions_.push_back(std::move(req));
    emit permissionChanged();
}

void BrowserTab::answerPermission(bool grant)
{
    if (permissions_.empty()) {
        return;
    }
    auto req = std::move(permissions_.front());
    permissions_.pop_front();
    if (grant && req.grant) {
        req.grant();
    } else if (req.deny) {
        req.deny();
    }
    emit permissionChanged();
}

void BrowserTab::denyAllPermissions()
{
    if (permissions_.empty()) {
        return;
    }
    auto eski = std::move(permissions_);
    permissions_.clear();
    for (auto& r : eski) {
        if (r.deny) {
            r.deny();
        }
    }
    emit permissionChanged();
}

void BrowserTab::onLoading(const QWebEngineLoadingInfo& info)
{
    switch (info.status()) {
    case QWebEngineLoadingInfo::LoadStartedStatus:
        // A08: yangi hujjat yuklanmoqda — eski hujjatning javobsiz so'rovlari tugatiladi.
        denyAllPermissions();
        loading_ = true;
        progress_ = 0;
        emit changed();
        return;
    case QWebEngineLoadingInfo::LoadStoppedStatus:
        loading_ = false;
        pendingUrl_.clear();
        if (nav_.isEmpty() && !errorShown_) {
            // Birinchi yuklash to'xtatildi — yangi varaq sahifasiga qaytamiz.
            showNewTab();
        }
        emit changed();
        emit loadAbandoned(info.url());
        return;
    case QWebEngineLoadingInfo::LoadSucceededStatus: {
        loading_ = false;
        pendingUrl_.clear();
        authKey_.clear();   // keyingi login so'rovi yangi urinish hisoblanadi
        showWeb();
        if (view_) {
            view_->page()->setZoomFactor(zoom_);
        }
        // Tashriflar jurnali: har yangi yozuv bir marta (redirect zanjiri ham bitta).
        const quint64 id = nav_.currentId();
        if (!maxfiy_ && id != 0 && id != lastVisitEntry_) {
            lastVisitEntry_ = id;
            lastVisitId_ = Storage::instance().addVisit(view_->page()->url().toString(), view_->page()->title());
        }
        emit changed();
        if (view_) {
            emit loadSucceeded(view_->page()->url());
        }
        return;
    }
    case QWebEngineLoadingInfo::LoadFailedStatus:
        emit loadAbandoned(info.url());
        break;
    }

    loading_ = false;
    pendingUrl_.clear();
    const int code = info.errorCode();
    if (code == -3) {   // ERR_ABORTED: foydalanuvchi to'xtatdi yoki yangi navigatsiya boshlandi
        if (nav_.isEmpty()) {
            showNewTab();
        }
        emit changed();
        return;
    }
    const QString host = info.url().host();
    QString title = tr("Sahifa ochilmadi");
    QString text;
    switch (info.errorDomain()) {
    case QWebEngineLoadingInfo::CertificateErrorDomain:
        title = tr("Xavfsiz ulanish o'rnatilmadi");
        text = tr("«%1» saytining xavfsizlik sertifikati tekshiruvdan o'tmadi. Ma'lumotlaringiz begona "
                  "qo'lga tushishi mumkinligi sababli Robin bu sahifani ochmaydi.")
                   .arg(host);
        break;
    case QWebEngineLoadingInfo::DnsErrorDomain:
        title = tr("Sayt topilmadi");
        text = tr("«%1» manzili topilmadi. Manzil to'g'ri yozilganini va internet ulanishini tekshiring.").arg(host);
        break;
    default:
        switch (code) {
        case -105:
        case -137:
            title = tr("Sayt topilmadi");
            text = tr("«%1» manzili topilmadi. Manzil to'g'ri yozilganini tekshiring.").arg(host);
            break;
        case -106:
            title = tr("Internetga ulanish yo'q");
            text = tr("Kompyuter internetga ulanmagan ko'rinadi. Ulanishni tekshirib, qayta urinib ko'ring.");
            break;
        case -102:
            text = tr("«%1» ulanishni rad etdi. Sayt ishlamayotgan bo'lishi mumkin.").arg(host);
            break;
        case -7:
        case -118:
            text = tr("«%1» belgilangan vaqt ichida javob bermadi.").arg(host);
            break;
        case -100:
        case -101:
            text = tr("«%1» bilan ulanish uzilib qoldi.").arg(host);
            break;
        case -400:
            title = tr("Forma qayta yuborilmaydi");
            text = tr("Bu sahifa forma yuborish orqali ochilgan. Ma'lumotlaringiz tasodifan ikki marta "
                      "yuborilmasligi uchun Robin uni qayta yubormaydi. «Qayta urinish» manzilni oddiy usulda ochadi.");
            break;
        default:
            text = tr("«%1» sahifasini yuklab bo'lmadi.").arg(host.isEmpty() ? info.url().toDisplayString() : host);
            break;
        }
    }
    const QString tafsilot = info.errorString().isEmpty() ? QString() : QStringLiteral("\n\n%1 (%2)").arg(info.errorString()).arg(code);
    showError(title, text + tafsilot, info.url());
}

void BrowserTab::onSynced(SyncNatija r, quint64 id)
{
    if (page() && page()->lastWasFormSubmission() && (r == SyncNatija::YangiYozuv || r == SyncNatija::Almashtirildi)) {
        postEntries_.insert(id);
    }
    // SPA (history.pushState) — yuklashsiz yangi yozuv: jurnalga shu yerda yozamiz.
    if (!maxfiy_ && r == SyncNatija::YangiYozuv && !loading_ && id != lastVisitEntry_ && view_) {
        lastVisitEntry_ = id;
        lastVisitId_ = Storage::instance().addVisit(view_->page()->url().toString(), view_->page()->title());
    }
}

void BrowserTab::saveFavicon(const QIcon& icon)
{
    if (maxfiy_ || icon.isNull() || !view_) {
        return;
    }
    const QString host = view_->page()->url().host();
    if (host.isEmpty()) {
        return;
    }
    const QString dir = QDir(Settings::profileDir()).filePath(QStringLiteral("favicons"));
    QDir().mkpath(dir);
    icon.pixmap(32, 32).save(QDir(dir).filePath(host + QStringLiteral(".png")), "PNG");
}

// ------------------------------------------------------------------ harakatlar

void BrowserTab::load(const QUrl& url)
{
    if (!url.isValid()) {
        return;
    }
    if (dormant_) {
        wake();
    }
    createView();
    // Sahifa hali «kelmagan» bo'lsa ham varaq manzili ma'lum bo'lsin (sessiya saqlanganda yo'qolmasin).
    pendingUrl_ = url;
    if (isNewTab() || errorShown_) {
        // Yangi varaqdan birinchi yuklash: ko'rinishni darhol veb-sahifaga o'tkazamiz.
        stack_->setCurrentWidget(view_);
        errorShown_ = false;
        if (ntp_) {
            ntp_->deleteLater();
            ntp_ = nullptr;
        }
    }
    nav_.hint(NavHint::Yangi);
    view_->page()->load(url);
    emit changed();
}

void BrowserTab::navigateInput(const QString& text)
{
    const auto r = UrlInput::resolve(text, Settings::instance().searchEngine().urlTemplate);
    if (r.kind == UrlInputResult::Kind::Bosh) {
        return;
    }
    load(r.url);
}

void BrowserTab::askAuth(const QUrl& url, QAuthenticator* auth, const QString& proxyHost)
{
    const QString key = (proxyHost.isEmpty() ? url.host() : proxyHost) + QLatin1Char('\n') + auth->realm();
    authAttempts_ = key == authKey_ ? authAttempts_ + 1 : 1;
    authKey_ = key;
    if (authAttempts_ > kMaxAuthAttempts) {
        *auth = QAuthenticator();
        authKey_.clear();
        emit message(tr("Login yoki parol %1 marta mos kelmadi — kirish to'xtatildi. Sahifani yangilab qayta urinishingiz mumkin.")
                         .arg(kMaxAuthAttempts));
        return;
    }
    AuthRequest req;
    req.url = url;
    req.realm = auth->realm();
    req.proxyHost = proxyHost;
    req.retry = authAttempts_ > 1;
    QString user;
    QString pass;
    if (!authprompt::ask(window(), req, &user, &pass)) {
        *auth = QAuthenticator();   // bekor qilindi — sayt o'z javobini (odatda 401) ko'rsatadi
        authKey_.clear();
        emit message(tr("Kirish bekor qilindi: %1 login va parol so'ragan edi.")
                         .arg(proxyHost.isEmpty() ? url.host() : proxyHost));
        return;
    }
    auth->setUser(user);
    auth->setPassword(pass);
}

void BrowserTab::reload()
{
    if (!view_) {
        return;
    }
    if (errorShown_ && error_) {
        emit error_->retryRequested();
        return;
    }
    if (postEntries_.contains(nav_.currentId())) {
        emit message(tr("Bu sahifa forma yuborish natijasi. Ma'lumot ikkinchi marta yuborilmaydi."));
        return;
    }
    nav_.hint(NavHint::QaytaYuklash);
    view_->page()->triggerAction(QWebEnginePage::Reload);
}

void BrowserTab::stop()
{
    if (view_) {
        view_->page()->triggerAction(QWebEnginePage::Stop);
    }
}

void BrowserTab::back()
{
    if (errorShown_ && !nav_.canBack() && view_) {
        showWeb();
        return;
    }
    nav_.back();
}

void BrowserTab::forward()
{
    nav_.forward();
}

void BrowserTab::goToEntry(quint64 id)
{
    nav_.goToEntry(id);
}

void BrowserTab::focusContent()
{
    if (ntp_ && isNewTab()) {
        ntp_->focusSearch();
    } else if (view_) {
        view_->setFocus();
    }
}

// ------------------------------------------------------------------ sessiya

void BrowserTab::setTabProvider(std::function<QList<Suggestion>()> f)
{
    tabProvider_ = std::move(f);
    if (ntp_) {
        ntp_->suggestions()->setTabProvider(tabProvider_);
    }
}

TabState BrowserTab::state() const
{
    if (dormant_) {
        TabState st = dormantState_;
        st.pinned = pinned_;
        st.muted = muted_;
        st.group = group_;
        st.zoom = zoom_;
        return st;
    }
    TabState st;
    st.pinned = pinned_;
    st.muted = muted_;
    st.group = group_;
    st.zoom = zoom_;
    st.url = url().toString();
    st.title = isNewTab() ? QString() : title();
    st.entries = nav_.entries();
    st.current = nav_.currentIndex();
    if (view_ && view_->page()->history()->count() > 0) {
        QDataStream ds(&st.history, QIODevice::WriteOnly);
        ds << *view_->page()->history();
    }
    return st;
}

void BrowserTab::restore(const TabState& st, bool lazy)
{
    pinned_ = st.pinned;
    muted_ = st.muted;
    group_ = st.group;
    zoom_ = st.zoom > 0 ? st.zoom : Settings::instance().defaultZoom();
    if (st.url.isEmpty() && st.entries.isEmpty()) {
        emit changed();
        return;   // bo'sh varaq — yangi varaq sahifasi qoladi
    }
    dormantState_ = st;
    dormant_ = true;
    nav_.restoreModel(st.entries, st.current);
    if (!lazy) {
        wake();
    }
    emit changed();
}

void BrowserTab::goToSleep()
{
    if (dormant_ || !view_) {
        return;
    }
    const TabState st = state();
    denyAllPermissions();
    nav_.detach();
    dormantState_ = st;
    dormant_ = true;
    nav_.restoreModel(st.entries, st.current);
    WebView* v = view_;
    view_ = nullptr;
    stack_->removeWidget(v);
    v->hide();
    v->deleteLater();          // sahifa ko'rinishning bolasi — u bilan birga yopiladi
    if (error_) {
        error_->hide();
    }
    errorShown_ = false;
    loading_ = false;
    progress_ = 0;
    audible_ = false;
    capturing_ = false;
    emit changed();
}

void BrowserTab::installEditTracker(QWebEnginePage* p)
{
    // Foydalanuvchi sahifada o'zi biror narsa yozsa — belgi qo'yadi, forma yuborilsa — olib tashlaydi.
    // Faqat ha/yo'q belgisi; yozilgan matnning o'zi hech qayerga olinmaydi.
    QWebEngineScript sc;
    sc.setName(QStringLiteral("robin-tahrir"));
    sc.setWorldId(QWebEngineScript::ApplicationWorld);
    sc.setInjectionPoint(QWebEngineScript::DocumentCreation);
    sc.setRunsOnSubFrames(false);
    sc.setSourceCode(QStringLiteral(R"JS(
(function () {
  if (window.__robinTahrirOrnatildi) return;
  window.__robinTahrirOrnatildi = true;
  window.__robinTahrir = false;
  window.__robinTahrirCE = false;
  document.addEventListener('input', function (e) {
    if (!e.isTrusted) return;
    window.__robinTahrir = true;
    var t = e.target;
    if (t && t.isContentEditable) window.__robinTahrirCE = true;
  }, true);
  document.addEventListener('change', function (e) {
    if (e.isTrusted) window.__robinTahrir = true;
  }, true);
  document.addEventListener('submit', function () {
    window.__robinTahrir = false;
    window.__robinTahrirCE = false;
  }, true);
})();
)JS"));
    p->scripts().insert(sc);
}

void BrowserTab::hasUnsavedInput(std::function<void(bool)> done) const
{
    WebPage* p = page();
    if (!p || dormant_) {
        done(false);
        return;
    }
    // Faqat foydalanuvchi o'zi yozgan (isTrusted) va hali yuborilmagan maydonlar hisobga olinadi.
    // Natija — bitta ha/yo'q; maydon qiymatlari Robin'ga uzatilmaydi.
    static const QString js = QStringLiteral(R"JS(
(function () {
  try {
    if (!window.__robinTahrir) return false;
    if (window.__robinTahrirCE) return true;
    var els = document.querySelectorAll('input,textarea,select');
    for (var i = 0; i < els.length; i++) {
      var e = els[i];
      var t = (e.type || '').toLowerCase();
      if (e.tagName === 'SELECT') {
        for (var j = 0; j < e.options.length; j++) {
          if (e.options[j].selected !== e.options[j].defaultSelected) return true;
        }
        continue;
      }
      if (t === 'checkbox' || t === 'radio') { if (e.checked !== e.defaultChecked) return true; continue; }
      if (t === 'file') { if (e.files && e.files.length > 0) return true; continue; }
      if (t === 'hidden' || t === 'submit' || t === 'button' || t === 'reset' || t === 'image') continue;
      if (e.value !== e.defaultValue) return true;
    }
    return false;
  } catch (err) { return true; }
})()
)JS");
    QPointer<const BrowserTab> self(this);
    p->runJavaScript(js, QWebEngineScript::ApplicationWorld, [self, done](const QVariant& v) {
        // Javob kelmasa yoki noaniq bo'lsa — ehtiyot: «bor» deb hisoblaymiz.
        done(!self || !v.isValid() || v.toBool());
    });
}

void BrowserTab::wake()
{
    if (!dormant_) {
        return;
    }
    dormant_ = false;
    const TabState st = dormantState_;
    createView();
    stack_->setCurrentWidget(view_);
    if (ntp_) {
        ntp_->deleteLater();
        ntp_ = nullptr;
    }
    bool ok = false;
    if (!st.history.isEmpty()) {
        QByteArray data = st.history;
        QDataStream ds(&data, QIODevice::ReadOnly);
        ds >> *view_->page()->history();
        ok = ds.status() == QDataStream::Ok && view_->page()->history()->count() > 0;
        if (ok) {
            nav_.adoptEngine();
        }
    }
    if (!ok) {
        const QUrl u(st.url);
        if (u.isValid()) {
            nav_.restoreModel({}, -1);
            load(u);
        }
    }
    emit changed();
}

} // namespace robin
