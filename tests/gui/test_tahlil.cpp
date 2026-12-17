// Robin_Tahlil.md bo'yicha tuzatishlar sinovlari (A01–J06).
// Har sinov nomi tahlildagi band raqami bilan boshlanadi. Internetga chiqilmaydi.
#include "AppInit.h"
#include "DownloadManager.h"
#include "NewTabPage.h"
#include "ProfileManager.h"
#include "SessionKeeper.h"
#include "SessionStore.h"
#include "Settings.h"
#include "TestPages.h"

#include <QApplication>
#include <QFile>
#include <QNetworkProxy>
#include <QPointer>
#include <QTest>
#include <QWebEngineProfile>

using namespace robin;

namespace {

// Yopilgan oynalar (deleteLater) haqiqatan o'chishi uchun.
bool waitGone(const std::function<bool()>& f, int ms = 5000)
{
    return test::waitFor([&] {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return f();
    }, ms);
}

void typeInto(BrowserWindow& w, BrowserTab* t, const QString& id, const QString& text)
{
    w.setCurrent(w.indexOfTab(t));
    js(t, QStringLiteral("document.getElementById('%1').focus(); true").arg(id));
    QTest::qWait(100);
    QWidget* fp = t->view()->focusProxy() ? t->view()->focusProxy() : t->view();
    QTest::keyClicks(fp, text);
    test::waitFor([&] {
        return js(t, QStringLiteral("document.getElementById('%1').value").arg(id)).toString().endsWith(text);
    });
}

QStringList sessionUrls(const QList<WindowState>& s, int window)
{
    QStringList out;
    for (const TabState& t : s.value(window).tabs) {
        out << QUrl(t.url).path();
    }
    return out;
}

} // namespace

class TahlilTest : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        BrowserWindow::setConfirmHook({});
        Settings::instance().setSaveSession(true);
        Settings::instance().setStartup(QStringLiteral("newtab"));
        SessionKeeper::instance().clearPending();
        SessionStore::clear();
    }

    void cleanup()
    {
        BrowserWindow::setConfirmHook({});
        // Sinovdan qolgan oynalar yopiladi.
        for (BrowserWindow* w : BrowserWindow::windows()) {
            delete w;
        }
        QTest::qWait(50);
    }

    // A01: oxirgi maxfiy oyna yopilgach maxfiy profil tashlanadi; keyingi maxfiy oyna
    // toza profil va bo'sh yuklamalar ro'yxatini oladi.
    void a01_maxfiyProfilTozalanadi()
    {
        auto* w = new BrowserWindow(true);
        w->show();
        BrowserTab* t = w->addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        js(t, QStringLiteral("document.cookie = 'maxfiy=1; path=/'; true"));
        QCOMPARE(js(t, QStringLiteral("document.cookie")).toString(), QStringLiteral("maxfiy=1"));
        const int avlod = ProfileManager::instance().privateGeneration();
        QPointer<QWebEngineProfile> eski = ProfileManager::instance().profile(true);
        QPointer<DownloadManager> eskiDl = ProfileManager::instance().downloads(true);

        // Ikkinchi maxfiy oyna ochiq turgan paytda birinchisi yopilsa — profil qoladi.
        auto* w2 = new BrowserWindow(true);
        w2->addTab();
        w->close();
        QVERIFY(waitGone([&] { return BrowserWindow::windows().size() == 1; }));
        QVERIFY(ProfileManager::instance().hasPrivate());
        w2->close();
        QVERIFY(waitGone([&] { return !ProfileManager::instance().hasPrivate() && !eski && !eskiDl; }));

        auto* w3 = new BrowserWindow(true);
        w3->show();
        QCOMPARE(ProfileManager::instance().privateGeneration(), avlod + 1);
        QVERIFY(ProfileManager::instance().downloads(true)->items().isEmpty());
        BrowserTab* t3 = w3->addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t3, QStringLiteral("Sahifa A")));
        QCOMPARE(js(t3, QStringLiteral("document.cookie")).toString(), QString());
        w3->close();
    }

    // A02: «Sessiyani saqlash» o'chirilsa eski fayl o'chadi, «Davom etish» taklif qilinmaydi.
    void a02_saqlashOchiqBolsaTaklifYoq()
    {
        WindowState ws;
        TabState ts;
        ts.url = QStringLiteral("https://example.com/eski");
        ws.tabs << ts;
        QVERIFY(SessionStore::save({ws}));
        SessionKeeper::instance().setPending(SessionStore::load());
        QVERIFY(SessionKeeper::instance().hasPending());

        Settings::instance().setSaveSession(false);
        QVERIFY(!QFile::exists(SessionStore::path()));
        QVERIFY(!SessionKeeper::instance().hasPending());

        // Ishga tushishda ham: fayl qolib ketgan bo'lsa — o'chiriladi va taklif qilinmaydi.
        QFile f(SessionStore::path());
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(SessionStore::toJson({ws}));
        f.close();
        Settings::instance().setStartup(QStringLiteral("restore"));
        BrowserWindow* first = SessionKeeper::openStartup({});
        QCOMPARE(first->tabCount(), 1);
        QVERIFY(first->tabAt(0)->isNewTab());
        QVERIFY(!SessionKeeper::instance().hasPending());
        QVERIFY(!QFile::exists(SessionStore::path()));
    }

    // A03: bir nechta oyna birga saqlanadi; o'zgarishdan keyin o'zi ham saqlaydi.
    void a03_barchaOynalarBirgaSaqlanadi()
    {
        SessionKeeper& k = SessionKeeper::instance();
        k.setDelayMs(100);
        auto* w1 = new BrowserWindow(false);
        w1->addTab(page(QStringLiteral("nav_a.html")));
        auto* w2 = new BrowserWindow(false);
        BrowserTab* b = w2->addTab(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(b, QStringLiteral("Sahifa B")));
        auto* p = new BrowserWindow(true);   // maxfiy oyna saqlanmaydi
        p->addTab(page(QStringLiteral("nav_c.html")));

        // Avtomatik saqlash (kutilmagan yopilishga qarshi).
        QVERIFY(test::waitFor([&] { return SessionStore::load().size() == 2; }, 5000));
        QList<WindowState> s = SessionStore::load();
        QCOMPARE(sessionUrls(s, 0), QStringList{QStringLiteral("/nav_a.html")});
        QCOMPARE(sessionUrls(s, 1), QStringList{QStringLiteral("/nav_b.html")});

        // Butun ilovadan chiqish: ikkala oyna bitta faylda qoladi (ikkinchisi birinchisini o'chirmaydi).
        k.quitAll();
        QTest::qWait(100);
        s = SessionStore::load();
        QCOMPARE(s.size(), 2);
        QCOMPARE(sessionUrls(s, 1), QStringList{QStringLiteral("/nav_b.html")});
        QVERIFY(BrowserWindow::windows().isEmpty());
        QVERIFY(!k.quitting());
        k.setDelayMs(2000);
    }

    // A04: buyruq qatoridagi manzil «tiklash» rejimida ham ochiladi va faol bo'ladi.
    void a04_buyruqQatoriTiklashdaHam()
    {
        WindowState ws;
        TabState ts;
        ts.url = page(QStringLiteral("nav_a.html")).toString();
        ts.title = QStringLiteral("Sahifa A");
        ws.tabs << ts;
        QVERIFY(SessionStore::save({ws}));
        Settings::instance().setStartup(QStringLiteral("restore"));
        BrowserWindow* first = SessionKeeper::openStartup({page(QStringLiteral("nav_c.html")).toString()});
        QCOMPARE(first->tabCount(), 2);
        QCOMPARE(QUrl(first->tabAt(0)->state().url).path(), QStringLiteral("/nav_a.html"));
        QCOMPARE(first->currentTab()->url().path(), QStringLiteral("/nav_c.html"));

        // «Yangi varaq» rejimida ham — va «Davom etish» taklifi saqlanib qoladi.
        delete first;
        Settings::instance().setStartup(QStringLiteral("newtab"));
        QVERIFY(SessionStore::save({ws}));
        first = SessionKeeper::openStartup({page(QStringLiteral("nav_b.html")).toString()});
        QCOMPARE(first->tabCount(), 1);
        QCOMPARE(first->currentTab()->url().path(), QStringLiteral("/nav_b.html"));
        QVERIFY(SessionKeeper::instance().hasPending());
    }

    // A04/A03: «Davom etish» oldingi seansning hamma oynalarini tiklaydi.
    void a03_davomEtishHammaOynalar()
    {
        WindowState w1;
        WindowState w2;
        TabState a;
        a.url = page(QStringLiteral("nav_a.html")).toString();
        TabState b;
        b.url = page(QStringLiteral("nav_b.html")).toString();
        w1.tabs << a;
        w2.tabs << b;
        QVERIFY(SessionStore::save({w1, w2}));
        BrowserWindow* first = SessionKeeper::openStartup({});
        QVERIFY(SessionKeeper::instance().hasPending());
        // Bo'sh varaqlar bilan avtomatik saqlash eski seansni o'chirmaydi.
        QVERIFY(SessionKeeper::instance().saveNow());
        QCOMPARE(SessionStore::load().size(), 2);
        SessionKeeper::instance().resumeInto(first);
        QCOMPARE(BrowserWindow::windows().size(), 2);
        QCOMPARE(QUrl(first->currentTab()->state().url).path(), QStringLiteral("/nav_a.html"));
        QCOMPARE(QUrl(BrowserWindow::windows().at(1)->currentTab()->state().url).path(), QStringLiteral("/nav_b.html"));
        QVERIFY(!SessionKeeper::instance().hasPending());
    }

    // A06: yozilgan matnli varaq so'rovsiz yopilmaydi; bekor qilinsa joyida qoladi.
    void a06_yozilganMatnSoraladi()
    {
        auto* w = new BrowserWindow(false);
        w->resize(1100, 760);
        w->show();
        BrowserTab* f = w->addTab(page(QStringLiteral("form.html")));
        QVERIFY(loaded(f, QStringLiteral("Forma")));
        BrowserTab* oddiy = w->addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(oddiy, QStringLiteral("Sahifa A")));
        typeInto(*w, f, QStringLiteral("matn"), QStringLiteral("salom"));

        int soraldi = 0;
        bool javob = false;
        BrowserWindow::setConfirmHook([&](const QString&, const QString&) {
            ++soraldi;
            return javob;
        });
        // Oddiy varaq so'ralmasdan yopiladi.
        QVERIFY(w->requestCloseTabs({oddiy}));
        QCOMPARE(soraldi, 0);
        // Yozilgan matn: bekor — varaq qoladi.
        QVERIFY(!w->requestCloseTabs({f}));
        QCOMPARE(soraldi, 1);
        QVERIFY(w->indexOfTab(f) >= 0);
        // Ctrl+W ham shu yo'ldan o'tadi.
        w->setCurrent(w->indexOfTab(f));
        QTest::keyClick(w, Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(soraldi, 2);
        QVERIFY(w->indexOfTab(f) >= 0);
        // Oynani yopish ham so'raydi; bekor — oyna ochiq qoladi.
        QVERIFY(!w->close());
        QCOMPARE(soraldi, 3);
        QVERIFY(w->isVisible());
        // Rozi bo'linsa — yopiladi.
        javob = true;
        QVERIFY(w->requestCloseTabs({f}));
        QCOMPARE(w->indexOfTab(f), -1);
        QVERIFY(w->close());
    }
};

int main(int argc, char* argv[])
{
    test::tempProfile();
    prepareApplication();
    QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    QApplication app(argc, argv);
    auto* server = new PageServer(QStringLiteral(ROBIN_TEST_PAGES));
    if (!server->listen(QHostAddress::LocalHost, 0)) {
        qFatal("Sinov serveri ishga tushmadi");
    }
    g_server = server;
    QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), server->serverPort()));
    flags += " --proxy-server=http://127.0.0.1:" + QByteArray::number(server->serverPort());
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags.trimmed());
    initApplication(app);
    TahlilTest t;
    const int r = QTest::qExec(&t, argc, argv);
    shutdownApplication();
    delete server;
    return r;
}

#include "test_tahlil.moc"
