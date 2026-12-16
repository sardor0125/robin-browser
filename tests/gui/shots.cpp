// robin_shots — A bosqichi skrinshotlarini avtomatik oladi (faqat sinov uchun).
// Ishlatish: tools/make_screenshots.sh (Xvfb + mahalliy sinov sahifalari).
// Haqiqiy profilga tegmaydi: ROBIN_PROFILE_DIR vaqtinchalik papkaga qaratiladi.

#include "AppInit.h"
#include "BrowserWindow.h"
#include "CommandPalette.h"
#include "NewTabPage.h"
#include "Panels.h"
#include "SessionStore.h"
#include "Settings.h"
#include "Sidebar.h"
#include "Storage.h"
#include "Toolbar.h"

#include <QApplication>
#include <QDir>
#include <QLineEdit>
#include <QMenu>
#include <QScreen>
#include <QTimer>
#include <QToolButton>
#include <QWindow>

#include <functional>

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

QUrl page(const QString& host, const QString& file = {})
{
    return QUrl(QStringLiteral("http://%1/%2").arg(host, file));
}

} // namespace

int main(int argc, char* argv[])
{
    prepareApplication();
    QApplication app(argc, argv);
    initApplication(app);
    g_outDir = qEnvironmentVariable("ROBIN_SHOTS_DIR", QStringLiteral("shots"));
    QDir().mkpath(g_outDir);

    // Haqiqiy ma'lumotga o'xshash, lekin faqat vaqtinchalik profilda: seans, xatcho'plar.
    {
        WindowState ws;
        const QStringList pages = {QStringLiteral("article.html"), QStringLiteral("page2.html"),
                                   QStringLiteral("nav_a.html"), QStringLiteral("nav_b.html")};
        for (const QString& p : pages) {
            TabState t;
            t.url = page(QStringLiteral("ensiklopediya.test"), p).toString();
            t.title = p;
            t.group = QStringLiteral("Dizayn");
            ws.tabs.append(t);
        }
        SessionStore::save({ws});
        const QList<WindowState> s = SessionStore::load();
        NewTabPage::setResumeInfo(SessionStore::label(s), SessionStore::realTabCount(s));
        Storage::instance().addBookmark(QStringLiteral("Robin qushi — Ensiklopediya"),
                                        page(QStringLiteral("ensiklopediya.test"), QStringLiteral("article.html")).toString(),
                                        QStringLiteral("O'qish"));
        Storage::instance().addBookmark(QStringLiteral("Qt hujjatlari"), QStringLiteral("https://doc.qt.io/"),
                                        QStringLiteral("Dasturlash"));
    }

    auto* win = new BrowserWindow(false);
    win->addTab();
    win->setGeometry(0, 0, 1440, 900);
    win->show();

    BrowserTab* article = nullptr;
    BrowserTab* youtube = nullptr;
    BrowserWindow* priv = nullptr;

    QList<Step> steps;
    steps << Step{2500, [&] {
        shot(win, QStringLiteral("01_yangi_varaq"));
    }};
    steps << Step{0, [&] {
        win->addTab(page(QStringLiteral("ensiklopediya.test"), QStringLiteral("page2.html")), false, false);
        win->addTab(page(QStringLiteral("ensiklopediya.test"), QStringLiteral("nav_a.html")), false, false);
        BrowserTab* pinned = win->addTab(page(QStringLiteral("ensiklopediya.test"), QStringLiteral("nav_b.html")), false, false);
        pinned->setPinned(true);
        win->moveTab(win->tabCount() - 1, 0);
        article = win->addTab(page(QStringLiteral("ensiklopediya.test"), QStringLiteral("article.html")), true, false);
    }};
    steps << Step{3500, [&] { shot(win, QStringLiteral("02_sayt")); }};
    steps << Step{0, [&] { youtube = win->addTab(page(QStringLiteral("www.youtube.com")), true, false); }};
    steps << Step{3500, [&] { shot(win, QStringLiteral("03_faqat_keraklisi_oldin")); }};
    steps << Step{0, [&] { win->toggleFocusMode(); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("04_faqat_keraklisi_keyin")); }};
    steps << Step{0, [&] {
        QToolButton* fb = win->toolbar()->focusButton();
        emit fb->customContextMenuRequested(QPoint(4, 4));
    }};
    steps << Step{700, [&] { shot(win, QStringLiteral("05_faqat_keraklisi_sozlash")); }};
    steps << Step{0, [&] {
        if (QWidget* p = QApplication::activePopupWidget()) {
            p->close();
        }
        win->toggleFocusMode();   // qayta o'chirish — sahifa asl holiga qaytadi
    }};
    steps << Step{900, [&] { shot(win, QStringLiteral("06_faqat_keraklisi_qaytarildi")); }};
    steps << Step{0, [&] {
        win->setCurrent(win->tabCount() - 2);   // maqola
        win->openPanel(QStringLiteral("history"));
    }};
    steps << Step{1200, [&] { shot(win, QStringLiteral("07_tarix_paneli")); }};
    steps << Step{0, [&] { win->openPanel(QStringLiteral("bookmarks")); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("08_xatchoplar")); }};
    steps << Step{0, [&] { win->openPanel(QStringLiteral("settings")); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("09_sozlamalar")); }};
    steps << Step{0, [&] {
        win->sidePanel()->closePanel();
        win->palette()->open();
        if (auto* e = win->palette()->findChild<QLineEdit*>()) {
            e->setText(QStringLiteral("ro"));
        }
    }};
    steps << Step{900, [&] { shot(win, QStringLiteral("10_ctrl_k")); }};
    steps << Step{0, [&] {
        win->palette()->close();
        QTimer::singleShot(700, [&] {
            shot(win, QStringLiteral("11_menyu"));
            if (QWidget* p = QApplication::activePopupWidget()) {
                p->close();
            }
        });
        win->toolbar()->moreButton()->click();
    }};
    steps << Step{1000, [&] { Settings::instance().setTheme(QStringLiteral("light")); }};
    steps << Step{1500, [&] { shot(win, QStringLiteral("12_yorug_sayt")); }};
    steps << Step{0, [&] { win->setCurrent(win->tabCount() >= 6 ? 1 : 0); }};
    steps << Step{0, [&] {
        // Yangi varaqni topib, unga o'tamiz
        for (int i = 0; i < win->tabCount(); ++i) {
            if (win->tabAt(i)->isNewTab()) {
                win->setCurrent(i);
                break;
            }
        }
    }};
    steps << Step{1500, [&] { shot(win, QStringLiteral("13_yorug_yangi_varaq")); }};
    steps << Step{0, [&] { win->openPanel(QStringLiteral("history")); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("14_yorug_tarix")); }};
    steps << Step{0, [&] {
        win->sidePanel()->closePanel();
        Settings::instance().setTheme(QStringLiteral("dark"));
        win->setCurrent(win->tabCount() - 2);
        win->resize(1366, 768);
    }};
    steps << Step{1500, [&] { shot(win, QStringLiteral("15_oyna_1366x768")); }};
    steps << Step{0, [&] { win->resize(1024, 640); }};
    steps << Step{1500, [&] { shot(win, QStringLiteral("16_oyna_1024x640")); }};
    steps << Step{0, [&] {
        win->resize(1440, 900);
        for (int i = 0; i < 19; ++i) {
            win->addTab(page(QStringLiteral("ensiklopediya.test"),
                             i % 2 ? QStringLiteral("nav_c.html") : QStringLiteral("article.html")),
                        false, false);
        }
    }};
    steps << Step{4000, [&] { shot(win, QStringLiteral("17_25_varaq")); }};
    steps << Step{0, [&] { win->sidebar()->setCollapsed(true, false); }};
    steps << Step{800, [&] { shot(win, QStringLiteral("18_yigilgan_panel")); }};
    steps << Step{0, [&] {
        win->sidebar()->setCollapsed(false, false);
        win->addTab(QUrl(QStringLiteral("http://127.0.0.1:8799/")), true, false);
    }};
    steps << Step{3000, [&] { shot(win, QStringLiteral("19_xato_sahifasi")); }};
    steps << Step{0, [&] {
        priv = new BrowserWindow(true);
        priv->addTab();
        priv->setGeometry(60, 40, 1366, 820);
        priv->show();
    }};
    steps << Step{2500, [&] { shot(priv, QStringLiteral("20_maxfiy_oyna")); }};
    steps << Step{500, [&] { app.quit(); }};

    // Qadamlarni ketma-ket bajarish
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
    Q_UNUSED(article);
    Q_UNUSED(youtube);

    const int rc = app.exec();
    shutdownApplication();
    return rc;
}
