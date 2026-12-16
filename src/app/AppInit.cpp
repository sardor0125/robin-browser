#include "AppInit.h"

#include "BrowserWindow.h"
#include "ProfileManager.h"
#include "Settings.h"
#include "Storage.h"
#include "Theme.h"

#include <QApplication>
#include <QIcon>

// Statik kutubxonadagi resurslar (logo, fon, «Faqat keraklisi» qoidalari) aniq ulanadi.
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
        if (key == QLatin1String("appearance/theme") || key == QLatin1String("appearance/reduceMotion")) {
            applyTheme();
        }
    });
    QObject::connect(&Theme::instance(), &Theme::changed, &app,
                     [] { qApp->setStyleSheet(Theme::instance().styleSheet(false)); });
}

void shutdownApplication()
{
    const QList<BrowserWindow*> ws = BrowserWindow::windows();
    for (BrowserWindow* w : ws) {
        delete w;
    }
    ProfileManager::instance().shutdown();
}

} // namespace robin
