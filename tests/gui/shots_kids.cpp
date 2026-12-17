// robin_shots_kids — Robin Kids skrinshotlari (faqat sinov uchun, vaqtinchalik profilda).
// Ishlatish: tools/make_screenshots.sh <build> <papka> robin_shots_kids

#include "AppInit.h"
#include "BrowserWindow.h"
#include "SettingsPage.h"
#include "KidsMode.h"
#include "KidsWindow.h"
#include "Panels.h"

#include <QApplication>
#include <QHash>
#include <QLineEdit>
#include <QDir>
#include <QLabel>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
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

void scrollSettingsTo(BrowserWindow* win, const QString& heading)
{
    // Eski bo'lim sarlavhalari -> yangi sozlamalar oynasidagi bo'lim.
    static const QHash<QString, QString> ids = {
        {QStringLiteral("TEJAMKORLIK"), QStringLiteral("tezlik")},
        {QStringLiteral("BRAUZER XOTIRASI"), QStringLiteral("xotira")},
        {QStringLiteral("JONLI BOSH SAHIFA"), QStringLiteral("jonli")},
        {QStringLiteral("SAYTNI MOSLASH"), QStringLiteral("sayt")},
        {QStringLiteral("TILDAN MUSTAQIL O'QISH"), QStringLiteral("lugat")},
        {QStringLiteral("ROBIN KIDS"), QStringLiteral("kids")},
    };
    if (auto* sp = win->sidePanel()->findChild<SettingsPage*>()) {
        sp->showSection(ids.value(heading, heading));
    }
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

    KidsMode& km = KidsMode::instance();
    km.resetSites();
    km.addSite(QStringLiteral("ensiklopediya.test"));
    km.setLimitMinutes(60);
    km.resetToday();
    km.addUsage(18 * 60);

    auto* win = new BrowserWindow(false);
    win->addTab();
    win->setGeometry(0, 0, 1440, 900);
    win->show();

    KidsWindow* kids = nullptr;
    QList<Step> steps;
    steps << Step{1500, [&] {
        kids = KidsWindow::enter();
        kids->setGeometry(0, 0, 1440, 900);
    }};
    steps << Step{1500, [&] { shot(kids, QStringLiteral("1_robin_kids_bosh_sahifa")); }};
    steps << Step{0, [&] { kids->openUrl(QUrl(QStringLiteral("http://ensiklopediya.test/article.html"))); }};
    steps << Step{3000, [&] { shot(kids, QStringLiteral("2_ruxsatli_sayt")); }};
    steps << Step{0, [&] { kids->openUrl(QUrl(QStringLiteral("http://begona-sayt.test/"))); }};
    steps << Step{1500, [&] { shot(kids, QStringLiteral("3_ruxsatsiz_sayt_yopildi")); }};
    steps << Step{0, [&] {
        kids->goHome();
        km.resetToday();
        km.addUsage(54 * 60 + 58);
        kids->advanceClock(5);
    }};
    steps << Step{600, [&] { shot(kids, QStringLiteral("4_vaqt_ogohlantirish")); }};
    steps << Step{0, [&] { kids->advanceClock(5 * 60); }};
    steps << Step{1200, [&] { shot(kids, QStringLiteral("5_vaqt_tugadi")); }};
    steps << Step{0, [&] {
        km.setLimitMinutes(60);
        km.resetToday();
        km.addUsage(18 * 60);
        KidsWindow::leave();
    }};
    steps << Step{1500, [&] {
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (auto* bw = qobject_cast<BrowserWindow*>(w); bw && bw->isVisible()) {
                win = bw;
                break;
            }
        }
        win->setGeometry(0, 0, 1440, 900);
        win->openPanel(QStringLiteral("settings"));
    }};
    steps << Step{800, [&] { scrollSettingsTo(win, QStringLiteral("ROBIN KIDS")); }};
    steps << Step{600, [&] { shot(win, QStringLiteral("6_kattalar_sozlamasi")); }};
    // Kattalar umumiy saytni qo'shmoqchi bo'lsa — sababi bilan rad etiladi
    steps << Step{0, [&] {
        if (auto* in = win->findChild<QLineEdit*>(QStringLiteral("KidsSiteInput"))) {
            in->setText(QStringLiteral("instagram.com"));
            emit in->returnPressed();
        }
    }};
    steps << Step{500, [&] { shot(win, QStringLiteral("7_umumiy_sayt_qoshilmadi")); }};
    steps << Step{300, [&] { app.quit(); }};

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
