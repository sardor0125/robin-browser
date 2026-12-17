#include "AppInit.h"

#include "BrowserWindow.h"
#include "Graphics.h"
#include "KidsWindow.h"
#include "LiveChecker.h"
#include "LiveStore.h"
#include "ProfileManager.h"
#include "Settings.h"
#include "Storage.h"
#include "Theme.h"

#include <QApplication>
#include <QIcon>
#include <QPointer>
#include <QSystemTrayIcon>
#include <QTimer>

// Statik kutubxonadagi resurslar (logo, fon, Robin Focus qoidalari) aniq ulanadi.
static void initRobinResources()
{
    Q_INIT_RESOURCE(robin);
}

namespace robin {

namespace {

void applyTheme()
{
    Theme& th = Theme::instance();
    th.setReduceMotion(Settings::instance().reduceMotion());
    th.setMode(Theme::modeFromKey(Settings::instance().theme()));
    // Dizayn rang rejimidan alohida saqlanadi; Original'da rang rejimi ishlaydi.
    th.setDesign(Settings::instance().design());
    qApp->setStyleSheet(th.styleSheet(false));
}

} // namespace

void prepareApplication()
{
    QCoreApplication::setOrganizationName(QStringLiteral("Robin"));
    QCoreApplication::setApplicationName(QStringLiteral("Robin"));
    QCoreApplication::setApplicationVersion(QStringLiteral(ROBIN_VERSION));
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    graphics::applyBeforeApp();   // video karta: QApplication va WebEngine'dan oldin
}

void initApplication(QApplication& app)
{
    initRobinResources();
    app.setWindowIcon(QIcon(QStringLiteral(":/robin/assets/Robin.ico")));
    app.setFont(Theme::instance().uiFont(14));
    if (!Storage::instance().open()) {
        qWarning("Robin: ma'lumotlar bazasini ochib bo'lmadi — tarix va xatcho'plar saqlanmaydi.");
    }
    applyTheme();
    QObject::connect(&Settings::instance(), &Settings::changed, &app, [](const QString& key) {
        if (key == QLatin1String("appearance/theme") || key == QLatin1String("appearance/reduceMotion")
            || key == QLatin1String("appearance/design")) {
            applyTheme();
        }
    });
    QObject::connect(&Theme::instance(), &Theme::changed, &app,
                     [] { qApp->setStyleSheet(Theme::instance().styleSheet(false)); });
}

namespace {

// Jonli qiymat o'zgardi: faol oynada xabar; Robin oynasi faol bo'lmasa va sozlamada yoqilgan
// bo'lsa — Windows bildirishnomasi ham (tray belgisi faqat xabar paytida ko'rinadi).
void showLiveAlert(qint64 id, const QString& title, const QString& text)
{
    BrowserWindow* target = nullptr;
    for (BrowserWindow* w : BrowserWindow::windows()) {
        if (w->isPrivate()) {
            continue;
        }
        if (!target || w->isActiveWindow()) {
            target = w;
        }
    }
    if (target) {
        target->showLiveAlert(id, title, text);
    }
    const bool appActive = QApplication::activeWindow() != nullptr;
    // Bolalar bo'limi ochiq bo'lsa, kattalarning jonli xabarlari tizimga chiqarilmaydi.
    if (!appActive && !KidsWindow::current() && Settings::instance().liveSystemNotify() && QSystemTrayIcon::isSystemTrayAvailable()) {
        static QPointer<QSystemTrayIcon> tray;
        if (!tray) {
            tray = new QSystemTrayIcon(QIcon(QStringLiteral(":/robin/assets/Robin.ico")), qApp);
            tray->setToolTip(QStringLiteral("Robin"));
            QObject::connect(tray, &QSystemTrayIcon::messageClicked, qApp, [] {
                if (!BrowserWindow::windows().isEmpty()) {
                    BrowserWindow* w = BrowserWindow::windows().first();
                    w->showNormal();
                    w->raise();
                    w->activateWindow();
                }
            });
        }
        tray->show();
        tray->showMessage(title, text, QSystemTrayIcon::Information, 8000);
        QTimer::singleShot(12000, tray, [] {
            if (tray) {
                tray->hide();
            }
        });
    }
}

} // namespace

void startBackgroundServices()
{
    LiveChecker& lc = LiveChecker::instance();
    QObject::connect(&lc, &LiveChecker::alert, qApp, &showLiveAlert, Qt::UniqueConnection);
    lc.start();
}

void shutdownApplication()
{
    graphics::noteCleanExit();
    LiveChecker::instance().shutdown();
    delete KidsWindow::current();   // bolalar oynasi ham profildan oldin yopiladi
    const QList<BrowserWindow*> ws = BrowserWindow::windows();
    for (BrowserWindow* w : ws) {
        delete w;
    }
    ProfileManager::instance().shutdown();
}

} // namespace robin
