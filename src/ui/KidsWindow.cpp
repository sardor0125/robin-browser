#include "KidsWindow.h"

#include "BrowserWindow.h"
#include "SessionKeeper.h"
#include "Icons.h"
#include "KidsHome.h"
#include "KidsMode.h"
#include "KidsRules.h"
#include "KidsTheme.h"
#include "Settings.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWebEngineFullScreenRequest>
#include <QWebEngineHistory>
#include <QWebEnginePage>
#include <QWebEngineView>
#include <QtGlobal>
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QWebEnginePermission>
#endif

namespace robin {

namespace kt = kidstheme;

namespace {

QPointer<KidsWindow> g_window;

const QString kGeometry = QStringLiteral("kids/geometry");

// Bolalar sahifasi: faqat ruxsatli manzillar ochiladi; yangi oyna o'rniga shu oynada ochiladi.
class KidsPage : public QWebEnginePage {
    Q_OBJECT
public:
    explicit KidsPage(QWebEngineProfile* profile, QObject* parent)
        : QWebEnginePage(profile, parent)
    {
    }

signals:
    void blocked(const QUrl& url);
    void openHere(const QUrl& url);

protected:
    bool acceptNavigationRequest(const QUrl& url, NavigationType, bool isMainFrame) override
    {
        if (!isMainFrame) {
            return true;   // ichki freymlarni so'rovlar filtri tekshiradi
        }
        if (url == QUrl(QStringLiteral("about:blank")) || KidsMode::instance().isAllowed(url)) {
            return true;
        }
        emit blocked(url);
        return false;
    }

    // target="_blank" havolalar: yangi oyna ochilmaydi, manzil shu sahifada ochiladi.
    QWebEnginePage* createWindow(WebWindowType) override;
};

// Yangi oyna so'ralganda vaqtincha sahifa: birinchi manzilni ushlab, asosiy sahifaga beradi.
class CatcherPage : public QWebEnginePage {
public:
    CatcherPage(QWebEngineProfile* profile, KidsPage* owner)
        : QWebEnginePage(profile, owner), owner_(owner)
    {
    }

protected:
    bool acceptNavigationRequest(const QUrl& url, NavigationType, bool isMainFrame) override
    {
        if (isMainFrame && owner_ && url.isValid() && url != QUrl(QStringLiteral("about:blank"))) {
            emit owner_->openHere(url);
            deleteLater();
        }
        return false;
    }

private:
    QPointer<KidsPage> owner_;
};

QWebEnginePage* KidsPage::createWindow(WebWindowType)
{
    return new CatcherPage(profile(), this);
}

QToolButton* navButton(QWidget* parent, const QIcon& icon, const QString& name)
{
    auto* b = new QToolButton(parent);
    b->setObjectName(QStringLiteral("KidsNav"));
    b->setIcon(icon);
    b->setIconSize(QSize(26, 26));
    b->setToolTip(name);
    b->setAccessibleName(name);
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::StrongFocus);
    return b;
}

} // namespace

// ---------------------------------------------------------------- Kirish va chiqish

KidsWindow* KidsWindow::current()
{
    return g_window.data();
}

KidsWindow* KidsWindow::enter()
{
    KidsMode::instance().setActive(true);
    if (!g_window) {
        auto* w = new KidsWindow();
        g_window = w;
        const QByteArray geo = Settings::instance().raw().value(kGeometry).toByteArray();
        bool maximized = false;
        if (!geo.isEmpty()) {
            w->restoreGeometry(geo);
        } else {
            // Birinchi marta: oddiy oynaning o'rni va o'lchami olinadi.
            for (BrowserWindow* b : BrowserWindow::windows()) {
                if (b->isVisible()) {
                    w->setGeometry(b->geometry());
                    maximized = b->isMaximized();
                    break;
                }
            }
            if (BrowserWindow::windows().isEmpty() || !maximized) {
                w->resize(qMax(w->width(), 1180), qMax(w->height(), 780));
            }
        }
        if (maximized) {
            w->showMaximized();
        } else {
            w->show();
        }
    }
    g_window->raise();
    g_window->activateWindow();
    // Oddiy oynalar yashiriladi (yopilmaydi: varaqlar joyida qoladi).
    for (BrowserWindow* b : BrowserWindow::windows()) {
        b->hide();
    }
    return g_window.data();
}

void KidsWindow::leave()
{
    KidsMode::instance().setActive(false);
    bool shown = false;
    for (BrowserWindow* b : BrowserWindow::windows()) {
        b->show();
        shown = true;
    }
    if (!shown) {
        auto* b = new BrowserWindow(false);
        b->addTab();
        b->show();
    }
    if (!BrowserWindow::windows().isEmpty()) {
        BrowserWindow* first = BrowserWindow::windows().first();
        first->raise();
        first->activateWindow();
    }
    if (g_window) {
        g_window->leaving_ = true;
        g_window->close();
    }
}

// ---------------------------------------------------------------- Oyna

KidsWindow::KidsWindow()
    : QWidget(nullptr)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName(QStringLiteral("KidsRoot"));
    setWindowTitle(tr("Robin Kids"));
    setWindowIcon(QIcon(QStringLiteral(":/robin/assets/Robin.ico")));
    // 150% masshtabdagi 1366×768 ekranga ham sig'sin (mantiqiy ~910×480 joy).
    setMinimumSize(720, 440);
    setStyleSheet(kt::styleSheet());
    setAutoFillBackground(true);

    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(0);
    bar_ = buildBar();
    l->addWidget(bar_);

    stack_ = new QStackedWidget(this);
    home_ = new KidsHome(stack_);
    view_ = new QWebEngineView(stack_);
    auto* page = new KidsPage(KidsMode::instance().profile(), view_);
    view_->setPage(page);
    notice_ = new KidsNotice(stack_);
    stack_->addWidget(home_);
    stack_->addWidget(view_);
    stack_->addWidget(notice_);
    l->addWidget(stack_, 1);

    toast_ = new QLabel(this);
    toast_->setObjectName(QStringLiteral("KidsToast"));
    toast_->setFont(kt::font(15, QFont::DemiBold));
    toast_->hide();
    toastTimer_ = new QTimer(this);
    toastTimer_->setSingleShot(true);
    connect(toastTimer_, &QTimer::timeout, toast_, &QLabel::hide);

    connect(home_, &KidsHome::openUrl, this, &KidsWindow::openUrl);
    connect(notice_, &KidsNotice::homeRequested, this, &KidsWindow::goHome);
    connect(notice_, &KidsNotice::backRequested, this, [this] {
        if (webHasPage_) {
            stack_->setCurrentWidget(view_);
        } else {
            stack_->setCurrentWidget(home_);
        }
        updateBar();
    });

    connect(page, &KidsPage::blocked, this, &KidsWindow::showBlocked);
    connect(page, &KidsPage::openHere, this, &KidsWindow::openUrl);
    connect(view_, &QWebEngineView::urlChanged, this, [this] { updateBar(); });
    connect(view_, &QWebEngineView::titleChanged, this, [this](const QString& t) {
        updateBar();
        if (webHasPage_) {
            KidsMode::instance().recordVisit(view_->url(), t);
        }
    });
    connect(view_, &QWebEngineView::loadFinished, this, [this](bool ok) {
        const QUrl u = view_->url();
        if (!ok && !u.isEmpty() && u != QUrl(QStringLiteral("about:blank")) && !KidsMode::instance().isAllowed(u)) {
            showBlocked(u);   // masalan: server boshqa saytga yo'naltirdi va filtr to'xtatdi
            return;
        }
        if (ok && webHasPage_) {
            KidsMode::instance().recordVisit(u, view_->title());
        }
        updateBar();
    });
    connect(page, &QWebEnginePage::fullScreenRequested, this, [this](QWebEngineFullScreenRequest req) {
        req.accept();
        setFull(req.toggleOn());
    });
    auto* esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(esc, &QShortcut::activated, this, [this] {
        if (isFullScreen()) {
            view_->triggerPageAction(QWebEnginePage::ExitFullScreen);
        }
    });

    // Kamera, mikrofon, joylashuv, bildirishnoma — bolalar bo'limida hech biri berilmaydi.
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    connect(page, &QWebEnginePage::permissionRequested, this, [](QWebEnginePermission perm) { perm.deny(); });
#else
    connect(page, &QWebEnginePage::featurePermissionRequested, this,
            [page](const QUrl& origin, QWebEnginePage::Feature f) {
                page->setFeaturePermission(origin, f, QWebEnginePage::PermissionDeniedByUser);
            });
#endif

    connect(&KidsMode::instance(), &KidsMode::downloadBlocked, this, [this](const QString&) {
        showToast(tr("Robin Kids'da fayl yuklab olinmaydi."));
    });
    connect(&KidsMode::instance(), &KidsMode::changed, this, &KidsWindow::updateClock);

    clock_ = new QTimer(this);
    clock_->setInterval(1000);
    connect(clock_, &QTimer::timeout, this, [this] {
        if (isVisible() && !isMinimized()) {
            advanceClock(1);
        }
    });
    clock_->start();

    stack_->setCurrentWidget(home_);
    updateClock();
    updateBar();
}

KidsWindow::~KidsWindow()
{
    // Sahifa profildan oldin o'chishi kerak (profil ilova bilan birga yashaydi).
    delete view_;
    view_ = nullptr;
}

QWidget* KidsWindow::buildBar()
{
    auto* bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("KidsBar"));
    bar->setAttribute(Qt::WA_StyledBackground);
    bar->setFixedHeight(qMax(76, kt::scaled(56) + 20));
    auto* h = new QHBoxLayout(bar);
    h->setContentsMargins(18, 10, 18, 10);
    h->setSpacing(10);

    auto* logo = new QLabel(bar);
    logo->setPixmap(Icons::logo(40, devicePixelRatioF()));
    logo->setAccessibleName(tr("Robin"));
    h->addWidget(logo);
    auto* name = new QLabel(tr("Robin Kids"), bar);
    name->setObjectName(QStringLiteral("KidsName"));
    name->setFont(kt::font(20, QFont::Bold));
    h->addWidget(name);
    h->addSpacing(14);

    const QColor ic = kt::colors().tugmaBelgi;
    back_ = navButton(bar, Icons::get(Ic::Back, ic), tr("Orqaga"));
    forward_ = navButton(bar, Icons::get(Ic::Forward, ic), tr("Oldinga"));
    homeBtn_ = navButton(bar, kt::homeIcon(ic), tr("Bosh sahifa"));
    reload_ = navButton(bar, Icons::get(Ic::Reload, ic), tr("Yangilash"));
    for (QToolButton* b : {back_, forward_, homeBtn_, reload_}) {
        h->addWidget(b);
    }
    connect(back_, &QToolButton::clicked, this, &KidsWindow::goBack);
    connect(forward_, &QToolButton::clicked, this, [this] {
        if (view_->history()->canGoForward()) {
            stack_->setCurrentWidget(view_);
            view_->forward();
        }
    });
    connect(homeBtn_, &QToolButton::clicked, this, &KidsWindow::goHome);
    connect(reload_, &QToolButton::clicked, this, [this] { view_->reload(); });

    h->addSpacing(10);
    title_ = new QLabel(bar);
    title_->setFont(kt::font(16, QFont::DemiBold));
    title_->setMinimumWidth(80);
    title_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    h->addWidget(title_, 1);

    time_ = new QLabel(bar);
    time_->setObjectName(QStringLiteral("KidsTime"));
    time_->setFont(kt::font(14, QFont::DemiBold));
    h->addWidget(time_);

    exit_ = new QPushButton(tr("Robin Kids'dan chiqish"), bar);
    exit_->setObjectName(QStringLiteral("KidsExit"));
    exit_->setFont(kt::font(15, QFont::DemiBold));
    exit_->setCursor(Qt::PointingHandCursor);
    exit_->setAccessibleName(tr("Robin Kids'dan chiqish"));
    exit_->setToolTip(tr("Robin Kids'dan chiqish: oddiy Robin oynasiga qaytish"));
    h->addWidget(exit_);
    connect(exit_, &QPushButton::clicked, this, [] { KidsWindow::leave(); });
    return bar;
}

KidsWindow::Screen KidsWindow::screen() const
{
    if (stack_->currentWidget() == view_) {
        return Screen::Web;
    }
    if (stack_->currentWidget() == notice_) {
        return Screen::Notice;
    }
    return Screen::Home;
}

QString KidsWindow::toastText() const
{
    return toast_->isVisible() ? toast_->text() : QString();
}

void KidsWindow::openUrl(const QUrl& url)
{
    if (timeUp_) {
        return;
    }
    if (!KidsMode::instance().isAllowed(url)) {
        showBlocked(url);
        return;
    }
    webHasPage_ = true;
    stack_->setCurrentWidget(view_);
    view_->load(url);
    view_->setFocus();
    updateBar();
}

void KidsWindow::goHome()
{
    if (timeUp_) {
        return;
    }
    // Video va ovoz to'xtashi uchun sahifa bo'shatiladi.
    if (webHasPage_) {
        webHasPage_ = false;
        view_->setUrl(QUrl(QStringLiteral("about:blank")));
        view_->history()->clear();
    }
    stack_->setCurrentWidget(home_);
    updateBar();
}

void KidsWindow::goBack()
{
    if (timeUp_) {
        return;
    }
    if (screen() == Screen::Notice) {
        emit notice_->backRequested();
        return;
    }
    if (screen() == Screen::Web) {
        QWebEngineHistory* h = view_->history();
        // Orqada haqiqiy sahifa bo'lsa — unga, aks holda bosh sahifaga.
        if (h->canGoBack() && h->backItem().url() != QUrl(QStringLiteral("about:blank"))) {
            view_->back();
        } else {
            goHome();
        }
    }
}

void KidsWindow::showBlocked(const QUrl& url)
{
    if (timeUp_) {
        return;
    }
    notice_->showBlocked(url);
    stack_->setCurrentWidget(notice_);
    updateBar();
}

void KidsWindow::showToast(const QString& text)
{
    toast_->setText(text);
    toast_->adjustSize();
    toast_->move((width() - toast_->width()) / 2, height() - toast_->height() - 28);
    toast_->raise();
    toast_->show();
    toastTimer_->start(4500);
}

void KidsWindow::fitBar()
{
    auto* name = bar_->findChild<QLabel*>(QStringLiteral("KidsName"));
    const QString full = tr("Robin Kids'dan chiqish");
    exit_->setText(full);
    if (name) {
        name->show();
    }
    bar_->layout()->invalidate();
    if (bar_->layout()->minimumSize().width() > width()) {
        exit_->setText(tr("Chiqish")); // to'liq nomi maslahat va ekran o'quvchida qoladi
        bar_->layout()->invalidate();
    }
    if (name && bar_->layout()->minimumSize().width() > width()) {
        name->hide(); // logotip baribir ko'rinadi
    }
}

void KidsWindow::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    fitBar();
    if (toast_->isVisible()) {
        toast_->move((width() - toast_->width()) / 2, height() - toast_->height() - 28);
    }
}

void KidsWindow::updateBar()
{
    const Screen s = screen();
    back_->setEnabled(!timeUp_ && s != Screen::Home);
    forward_->setEnabled(!timeUp_ && s == Screen::Web && view_->history()->canGoForward());
    homeBtn_->setEnabled(!timeUp_ && s != Screen::Home);
    reload_->setEnabled(!timeUp_ && s == Screen::Web);
    QString t;
    switch (s) {
    case Screen::Home: t = tr("Bosh sahifa"); break;
    case Screen::Notice: t = notice_->titleText(); break;
    case Screen::Web: {
        t = view_->title();
        const QString host = view_->url().host();
        if (t.isEmpty() || t == view_->url().toString()) {
            t = host;
        }
        break;
    }
    }
    title_->setText(title_->fontMetrics().elidedText(t, Qt::ElideRight, qMax(80, title_->width())));
    title_->setToolTip(t);
}

void KidsWindow::advanceClock(int seconds)
{
    KidsMode& km = KidsMode::instance();
    const int before = km.remainingSeconds();
    km.addUsage(seconds);
    const int after = km.remainingSeconds();
    if (kids::crossedWarning(before, after)) {
        showToast(tr("5 daqiqa qoldi. Boshlagan ishingni yakunlab qo'y."));
    }
    updateClock();
}

void KidsWindow::updateClock()
{
    const int rem = KidsMode::instance().remainingSeconds();
    if (rem < 0) {
        time_->hide();
    } else {
        time_->setText(rem == 0 ? tr("Vaqt tugadi")
                                : tr("Qoldi: %1").arg(QString::fromStdString(kids::remainingText(rem))));
        time_->setAccessibleName(time_->text());
        const bool low = rem <= 5 * 60;
        if (time_->property("low").toBool() != low) {
            time_->setProperty("low", low);
            time_->style()->unpolish(time_);
            time_->style()->polish(time_);
        }
        time_->show();
    }
    const bool up = rem == 0;
    if (up && !timeUp_) {
        timeUp_ = true;
        if (isFullScreen()) {
            view_->triggerPageAction(QWebEnginePage::ExitFullScreen);
            setFull(false);
        }
        webHasPage_ = false;
        view_->setUrl(QUrl(QStringLiteral("about:blank")));   // video va ovoz to'xtaydi
        view_->history()->clear();
        notice_->showTimeUp();
        stack_->setCurrentWidget(notice_);
        updateBar();
    } else if (!up && timeUp_) {
        // Yangi kun boshlandi yoki kattalar vaqtni uzaytirdi.
        timeUp_ = false;
        stack_->setCurrentWidget(home_);
        updateBar();
    }
}

void KidsWindow::setFull(bool on)
{
    static bool wasMax = false;
    bar_->setVisible(!on);
    if (on) {
        wasMax = isMaximized();
        showFullScreen();
    } else if (isFullScreen()) {
        if (wasMax) {
            showMaximized();
        } else {
            showNormal();
        }
    }
}

void KidsWindow::closeEvent(QCloseEvent* e)
{
    Settings::instance().raw().setValue(kGeometry, saveGeometry());
    if (!leaving_) {
        // X bilan yopildi: butun dastur yopiladi, yashirin oddiy oynalar ham (seans saqlanadi).
        // Bolalar bo'limi belgisi qoladi — keyingi ochilishda yana shu yerdan boshlanadi.
        // Hamma oddiy oynalar birga saqlanadi (bir-birining sessiyasini ustidan yozmaydi).
        SessionKeeper::instance().quitAll();
    }
    QWidget::closeEvent(e);
}

} // namespace robin

#include "KidsWindow.moc"
