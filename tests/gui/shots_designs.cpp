// robin_shots_designs — 5 ta dizayn va dizayn tanlagich skrinshotlari (faqat sinov uchun, vaqtinchalik profilda).
// Ishlatish: tools/make_screenshots.sh <build> <papka> robin_shots_designs

#include "AppInit.h"
#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "DesignPicker.h"
#include "NewTabPage.h"
#include "Panels.h"
#include "Settings.h"
#include "SettingsPage.h"
#include "Storage.h"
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

const QStringList kDesigns = {QStringLiteral("original"), QStringLiteral("aurora"), QStringLiteral("pearl"),
                              QStringLiteral("eclipse"), QStringLiteral("samarqand")};

} // namespace

int main(int argc, char* argv[])
{
    prepareApplication();
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    initApplication(app);
    g_outDir = qEnvironmentVariable("ROBIN_SHOTS_DIR", QStringLiteral("shots"));
    QDir().mkpath(g_outDir);

    Storage::instance().setQuickLinks({
        {QStringLiteral("YouTube"), QStringLiteral("https://www.youtube.com/")},
        {QStringLiteral("Gmail"), QStringLiteral("https://mail.google.com/")},
        {QStringLiteral("Kun.uz"), QStringLiteral("https://kun.uz/")},
        {QStringLiteral("GitHub"), QStringLiteral("https://github.com/")},
        {QStringLiteral("Telegram"), QStringLiteral("https://web.telegram.org/")},
        {QStringLiteral("Vikipediya"), QStringLiteral("https://uz.wikipedia.org/")},
    });
    Settings::instance().setTheme(QStringLiteral("dark"));
    Settings::instance().setDesign(QStringLiteral("original"));

    auto* win = new BrowserWindow(false);
    win->addTab(QUrl(QStringLiteral("http://ensiklopediya.test/article.html")));
    win->addTab(QUrl());
    win->setGeometry(0, 0, 1440, 900);
    win->show();

    QList<Step> steps;
    steps << Step{2500, [] {}};
    // 1) Yangi varaq har bir dizaynda.
    int n = 1;
    for (const QString& id : kDesigns) {
        steps << Step{0, [id] { Settings::instance().setDesign(id); }};
        steps << Step{1200, [win, id, n] { shot(win, QStringLiteral("%1_yangi_varaq_%2").arg(n).arg(id)); }};
        ++n;
    }
    // 2) Original yorug' rejimda (eski sozlama ishlashini ko'rsatish).
    steps << Step{0, [] {
        Settings::instance().setDesign(QStringLiteral("original"));
        Settings::instance().setTheme(QStringLiteral("light"));
    }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("6_yangi_varaq_original_yorug")); }};
    // 3) Dizayn tanlagich: Aurora ko'rib chiqilmoqda (hali saqlanmagan).
    steps << Step{0, [win] {
        Settings::instance().setTheme(QStringLiteral("dark"));
        DesignPicker* p = DesignPicker::open(win);
        p->select(QStringLiteral("aurora"));
    }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("7_tanlagich_aurora")); }};
    steps << Step{0, [] { DesignPicker::current()->select(QStringLiteral("pearl")); }};
    steps << Step{1000, [win] { shot(win, QStringLiteral("8_tanlagich_pearl")); }};
    steps << Step{0, [] { DesignPicker::current()->reject(); }};
    // 4) Sozlamalar → Ko'rinish → Dizayn qatori (Eclipse tanlangan).
    steps << Step{600, [win] {
        Settings::instance().setDesign(QStringLiteral("eclipse"));
        win->openPanel(QStringLiteral("settings"));
    }};
    steps << Step{700, [win] { win->sidePanel()->findChild<SettingsPage*>()->showSection(QStringLiteral("korinish")); }};
    steps << Step{900, [win] { shot(win, QStringLiteral("9_sozlamalar_dizayn_eclipse")); }};
    // 5) Har bir dizaynda oddiy sahifa: yon varaqlar va asboblar paneli.
    steps << Step{0, [win] {
        win->sidePanel()->closePanel();
        win->setCurrent(0);
    }};
    n = 10;
    for (const QString& id : kDesigns) {
        steps << Step{0, [id] { Settings::instance().setDesign(id); }};
        steps << Step{1000, [win, id, n] { shot(win, QStringLiteral("%1_sahifa_%2").arg(n).arg(id)); }};
        ++n;
    }
    // 6) Robin Focus yoqilgan holat (Samarqand va Eclipse) — tugma farqi.
    steps << Step{0, [win] {
        Settings::instance().setDesign(QStringLiteral("samarqand"));
        win->currentTab()->load(QUrl(QStringLiteral("http://www.youtube.com/")));
    }};
    steps << Step{3000, [win] { win->toggleFocusMode(); }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("15_samarqand_robin_focus")); }};
    steps << Step{0, [] { Settings::instance().setDesign(QStringLiteral("eclipse")); }};
    steps << Step{1000, [win] { shot(win, QStringLiteral("16_eclipse_robin_focus")); }};
    steps << Step{0, [win] { win->toggleFocusMode(); }};
    // 7) Eclipse: yon panel ochiq va kichik oyna.
    steps << Step{300, [win] {
        win->setCurrent(1);
        win->openPanel(QStringLiteral("dictionary"));
    }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("17_eclipse_yon_panel")); }};
    steps << Step{0, [win] {
        win->sidePanel()->closePanel();
        win->setGeometry(0, 0, 1024, 640);
    }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("18_eclipse_1024x640")); }};
    steps << Step{0, [] { Settings::instance().setDesign(QStringLiteral("pearl")); }};
    steps << Step{1000, [win] { shot(win, QStringLiteral("19_pearl_1024x640")); }};
    steps << Step{0, [] { Settings::instance().setDesign(QStringLiteral("samarqand")); }};
    steps << Step{1000, [win] { shot(win, QStringLiteral("20_samarqand_1024x640")); }};
    steps << Step{0, [win] {
        Settings::instance().setDesign(QStringLiteral("aurora"));
        win->setGeometry(0, 0, 1366, 768);
    }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("21_aurora_1366x768")); }};
    // 8) Uzun nomli havolalar va ko'p havola.
    steps << Step{0, [win] {
        Settings::instance().setDesign(QStringLiteral("pearl"));
        QList<QuickLink> l = Storage::instance().quickLinks();
        l << QuickLink{QStringLiteral("O'zbekiston Respublikasi Davlat xizmatlari portali"),
                       QStringLiteral("https://my.gov.uz/")}
          << QuickLink{QStringLiteral("Toshkent axborot texnologiyalari universiteti"), QStringLiteral("https://tuit.uz/")}
          << QuickLink{QStringLiteral("Google Tarjimon"), QStringLiteral("https://translate.google.com/")};
        Storage::instance().setQuickLinks(l);
        win->setGeometry(0, 0, 1440, 900);
    }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("22_pearl_kop_havola")); }};
    steps << Step{0, [] { Settings::instance().setDesign(QStringLiteral("samarqand")); }};
    steps << Step{1000, [win] { shot(win, QStringLiteral("23_samarqand_kop_havola")); }};
    steps << Step{0, [] { Settings::instance().setDesign(QStringLiteral("aurora")); }};
    steps << Step{1000, [win] { shot(win, QStringLiteral("24_aurora_kop_havola")); }};
    // 9) Maxfiy oyna: o'z belgisi va foni saqlanadi, shaxsiy havolalar yo'q.
    auto priv = std::make_shared<BrowserWindow*>(nullptr);
    steps << Step{0, [win, priv] {
        win->hide();
        *priv = new BrowserWindow(true);
        (*priv)->addTab(QUrl());
        (*priv)->setGeometry(0, 0, 1440, 900);
        (*priv)->show();
    }};
    steps << Step{2000, [priv] { shot(*priv, QStringLiteral("25_maxfiy_aurora_tanlangan")); }};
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
