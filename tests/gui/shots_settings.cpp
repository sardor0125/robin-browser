// robin_shots_settings — yangi Sozlamalar oynasi skrinshotlari (faqat sinov uchun, vaqtinchalik profilda).
// Ishlatish: tools/make_screenshots.sh <build> <papka> robin_shots_settings

#include "AppInit.h"
#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "Panels.h"
#include "Settings.h"
#include "SettingsPage.h"
#include "Theme.h"

#include <QApplication>
#include <QDir>
#include <QScreen>
#include <QTimer>

#include <functional>
#include <memory>

using namespace robin;

namespace {

struct Step {
    int delayMs;
    std::function<void()> run;
};

QString g_outDir;

void shot(QWidget* w, const QString& name)
{
    QScreen* s = w->screen();
    const QRect r = w->frameGeometry();
    const QPixmap p = s->grabWindow(0, r.x(), r.y(), r.width(), r.height());
    const QString path = QDir(g_outDir).filePath(name + QStringLiteral(".png"));
    p.save(path);
    qInfo("SHOT %s (%dx%d)", qPrintable(path), p.width(), p.height());
}

SettingsPage* page(BrowserWindow* win)
{
    return win->sidePanel()->findChild<SettingsPage*>();
}

} // namespace

int main(int argc, char* argv[])
{
    prepareApplication();
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    initApplication(app);
    g_outDir = qEnvironmentVariable("ROBIN_SHOTS_DIR", QStringLiteral("shots"));
    QDir().mkpath(g_outDir);

    Settings::instance().setTheme(QStringLiteral("dark"));
    auto* win = new BrowserWindow(false);
    win->addTab(QUrl(QStringLiteral("http://ensiklopediya.test/article.html")));
    win->setGeometry(0, 0, 1440, 900);
    win->show();

    QList<Step> steps;
    auto section = [&](const QString& id, const QString& name) {
        steps << Step{0, [win, id] { page(win)->showSection(id); }};
        steps << Step{700, [win, name] { shot(win, name); }};
    };
    steps << Step{2500, [win] { win->openPanel(QStringLiteral("settings")); }};
    steps << Step{900, [win] { shot(win, QStringLiteral("1_sozlamalar_qorongi")); }};
    section(QStringLiteral("korinish"), QStringLiteral("2_korinish"));
    section(QStringLiteral("tezlik"), QStringLiteral("3_tezlik"));
    section(QStringLiteral("focus"), QStringLiteral("4_robin_focus"));
    section(QStringLiteral("lugat"), QStringLiteral("5_lugat"));
    section(QStringLiteral("maxfiylik"), QStringLiteral("6_maxfiylik"));
    steps << Step{0, [win] { page(win)->setFilter(QStringLiteral("so'z")); }};
    steps << Step{600, [win] { shot(win, QStringLiteral("7_qidiruv")); }};
    steps << Step{0, [win] {
        page(win)->setFilter(QString());
        Settings::instance().setTheme(QStringLiteral("light"));
        page(win)->showSection(QStringLiteral("umumiy"));
    }};
    steps << Step{900, [win] { shot(win, QStringLiteral("8_sozlamalar_yorug")); }};
    section(QStringLiteral("focus"), QStringLiteral("9_robin_focus_yorug"));
    steps << Step{0, [win] {
        Settings::instance().setTheme(QStringLiteral("dark"));
        win->sidePanel()->closePanel();
    }};
    // Robin Focus oynachasi: qoidasi bor sayt (YouTube sinov nusxasi) va qoidasiz sayt.
    steps << Step{400, [win] { win->showFocusPopup(); }};
    steps << Step{700, [win] { shot(win, QStringLiteral("10_focus_qoidasiz_sayt")); }};
    steps << Step{0, [win] {
        if (QWidget* p = QApplication::activePopupWidget()) {
            p->close();
        }
        win->currentTab()->load(QUrl(QStringLiteral("http://www.youtube.com/")));
    }};
    steps << Step{3000, [win] { shot(win, QStringLiteral("11_youtube_oddiy")); }};
    steps << Step{0, [win] { win->toggleFocusMode(); }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("12_youtube_robin_focus")); }};
    steps << Step{0, [win] { win->showFocusPopup(); }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("13_focus_oynachasi")); }};
    steps << Step{0, [win] {
        if (QWidget* p = QApplication::activePopupWidget()) {
            p->close();
        }
        win->toggleFocusMode();
        win->resize(760, 900);
    }};
    steps << Step{900, [win] { shot(win, QStringLiteral("14_tor_oyna_rf")); }};
    steps << Step{300, [&app] { app.quit(); }};

    auto runner = std::make_shared<std::function<void(int)>>();
    *runner = [&steps, runner](int i) {
        if (i >= steps.size()) {
            return;
        }
        QTimer::singleShot(steps[i].delayMs, [&steps, runner, i] {
            steps[i].run();
            (*runner)(i + 1);
        });
    };
    (*runner)(0);
    const int rc = app.exec();
    shutdownApplication();
    return rc;
}
