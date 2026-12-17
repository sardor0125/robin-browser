// robin_shots_settings — yangi Sozlamalar oynasi skrinshotlari (faqat sinov uchun, vaqtinchalik profilda).
// Ishlatish: tools/make_screenshots.sh <build> <papka> robin_shots_settings

#include "AppInit.h"
#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "DictReview.h"
#include "DictionaryPanel.h"
#include "DictionaryStore.h"
#include "Panels.h"
#include "Settings.h"
#include "SettingsPage.h"
#include "Theme.h"

#include <QApplication>
#include <QWebEngineView>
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
    // Lug'at: panel, sahifada belgilash (izoh bilan), takrorlash.
    steps << Step{0, [win] {
        win->setGeometry(0, 0, 1440, 900);
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        auto put = [&ds](const QString& w, const QString& note, const QString& ctx, int level) {
            DictEntry e;
            e.word = w;
            e.note = note;
            e.context = ctx;
            e.lang = QStringLiteral("en");
            e.level = level;
            e.source = QStringLiteral("http://ensiklopediya.test/lugat.html");
            ds.save(e);
        };
        put(QStringLiteral("library"), QStringLiteral("kutubxona"), QStringLiteral("I spent the morning in the library."), 2);
        put(QStringLiteral("meticulous"), QStringLiteral("o'ta sinchkov, har bir mayda narsaga e'tiborli"), QString(), 1);
        put(QStringLiteral("ubiquitous"), QStringLiteral("hamma joyda uchraydigan"),
            QStringLiteral("Smartphones are ubiquitous today."), 1);
        put(QStringLiteral("take for granted"), QStringLiteral("biror narsani odatiy deb bilib, qadriga yetmaslik"),
            QStringLiteral("People often take for granted the simple things."), 1);
        put(QStringLiteral("serendipity"), QStringLiteral("tasodifan yoqimli narsa topib olish"),
            QStringLiteral("Serendipity is a happy accident."), 0);
        win->currentTab()->load(QUrl(QStringLiteral("http://ensiklopediya.test/lugat.html")));
    }};
    steps << Step{2500, [win] { win->openPanel(QStringLiteral("dictionary")); }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("15_lugat_paneli")); }};
    steps << Step{0, [win] { win->sidePanel()->closePanel(); }};
    steps << Step{400, [win] {
        win->currentTab()->view()->page()->runJavaScript(QStringLiteral(
            "(function(){var r=document.querySelector('#ibora').getBoundingClientRect();"
            "document.dispatchEvent(new MouseEvent('mousemove',{clientX:r.left+r.width/2,clientY:r.top+r.height/2,"
            "bubbles:true}));})()"));
    }};
    steps << Step{800, [win] { shot(win, QStringLiteral("16_sahifada_belgilash")); }};
    steps << Step{0, [win] {
        win->currentTab()->view()->page()->runJavaScript(QStringLiteral(
            "document.dispatchEvent(new MouseEvent('mousemove',{clientX:5,clientY:5,bubbles:true}))"));
        win->openPanel(QStringLiteral("dictionary"));
    }};
    steps << Step{500, [win] { win->sidePanel()->findChild<DictionaryPage*>()->openReview(); }};
    steps << Step{900, [win] { shot(win, QStringLiteral("17_takrorlash")); }};
    steps << Step{0, [win] {
        if (auto* d = win->findChild<DictReviewDialog*>()) {
            d->reveal();
        }
    }};
    steps << Step{500, [win] { shot(win, QStringLiteral("18_takrorlash_izoh")); }};
    steps << Step{0, [win] {
        if (auto* d = win->findChild<DictReviewDialog*>()) {
            for (int i = 0; d->position() < d->total() && i < 10; ++i) {
                d->reveal();
                d->answer(i % 2 == 0);
            }
        }
    }};
    steps << Step{600, [win] { shot(win, QStringLiteral("19_takrorlash_yakuni")); }};
    steps << Step{0, [win] {
        if (auto* d = win->findChild<DictReviewDialog*>()) {
            d->accept();
        }
        Settings::instance().setTheme(QStringLiteral("light"));
    }};
    steps << Step{1200, [win] { shot(win, QStringLiteral("20_lugat_yorug")); }};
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
