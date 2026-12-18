// Robin_Tahlil.md bo'yicha tuzatishlar sinovlari (A01–J06).
// Har sinov nomi tahlildagi band raqami bilan boshlanadi. Internetga chiqilmaydi.
#include <QVersionNumber>
#include "AppInit.h"
#include "BuildInfo.h"
#include "CaptureOverlay.h"
#include "DesignPicker.h"
#include "OcrEngine.h"
#include "KidsSettings.h"
#include "KidsMode.h"
#include "SafeFile.h"
#include "AuthDialog.h"
#include "DictReview.h"
#include "DictScript.h"
#include "DictionaryPanel.h"
#include "DictionaryStore.h"
#include "SiteEditBar.h"
#include "SiteEditor.h"
#include "BrowserWindow.h"
#include "BrowserTab.h"
#include "FocusPopup.h"
#include "FocusController.h"
#include "LiveChecker.h"
#include "LiveDialog.h"
#include "LivePicker.h"
#include "LiveScript.h"
#include "LiveStore.h"
#include "MemoryCapture.h"
#include "MemoryPanel.h"
#include "MemoryStore.h"
#include "MemoryText.h"
#include "Notice.h"
#include "SiteStyleStore.h"
#include "Storage.h"
#include "Suggestions.h"
#include "DownloadManager.h"
#include "NewTabPage.h"
#include "Overlays.h"
#include "Panels.h"
#include "ProcessStats.h"
#include "ProfileManager.h"
#include "SessionKeeper.h"
#include "SessionStore.h"
#include "Settings.h"
#include "SettingsPage.h"
#include "Sidebar.h"
#include "TestPages.h"
#include "Theme.h"

#include <cmath>
#include <algorithm>
#include <QApplication>
#include <QWheelEvent>
#include <QPainter>
#include <QPdfWriter>
#include <QTimer>
#include <QAbstractItemView>
#include <QComboBox>
#include "SettingsKit.h"
#include <QCheckBox>
#include <QStandardItemModel>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QElapsedTimer>
#include <QListWidget>
#include <QFileInfo>
#include <QFile>
#include <QFrame>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QNetworkProxy>
#include <QPointer>
#include <QTest>
#include <QScrollArea>
#include <QSet>
#include <QTreeWidget>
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

    // A07: maxfiy oynaning sozlamalarida oddiy profilni tozalovchi tugmalar yo'q;
    // oddiy oynada tugmalar va tasdiq matni qaysi profil ekanini aytadi.
    void a07_tozalashProfiliAniq()
    {
        SettingsPage maxfiy(true);
        QVERIFY(!maxfiy.findChild<QPushButton*>(QStringLiteral("ClearHistory")));
        QVERIFY(!maxfiy.findChild<QPushButton*>(QStringLiteral("ClearCache")));
        QVERIFY(!maxfiy.findChild<QPushButton*>(QStringLiteral("ClearCookies")));
        bool izoh = false;
        for (QLabel* l : maxfiy.findChildren<QLabel*>()) {
            izoh = izoh || l->text().contains(QStringLiteral("oddiy oynadagi Sozlamalar"));
        }
        QVERIFY(izoh);

        SettingsPage oddiy(false);
        auto* hist = oddiy.findChild<QPushButton*>(QStringLiteral("ClearHistory"));
        QVERIFY(hist);
        QVERIFY(hist->accessibleName().contains(QStringLiteral("Oddiy profil")));
        QString sarlavha;
        BrowserWindow::setConfirmHook([&](const QString& t, const QString&) {
            sarlavha = t;
            return false;   // bekor — hech narsa o'chmaydi
        });
        hist->click();
        QVERIFY(sarlavha.contains(QStringLiteral("Oddiy profil")));
    }

    // A08: ikkinchi ruxsat so'rovi birinchisini rad etmaydi — navbatda turadi; javobdan
    // keyin keyingisi chiqadi; sahifa almashsa qolganlari rad etiladi.
    void a08_ruxsatlarNavbatda()
    {
        auto* w = new BrowserWindow(false);
        w->resize(1100, 760);
        w->show();
        BrowserTab* t = w->addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        QStringList log;
        auto req = [&](const QString& host, const QString& what) {
            const QUrl origin(QStringLiteral("http://%1").arg(host));
            return PermissionRequest{origin, what, [&log, what] { log << QStringLiteral("ha:") + what; },
                                     [&log, what] { log << QStringLiteral("yoq:") + what; }};
        };
        t->setPermission(req(QStringLiteral("a.test"), QStringLiteral("kamera")));
        t->setPermission(req(QStringLiteral("a.test"), QStringLiteral("joylashuv")));
        QVERIFY(log.isEmpty());   // birinchisi o'zi rad etilmadi
        QCOMPARE(t->pendingPermissionCount(), 2);
        QCOMPARE(t->pendingPermission()->what, QStringLiteral("kamera"));
        auto* bar = w->findChild<QFrame*>(QStringLiteral("PermissionBar"));
        QVERIFY(bar && bar->isVisible());
        auto* label = bar->findChild<QLabel*>();
        QVERIFY(label->text().contains(QStringLiteral("kamera uchun ruxsat")));
        QVERIFY(label->text().contains(QStringLiteral("yana 1 ta")));

        // Shu manba shu ruxsatni qayta so'rasa — navbat uzaymaydi.
        t->setPermission(req(QStringLiteral("a.test"), QStringLiteral("joylashuv")));
        QCOMPARE(t->pendingPermissionCount(), 2);
        QCOMPARE(log, QStringList{QStringLiteral("yoq:joylashuv")});
        log.clear();

        t->answerPermission(true);
        QCOMPARE(log, QStringList{QStringLiteral("ha:kamera")});
        QCOMPARE(t->pendingPermission()->what, QStringLiteral("joylashuv"));
        QVERIFY(bar->isVisible());
        QVERIFY(!label->text().contains(QStringLiteral("yana")));

        // Navbat chegarasidan oshgani darhol rad etiladi.
        for (int i = 0; i < BrowserTab::kMaxPendingPermissions + 1; ++i) {
            t->setPermission(req(QStringLiteral("b%1.test").arg(i), QStringLiteral("mikrofon")));
        }
        QCOMPARE(t->pendingPermissionCount(), BrowserTab::kMaxPendingPermissions);
        QCOMPARE(log.count(QStringLiteral("yoq:mikrofon")), 2);
        log.clear();

        // Sahifa almashdi — eski hujjatning barcha so'rovlari rad etiladi.
        t->load(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));
        QCOMPARE(t->pendingPermissionCount(), 0);
        QCOMPARE(log.size(), BrowserTab::kMaxPendingPermissions);
        QVERIFY(log.contains(QStringLiteral("yoq:joylashuv")));
        QVERIFY(!bar->isVisible());
        w->close();
    }

    // C07: havolalarni yashirish Settings orqali — boshqa ochiq yangi varaqlar ham yangilanadi.
    // C01: dizayn kartalari tor oynada qatorlarga bo'linadi, tugmalar ko'rinib turadi.
    void c01_dizaynKartalariQatorlarda()
    {
        QCOMPARE(DesignPicker::columnsFor(1366), 5);
        QCOMPARE(DesignPicker::columnsFor(1093), 5);   // 1366 px, 125%
        QCOMPARE(DesignPicker::columnsFor(911), 3);    // 1366 px, 150%
        QCOMPARE(DesignPicker::columnsFor(560), 2);
        const QString eski = Settings::instance().design();
        BrowserWindow w(false);
        w.resize(820, 700);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        DesignPicker* d = DesignPicker::open(&w);
        QVERIFY(d);
        QVERIFY(test::waitFor([&] { return d->isVisible(); }, 3000));
        QVERIFY(d->columns() <= 3);
        QVERIFY(d->width() <= 820);
        QVERIFY(d->applyButton()->isVisible());
        const QRect ichki = d->rect();
        QVERIFY(ichki.contains(QRect(d->applyButton()->mapTo(d, QPoint(0, 0)), d->applyButton()->size())));
        // Pastga strelka keyingi qatordagi kartaga o'tadi.
        d->select(QStringLiteral("original"));
        QTest::keyClick(d, Qt::Key_Down);
        QCOMPARE(d->selected(), Theme::designs().at(d->columns()).id);
        QTest::keyClick(d, Qt::Key_Escape);
        QVERIFY(test::waitFor([] { return DesignPicker::current() == nullptr; }, 2000));
        QCOMPARE(Settings::instance().design(), eski);
    }

    // C10: mahkamlangan varaqlar ko'chirish va qaytarishda ham boshida, yonma-yon qoladi.
    void c10_mahkamlanganlarBirga()
    {
        BrowserWindow w(false);
        w.resize(1000, 700);
        w.show();
        BrowserTab* a = w.addTab(page(QStringLiteral("nav_a.html")));
        BrowserTab* b = w.addTab(page(QStringLiteral("nav_b.html")));
        BrowserTab* c = w.addTab(page(QStringLiteral("nav_c.html")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
        QVERIFY(loaded(b, QStringLiteral("Sahifa B")));
        QVERIFY(loaded(c, QStringLiteral("Sahifa C")));
        while (w.tabCount() > 3) {
            for (int i = 0; i < w.tabCount(); ++i) {
                if (w.tabAt(i) != a && w.tabAt(i) != b && w.tabAt(i) != c) {
                    w.closeTab(i);
                    break;
                }
            }
        }
        QCOMPARE(w.indexOfTab(a), 0);
        a->setPinned(true);
        b->setPinned(true);
        // Oddiy varaq mahkamlanganlar orasiga kira olmaydi, mahkamlangan — oddiylar orasiga.
        w.moveTab(2, 0);
        QCOMPARE(w.indexOfTab(c), 2);
        w.moveTab(0, 2);
        QCOMPARE(w.indexOfTab(a), 1);
        QCOMPARE(w.indexOfTab(c), 2);
        w.moveTab(1, 0);
        QCOMPARE(w.indexOfTab(a), 0);
        // A yopilib, Ctrl+Shift+T bilan qaytsa — yana birinchi va mahkamlangan.
        w.closeTab(0);
        w.reopenClosedTab();
        QCOMPARE(w.tabCount(), 3);
        QVERIFY(w.tabAt(0)->isPinned());
        QVERIFY(w.tabAt(1)->isPinned());
        QVERIFY(!w.tabAt(2)->isPinned());
        QCOMPARE(w.tabAt(1), b);
        QCOMPARE(w.tabAt(2), c);
        // Oddiy varaq ham avvalgi o'rniga (oxiriga) qaytadi.
        w.closeTab(2);
        w.reopenClosedTab();
        QVERIFY(!w.tabAt(2)->isPinned());
        QVERIFY(test::waitFor([&] { return w.tabAt(2)->url().toString().contains(QStringLiteral("nav_c")); }, 5000));
    }

    // C11: sahifada qidirishning kechikkan javobi boshqa varaq/so'rov natijasini buzmaydi.
    void c11_qidiruvEskiJavob()
    {
        BrowserWindow w(false);
        w.resize(1000, 700);
        w.show();
        BrowserTab* a = w.addTab(page(QStringLiteral("nav_a.html")));
        BrowserTab* b = w.addTab(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
        QVERIFY(loaded(b, QStringLiteral("Sahifa B")));
        w.setCurrent(w.indexOfTab(a));
        FindBar* fb = w.findBar();
        fb->open(QStringLiteral("Sahifa"));
        QVERIFY(test::waitFor([&] { return fb->resultText().contains(QLatin1Char('/')); }, 5000));
        // A da yangi so'rov, javobini kutmasdan B ga o'tib boshqa so'z.
        emit fb->findRequested(QStringLiteral("Sahifa"), false, false);
        w.setCurrent(w.indexOfTab(b));
        QVERIFY(!fb->isVisible());
        fb->open(QStringLiteral("hechqayerdayoqsoz"));
        QVERIFY(test::waitFor([&] { return fb->resultText() == QStringLiteral("Topilmadi"); }, 5000));
        QTest::qWait(400);
        QCOMPARE(fb->resultText(), QStringLiteral("Topilmadi"));
    }

    // C14: yon paneldagi uzun ro'yxatda strelka bilan yurilganda fokus doim ko'rinadi.
    void c14_yonPanelFokusKorinadi()
    {
        BrowserWindow w(false);
        w.resize(1000, 560);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        while (w.tabCount() < 40) {
            w.addTab(QUrl(), false, false);
        }
        auto* list = w.findChild<TabList*>();
        auto* scroll = w.findChild<QScrollArea*>(QStringLiteral("TabScroll"));
        QVERIFY(list && scroll);
        QVERIFY(test::waitFor([&] { return list->rowCount() == 40; }, 3000));
        w.setCurrent(0);
        list->setFocus(Qt::TabFocusReason);
        QVERIFY(test::waitFor([&] { return list->hasFocus(); }, 2000));
        auto korinadimi = [&](int i) {
            QCoreApplication::processEvents();
            const QRect r = list->rowRect(i);
            const QPoint tl = list->mapTo(scroll->viewport(), r.topLeft());
            return scroll->viewport()->rect().contains(QRect(tl, r.size()));
        };
        for (int i = 1; i < 40; ++i) {
            QTest::keyClick(list, Qt::Key_Down);
            QCOMPARE(list->focusedRow(), i);
            QVERIFY2(korinadimi(i), qPrintable(QStringLiteral("qator %1 ko'rinmadi").arg(i)));
        }
        QVERIFY(list->accessibleDescription().contains(QStringLiteral("40 / 40")));
        QTest::keyClick(list, Qt::Key_Home);
        QCOMPARE(list->focusedRow(), 0);
        QVERIFY(korinadimi(0));
        QTest::keyClick(list, Qt::Key_End);
        QVERIFY(korinadimi(39));
        QTest::keyClick(list, Qt::Key_Up);
        QTest::keyClick(list, Qt::Key_Return);
        QVERIFY(test::waitFor([&] { return w.currentIndex() == 38; }, 2000));
    }

    // C15: F11 dan chiqqanda oyna avvalgi holatiga (kattalashtirilgan yoki oddiy) qaytadi.
    void c15_f11AvvalgiHolat()
    {
        BrowserWindow w(false);
        w.resize(900, 640);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.showMaximized();
        QVERIFY(test::waitFor([&] { return w.windowState() & Qt::WindowMaximized; }, 3000));
        w.toggleFullScreen();
        QVERIFY(test::waitFor([&] { return w.isFullScreen(); }, 3000));
        w.toggleFullScreen();
        QVERIFY(test::waitFor([&] { return !w.isFullScreen() && (w.windowState() & Qt::WindowMaximized); }, 5000));
        // Oddiy oynada esa oddiy holat va asboblar paneli qaytadi.
        w.showNormal();
        QVERIFY(test::waitFor([&] { return !(w.windowState() & Qt::WindowMaximized); }, 3000));
        w.toggleFullScreen();
        QVERIFY(test::waitFor([&] { return w.isFullScreen(); }, 3000));
        w.toggleFullScreen();
        QVERIFY(test::waitFor([&] { return !w.isFullScreen(); }, 3000));
        QVERIFY(!(w.windowState() & Qt::WindowMaximized));
        QVERIFY(w.findChild<Sidebar*>()->isVisible());
    }

    // D01: bir xil nomli ikki yuklama parallel boshlansa ham alohida fayl nomini oladi.
    void d01_yuklamaNomiBand()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile f(dir.filePath(QStringLiteral("a.txt")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        QCOMPARE(DownloadManager::uniqueName(dir.path(), QStringLiteral("b.txt"), {}), QStringLiteral("b.txt"));
        QCOMPARE(DownloadManager::uniqueName(dir.path(), QStringLiteral("a.txt"), {}), QStringLiteral("a (1).txt"));
        QCOMPARE(DownloadManager::uniqueName(dir.path(), QStringLiteral("a.txt"), {dir.filePath(QStringLiteral("A (1).TXT"))}),
                 QStringLiteral("a (2).txt"));
        QCOMPARE(DownloadManager::uniqueName(dir.path(), QString(), {}), QStringLiteral("yuklama"));

        const QString eskiPapka = Settings::instance().downloadDir();
        Settings::instance().setDownloadDir(dir.path());
        DownloadManager* dm = ProfileManager::instance().downloads(false);
        dm->cancelActive();
        dm->removeFinished();
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        const QUrl u = page(QStringLiteral("sekin.bin"));
        t->page()->download(u);
        t->page()->download(u);
        QVERIFY(test::waitFor([&] { return dm->items().size() == 2; }, 8000));
        QStringList nomlar{dm->items().at(0).fileName, dm->items().at(1).fileName};
        nomlar.sort();
        QCOMPARE(nomlar, (QStringList{QStringLiteral("sekin (1).bin"), QStringLiteral("sekin.bin")}));

        // D02: bayt yangilanishi kartalarni qayta qurmaydi; holat o'zgarishida fokus joyida qoladi.
        DownloadsPage panel(dm);
        panel.resize(380, 500);
        panel.show();
        QVERIFY(QTest::qWaitForWindowExposed(&panel));
        const int id = dm->items().at(0).id;
        const int oldin = panel.rebuildCount();
        for (int i = 0; i < 20; ++i) {
            emit dm->itemChanged(id);
        }
        QCOMPARE(panel.rebuildCount(), oldin);
        QPushButton* bekor = nullptr;
        for (QPushButton* b : panel.findChildren<QPushButton*>(QStringLiteral("DownloadCancel"))) {
            if (b->property("downloadId").toInt() == id) {
                bekor = b;
            }
        }
        QVERIFY(bekor);
        panel.activateWindow();
        bekor->setFocus();
        QVERIFY(test::waitFor([&] { return bekor->hasFocus(); }, 2000));
        panel.reload();
        QWidget* f2 = QApplication::focusWidget();
        QVERIFY(f2 && f2->property("downloadId").toInt() == id);
        QCOMPARE(f2->objectName(), QStringLiteral("DownloadCancel"));
        dm->cancelActive();
        QVERIFY(test::waitFor([&] { return dm->activeCount() == 0; }, 5000));
        dm->removeFinished();
        Settings::instance().setDownloadDir(eskiPapka);
    }

    void c07_havolalarHammaVaraqda()
    {
        Settings::instance().setNtpShowLinks(true);
        NewTabPage a(false);
        NewTabPage b(false);
        a.resize(1000, 700);
        b.resize(1000, 700);
        a.show();
        b.show();
        auto* la = a.findChild<QWidget*>(QStringLiteral("QuickLinks"));
        auto* lb = b.findChild<QWidget*>(QStringLiteral("QuickLinks"));
        QVERIFY(la && lb);
        QVERIFY(la->isVisibleTo(&a) && lb->isVisibleTo(&b));
        Settings::instance().setNtpShowLinks(false);
        QVERIFY(!la->isVisibleTo(&a));
        QVERIFY(!lb->isVisibleTo(&b));
        Settings::instance().setNtpShowLinks(true);
        QVERIFY(lb->isVisibleTo(&b));
    }

    // C08: tezkor havolalar bitta tranzaksiyada; xatoda eski ro'yxat qoladi, signal chiqmaydi.
    void c08_tezkorHavolalarTranzaksiyada()
    {
        Storage& s = Storage::instance();
        QVERIFY(s.isOpen());
        const QList<QuickLink> eski{{QStringLiteral("A"), QStringLiteral("https://a.example/")},
                                    {QStringLiteral("B"), QStringLiteral("https://b.example/")}};
        QVERIFY(s.setQuickLinks(eski));
        QSignalSpy spy(&s, &Storage::quickLinksChanged);
        s.setQuickLinkFailAtForTest(1);
        const QList<QuickLink> yangi{{QStringLiteral("X"), QStringLiteral("https://x.example/")},
                                     {QStringLiteral("Y"), QStringLiteral("https://y.example/")},
                                     {QStringLiteral("Z"), QStringLiteral("https://z.example/")}};
        QVERIFY(!s.setQuickLinks(yangi));
        s.setQuickLinkFailAtForTest(-1);
        QVERIFY(!s.lastError().isEmpty());
        QCOMPARE(spy.count(), 0);
        QCOMPARE(s.quickLinks().size(), 2);
        QCOMPARE(s.quickLinks().at(0).title, QStringLiteral("A"));
        QVERIFY(s.setQuickLinks(yangi));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(s.quickLinks().size(), 3);
    }

    // J02: baza ochilmasa oynada doimiy ogohlantirish ko'rinadi; ochilsa yo'qoladi.
    void j02_bazaOchilmasaOgohlantirish()
    {
        Storage& s = Storage::instance();
        const QString asl = s.path();
        QTemporaryDir dir;
        // Yangi bazada migratsiya oxirigacha o'tadi.
        QVERIFY(s.open(dir.filePath(QStringLiteral("yangi.sqlite"))));
        QCOMPARE(s.schemaVersion(), 5);
        auto* w = new BrowserWindow(false);
        w->show();
        auto* notice = w->findChild<QFrame*>(QStringLiteral("StorageNotice"));
        QVERIFY(notice);
        QVERIFY(!notice->isVisibleTo(w));
        // Papka nomi bilan ochib bo'lmaydi — ogohlantirish chiqadi.
        QSignalSpy spy(&s, &Storage::statusChanged);
        QVERIFY(!s.open(dir.path()));
        QVERIFY(spy.count() >= 1);
        QVERIFY(!s.isOpen());
        QVERIFY(test::waitFor([&] { return notice->isVisibleTo(w); }));
        QVERIFY(s.open(asl));
        QVERIFY(test::waitFor([&] { return !notice->isVisibleTo(w); }));
        w->close();
    }

    // B05: tavsiyadagi sarlavha — shu manzilning eng so'nggi sarlavhasi.
    void b05_tavsiyaSonggiSarlavha()
    {
        Storage& s = Storage::instance();
        const QString url = QStringLiteral("https://sarlavha.example/sahifa");
        QVERIFY(s.addVisit(url, QStringLiteral("Eski sarlavha")) > 0);
        QVERIFY(s.addVisit(url, QStringLiteral("Yangi sarlavha")) > 0);
        const auto r = s.suggestions(QStringLiteral("sarlavha.example"));
        QCOMPARE(r.size(), 1);
        QCOMPARE(r.first().title, QStringLiteral("Yangi sarlavha"));
    }

    // B07: ochiq varaqning manzilini aynan yozganda ham «Ochiq varaqqa o'tish» qatori qoladi va
    // tanlansa yangi nusxa ochilmaydi — mavjud varaqqa o'tiladi.
    void b07_ochiqVaraqqaOtish()
    {
        // Statik yig'ish: manzil satri + o'sha manzildagi ochiq varaq, ikkalasi ham bor.
        Suggestion tab;
        tab.kind = Suggestion::Kind::Varaq;
        tab.title = QStringLiteral("B07 sahifa");
        tab.url = QStringLiteral("http://b07.test/");
        tab.tabIndex = 0;
        const auto r = Suggestions::build(QStringLiteral("http://b07.test"), {tab});
        QVERIFY(r.size() >= 2);
        QCOMPARE(r.at(0).kind, Suggestion::Kind::Manzil);
        QCOMPARE(r.at(1).kind, Suggestion::Kind::Varaq);
        QCOMPARE(r.at(1).tabIndex, 0);
        // Tarixdagi bir xil manzil takrorlanmaydi; ro'yxat chegarasi oshmaydi.
        Storage::instance().addVisit(QStringLiteral("http://b07.test/"), QStringLiteral("B07 tarix"));
        const auto r2 = Suggestions::build(QStringLiteral("http://b07.test"), {tab});
        int tarix = 0;
        for (const auto& x : r2) {
            tarix += x.kind == Suggestion::Kind::Tarix && x.url.startsWith(QLatin1String("http://b07.test")) ? 1 : 0;
        }
        QCOMPARE(tarix, 0);
        for (int i = 0; i < 20; ++i) {
            Storage::instance().addVisit(QStringLiteral("http://b07ko.test/%1").arg(i), QStringLiteral("B07 ko'p %1").arg(i));
        }
        QVERIFY(Suggestions::build(QStringLiteral("b07ko"), {}, 3).size() <= 3);

        // Oyna orqali: birinchi varaqdagi manzil ikkinchi varaqda yoziladi — yangi varaq ochilmaydi.
        g_server->addFile(QStringLiteral("/b07.html"), "<!doctype html><title>B07 birinchi</title><p>bir");
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        BrowserTab* a = w.addTab(page(QStringLiteral("b07.html"), QStringLiteral("b07.test")));
        QVERIFY(loaded(a, QStringLiteral("B07 birinchi")));
        BrowserTab* b = w.addTab();
        QVERIFY(test::waitFor([&] { return w.currentTab() == b; }));
        const int oldin = w.tabCount();
        auto* edit = w.findChild<QLineEdit*>(QStringLiteral("AddressEdit"));
        QVERIFY(edit);
        edit->setFocus();
        edit->setText(a->url().toString());
        emit edit->textEdited(edit->text());
        QVERIFY(edit->completer());
        QAbstractItemView* popup = edit->completer()->popup();
        QVERIFY(popup);
        QVERIFY(test::waitFor([&] { return popup->model() && popup->model()->rowCount() >= 2; }));
        int row = -1;
        for (int i = 0; i < popup->model()->rowCount(); ++i) {
            if (popup->model()->index(i, 0).data(Qt::UserRole + 2).toInt() == int(Suggestion::Kind::Varaq)) {
                row = i;
            }
        }
        QVERIFY(row >= 1);
        popup->setCurrentIndex(popup->model()->index(row, 0));
        QTest::keyClick(popup, Qt::Key_Return);
        QVERIFY(test::waitFor([&] { return w.currentTab() == a; }));
        QCOMPARE(w.tabCount(), oldin);
        g_server->removeFile(QStringLiteral("/b07.html"));
    }

    // D06: tezlik raqamlari nimani o'lchashini aniq aytadi; birinchi sahifa tayyorligi alohida.
    void d06_olchovNomlari()
    {
        QVERIFY(!ProcessStats::memoryKind().isEmpty());
        if (ProcessStats::startupMs() < 0) {
            ProcessStats::markStart();
        }
        SettingsPage sp(false);
        sp.resize(900, 700);
        sp.show();
        QApplication::processEvents();
        QStringList captions;
        for (QLabel* l : sp.findChildren<QLabel*>(QStringLiteral("StatCaption"))) {
            captions << l->text();
        }
        const QString all = captions.join(QLatin1Char('|'));
        QVERIFY2(all.contains(ProcessStats::memoryKind()), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("birinchi sahifa")), qPrintable(all));
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(test::waitFor([&] { return !t->isLoading() && ProcessStats::firstPageMs() >= 0; }));
        QVERIFY(ProcessStats::firstPageMs() >= ProcessStats::startupMs());
    }

    // H08: kasrli masshtabda (125%, 150%, 175%) ma'lum rangli kataklardan har bir mantiqiy
    // pikselda aynan o'sha katak rangi olinadi — bir piksel siljish yo'q.
    // J05: har yig'ishda versiya, commit va sana bir xil belgi bilan ko'rinadi.
    void j05_yigishBelgisi()
    {
        QCOMPARE(buildinfo::version(), QCoreApplication::applicationVersion());
        QVERIFY(QVersionNumber::fromString(buildinfo::version()) >= QVersionNumber(0, 2, 0));
        const QString c = buildinfo::commit();
        static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{7}$"));
        QVERIFY2(c == QStringLiteral("noma'lum") || hex.match(c).hasMatch(), qPrintable(c));
        QVERIFY(QDate::fromString(buildinfo::date(), Qt::ISODate).isValid());
        QVERIFY(buildinfo::label().contains(buildinfo::version()) && buildinfo::label().contains(c));
        SettingsPage p(false);
        auto* lbl = p.findChild<QLabel*>(QStringLiteral("SettingsBuild"));
        QVERIFY(lbl);
        QCOMPARE(lbl->text(), buildinfo::label());
        QVERIFY(lbl->accessibleName().contains(buildinfo::version()));
    }

    // J06: BrowserWindow bo'laklarga ajratildi (xotira amallari, varaq yopish va seans).
    // Ajratilgan qoidalar va xatti-harakat o'zgarmaganini qulflaymiz.
    void j06_ajratilganQismlar()
    {
        // Xotira qoidalari endi memtext:: da.
        QVERIFY(memtext::samePage(QUrl(QStringLiteral("https://Example.com/a/b/#qism")), QStringLiteral("https://example.com/a/b")));
        QVERIFY(memtext::samePage(QUrl(QStringLiteral("https://example.com/a?x=1")), QStringLiteral("https://example.com/a/?x=1")));
        QVERIFY(!memtext::samePage(QUrl(QStringLiteral("https://example.com/a?x=1")), QStringLiteral("https://example.com/a?x=2")));
        QVERIFY(!memtext::samePage(QUrl(QStringLiteral("https://example.org/a")), QStringLiteral("https://example.com/a")));
        QVERIFY(memtext::canReopen(QUrl(QStringLiteral("https://example.com/"))));
        QVERIFY(memtext::canReopen(QUrl(QStringLiteral("HTTP://example.com/"))));
        QVERIFY(memtext::canReopen(QUrl::fromLocalFile(QStringLiteral("/tmp/a.html"))));
        QVERIFY(!memtext::canReopen(QUrl(QStringLiteral("javascript:alert(1)"))));
        QVERIFY(!memtext::canReopen(QUrl(QStringLiteral("data:text/html,salom"))));
        QVERIFY(!memtext::canReopen(QUrl()));

        // Seans: holat olinadi va boshqa oynada xuddi shunday tiklanadi (mahkamlanganlar boshida).
        BrowserWindow w(false);
        w.resize(1000, 700);
        w.show();
        BrowserTab* a = w.addTab(page(QStringLiteral("nav_a.html")));
        BrowserTab* b = w.addTab(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
        QVERIFY(loaded(b, QStringLiteral("Sahifa B")));
        b->setPinned(true);
        w.setCurrent(w.indexOfTab(a));
        const WindowState st = w.sessionState();
        QCOMPARE(int(st.tabs.size()), w.tabCount());
        QCOMPARE(st.current, w.indexOfTab(a));

        BrowserWindow w2(false);
        w2.resize(1000, 700);
        w2.show();
        w2.restoreSession(st);
        QCOMPARE(w2.tabCount(), w.tabCount());   // bo'sh yangi varaq o'rniga tiklandi
        QVERIFY(w2.tabAt(0)->isPinned());
        QVERIFY(test::waitFor([&] { return w2.currentTab() && w2.currentTab()->url().toString().contains(QStringLiteral("nav_a")); }, 8000));

        // Varaqni yopish: yozilmagan varaq so'ralmasdan yopiladi, keyin qaytariladi.
        int soraldi = 0;
        BrowserWindow::setConfirmHook([&](const QString&, const QString&) {
            ++soraldi;
            return false;
        });
        const int n = w2.tabCount();
        QVERIFY(w2.requestCloseTabs({w2.currentTab()}));
        QCOMPARE(soraldi, 0);
        QCOMPARE(w2.tabCount(), n - 1);
        w2.reopenClosedTab();
        QCOMPARE(w2.tabCount(), n);
        BrowserWindow::setConfirmHook({});
    }

    // D04: haqiqiy oynada uxlatish — veb-muharrirga (contenteditable) yozilgan varaq uyg'oq qoladi,
    // bo'sh faol bo'lmagan varaq uxlaydi, uyg'onganda orqaga ham, oldinga ham yo'l saqlanadi.
    // D03: oddiy va maxfiy oynada bittadan tugamagan yuklama. Har bir oyna yopilishida faqat o'z
    // yuklamasi haqida so'raladi; maxfiy oyna yopilsa oddiy yuklama davom etadi.
    void d03_yuklamaOynaYopilishi()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString eskiPapka = Settings::instance().downloadDir();
        Settings::instance().setDownloadDir(dir.path());
        DownloadManager* oddiyDl = ProfileManager::instance().downloads(false);
        oddiyDl->cancelActive();
        oddiyDl->removeFinished();

        auto* wN = new BrowserWindow(false);
        wN->show();
        BrowserTab* tN = wN->addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(tN, QStringLiteral("Sahifa A")));
        auto* wP = new BrowserWindow(true);
        wP->show();
        BrowserTab* tP = wP->addTab(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(tP, QStringLiteral("Sahifa B")));
        QPointer<DownloadManager> maxfiyDl = ProfileManager::instance().downloads(true);
        tN->page()->download(page(QStringLiteral("sekin.bin")));
        tP->page()->download(page(QStringLiteral("sekin.bin")));
        QVERIFY(test::waitFor([&] { return oddiyDl->activeCount() == 1 && maxfiyDl && maxfiyDl->activeCount() == 1; }, 8000));

        QStringList matnlar;
        bool javob = false;
        BrowserWindow::setConfirmHook([&](const QString&, const QString& text) {
            matnlar << text;
            return javob;
        });
        // Maxfiy oyna: bekor — oyna va yuklama qoladi.
        QVERIFY(!wP->close());
        QCOMPARE(matnlar.size(), 1);
        QVERIFY2(matnlar.first().contains(QStringLiteral("maxfiy")), qPrintable(matnlar.first()));
        QVERIFY(wP->isVisible());
        QCOMPARE(maxfiyDl->activeCount(), 1);
        // Rozi — maxfiy oyna yopiladi, maxfiy yuklama to'xtaydi, oddiy yuklama davom etadi.
        javob = true;
        QVERIFY(wP->close());
        QCOMPARE(matnlar.size(), 2);
        QVERIFY(waitGone([&] { return !ProfileManager::instance().hasPrivate() && !maxfiyDl; }));
        QCOMPARE(oddiyDl->activeCount(), 1);
        // Oddiy oyna: o'z yuklamasi haqida so'raydi (maxfiy so'zisiz); bekor — qoladi.
        javob = false;
        QVERIFY(!wN->close());
        QCOMPARE(matnlar.size(), 3);
        QVERIFY2(!matnlar.last().contains(QStringLiteral("maxfiy")), qPrintable(matnlar.last()));
        QCOMPARE(oddiyDl->activeCount(), 1);
        // Yuklama to'xtatilgach — so'ramasdan yopiladi.
        oddiyDl->cancelActive();
        QVERIFY(test::waitFor([&] { return oddiyDl->activeCount() == 0; }, 5000));
        QVERIFY(wN->close());
        QVERIFY2(matnlar.size() == 3, qPrintable(matnlar.join(QStringLiteral(" | "))));
        BrowserWindow::setConfirmHook({});
        oddiyDl->removeFinished();
        Settings::instance().setDownloadDir(eskiPapka);
    }

    // E02: uch xil manzildagi avtomatik tekshiruv navbatda. Birinchisi ketayotganda pauza bosilsa,
    // qolganlari boshlanmaydi; qo'lda «Hozir yangilash» pauzada ham ishlaydi.
    void e02_pauzadaNavbatToxtaydi()
    {
        LiveStore& ls = LiveStore::instance();
        ls.clear();
        const QByteArray html = "<!doctype html><meta charset=utf-8><title>Narx</title><span id=v>100</span>";
        QList<qint64> ids;
        for (const char* nom : {"/e02a.html", "/e02b.html", "/e02c.html"}) {
            g_server->addFile(QString::fromLatin1(nom), html);
            LiveItem it;
            it.title = QStringLiteral("Narx");
            it.url = page(QString::fromLatin1(nom + 1)).toString();
            it.selector = QStringLiteral(R"({"path":"#v","tag":"span","label":""})");
            it.kind = LiveKind::Son;
            it.value = QStringLiteral("100");
            it.status = LiveStatus::Ok;
            it.nextAt = QDateTime::currentDateTime().addSecs(3600);
            ids << ls.add(it);
            QVERIFY(ids.last() > 0);
        }
        auto hits = [](const char* nom) { return g_server->hits(QString::fromLatin1(nom)); };
        const int a0 = hits("/e02a.html"), b0 = hits("/e02b.html"), c0 = hits("/e02c.html");
        LiveChecker& lc = LiveChecker::instance();
        lc.setSettleMs(200);
        QSignalSpy checked(&lc, &LiveChecker::checked);
        Settings::instance().setLivePaused(false);
        lc.enqueueAutoForTest(ids);
        QVERIFY(lc.busy());
        Settings::instance().setLivePaused(true);
        // Ketayotgan birinchisi tugaydi.
        QVERIFY(test::waitFor([&] { return !checked.isEmpty(); }, 60000));
        QCOMPARE(checked.first().at(0).toLongLong(), ids.at(0));
        QTest::qWait(1500);
        QCOMPARE(checked.size(), 1);
        QVERIFY(!lc.busy());
        QCOMPARE(hits("/e02a.html") - a0, 1);
        QCOMPARE(hits("/e02b.html") - b0, 0);
        QCOMPARE(hits("/e02c.html") - c0, 0);
        // Qo'lda so'ralgani pauzada ham bajariladi, boshqasi qo'shilib ketmaydi.
        lc.checkNow(ids.at(2));
        QVERIFY(test::waitFor([&] { return checked.size() >= 2; }, 60000));
        QCOMPARE(checked.last().at(0).toLongLong(), ids.at(2));
        QTest::qWait(500);
        QCOMPARE(hits("/e02b.html") - b0, 0);
        QCOMPARE(hits("/e02c.html") - c0, 1);
        Settings::instance().setLivePaused(false);
        ls.clear();
        for (const char* nom : {"/e02a.html", "/e02b.html", "/e02c.html"}) {
            g_server->removeFile(QString::fromLatin1(nom));
        }
    }

    // F05: PDF matni orqa oqimda olinadi. 1 betli fayl to'liq, 501 betlida qaysi betgacha saqlangani
    // aytiladi, rasmdan iborat PDF va buzilgan fayl tushunarli xabar beradi.
    void f05_pdfFondaVaChegara()
    {
        MemoryStore& m = MemoryStore::instance();
        if (!m.isOpen()) {
            QVERIFY(m.open());
        }
        Settings::instance().setMemoryEnabled(true);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto pdf = [&](const QString& name, int pages, bool text) {
            const QString path = dir.filePath(name);
            QPdfWriter w(path);
            QPainter p(&w);
            for (int i = 0; i < pages; ++i) {
                if (i > 0) {
                    w.newPage();
                }
                if (text) {
                    p.drawText(QPointF(200, 400), QStringLiteral("bet %1 olmalar haqida").arg(i + 1));
                } else {
                    p.fillRect(QRectF(100, 100, 2000, 2000), Qt::darkGreen);
                }
            }
            p.end();
            return path;
        };
        QElapsedTimer tayyorlash;
        tayyorlash.start();
        const QString bir = pdf(QStringLiteral("bir.pdf"), 1, true);
        const QString katta = pdf(QStringLiteral("katta.pdf"), 501, true);
        const QString rasm = pdf(QStringLiteral("rasm.pdf"), 2, false);
        const QString buzuq = dir.filePath(QStringLiteral("buzuq.pdf"));
        {
            QFile f(buzuq);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("%PDF-1.4\nbuzilgan");
        }
        qInfo("F05: PDFlar %lld ms da tayyorlandi", qint64(tayyorlash.elapsed()));

        MemoryCapture mc;
        struct Javob {
            bool keldi = false;
            int n = 0;
            QString xato;
        };
        auto ishla = [&](const QString& path) {
            auto j = std::make_shared<Javob>();
            mc.indexPdfForTest(path, [j](int n, const QString& e) {
                j->keldi = true;
                j->n = n;
                j->xato = e;
            });
            // Natija darhol emas — ish orqa oqimda; shu paytda oyna hodisalari ishlayveradi.
            const bool darhol = j->keldi;
            int tik = 0;
            QTimer t;
            QObject::connect(&t, &QTimer::timeout, [&] { ++tik; });
            t.start(5);
            test::waitFor([&] { return j->keldi; }, 120000);
            t.stop();
            qInfo("F05: %s — %d parcha, tik %d, xabar: %s", qPrintable(QFileInfo(path).fileName()), j->n, tik,
                  qPrintable(j->xato));
            return std::make_tuple(darhol, *j);
        };
        {
            auto [darhol, j] = ishla(bir);
            QVERIFY(!darhol && j.keldi);
            QVERIFY(j.n > 0);
            QVERIFY2(j.xato.isEmpty(), qPrintable(j.xato));
        }
        {
            auto [darhol, j] = ishla(katta);
            QVERIFY(!darhol && j.keldi);
            QVERIFY(j.n > 0);
            QVERIFY2(j.xato.contains(QStringLiteral("500")) && j.xato.contains(QStringLiteral("501")), qPrintable(j.xato));
        }
        {
            auto [darhol, j] = ishla(rasm);
            QVERIFY(!darhol && j.keldi);
            QCOMPARE(j.n, 0);
            QVERIFY2(j.xato.contains(QStringLiteral("matn topilmadi")), qPrintable(j.xato));
        }
        {
            auto [darhol, j] = ishla(buzuq);
            QVERIFY(!darhol && j.keldi);
            QCOMPARE(j.n, 0);
            QVERIFY2(j.xato.contains(QStringLiteral("ochib bo'lmadi")), qPrintable(j.xato));
        }
        QVERIFY(!m.search(QStringLiteral("olmalar")).isEmpty());

        // Jarayon foizi: oxirida «500 / 500» albatta keladi.
        {
            const QString key = memtext::cleanUrl(QUrl::fromLocalFile(katta)).toString();
            QSignalSpy spy(&mc, &MemoryCapture::pdfProgress);
            auto [darhol, j] = ishla(katta);
            QVERIFY(j.keldi && j.n > 0);
            QVERIFY(spy.count() >= 1);
            const QList<QVariant> oxirgi = spy.last();
            QCOMPARE(oxirgi.at(0).toString(), key);
            QCOMPARE(oxirgi.at(1).toInt(), 500);
            QCOMPARE(oxirgi.at(2).toInt(), 500);
            QVERIFY(!mc.pdfRunning(key));
        }
        // «Bekor qilish»: hech narsa saqlanmaydi, tushunarli xabar, keyin qayta ishga tushirish mumkin.
        {
            const QString yangi = pdf(QStringLiteral("bekor.pdf"), 40, true);
            const QString key = memtext::cleanUrl(QUrl::fromLocalFile(yangi)).toString();
            auto j = std::make_shared<Javob>();
            mc.indexPdfForTest(yangi, [j](int n, const QString& e) {
                j->keldi = true;
                j->n = n;
                j->xato = e;
            });
            QVERIFY(mc.pdfRunning(key));
            mc.cancelPdf(key);
            QVERIFY(test::waitFor([&] { return j->keldi; }, 60000));
            QCOMPARE(j->n, 0);
            QVERIFY2(j->xato.contains(QStringLiteral("bekor qilindi")), qPrintable(j->xato));
            QVERIFY(!mc.pdfRunning(key));
            QVERIFY(!m.hasPage(key));
            auto [d2, j2] = ishla(yangi);
            QVERIFY(j2.n > 0);
            QVERIFY(m.hasPage(key));
        }
    }

    void d04_uxlatishHaqiqiyHolat()
    {
        BrowserWindow w(false);
        w.resize(1200, 800);
        w.show();
        BrowserTab* n = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(n, QStringLiteral("Sahifa A")));
        n->load(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(n, QStringLiteral("Sahifa B")));
        n->load(page(QStringLiteral("nav_c.html")));
        QVERIFY(loaded(n, QStringLiteral("Sahifa C")));
        n->back();
        QVERIFY(loaded(n, QStringLiteral("Sahifa B")));
        QVERIFY(n->nav()->canForward());

        BrowserTab* e = w.addTab(page(QStringLiteral("muharrir.html")));
        QVERIFY(loaded(e, QStringLiteral("Muharrir")));
        w.setCurrent(w.indexOfTab(e));
        js(e, QStringLiteral("document.getElementById('ed').focus(); true"));
        QTest::qWait(100);
        QWidget* fp = e->view()->focusProxy() ? e->view()->focusProxy() : e->view();
        QTest::keyClicks(fp, QStringLiteral("xat"));
        QVERIFY(test::waitFor([&] {
            return js(e, QStringLiteral("document.getElementById('ed').textContent")).toString() == QLatin1String("xat");
        }));
        BrowserTab* joriy = w.addTab(page(QStringLiteral("page2.html")));
        QVERIFY(test::waitFor([&] { return !joriy->isLoading(); }));
        w.setCurrent(w.indexOfTab(joriy));

        const qint64 kelajak = QDateTime::currentMSecsSinceEpoch() + 3LL * 3600 * 1000;
        w.sleepIdleTabs(kelajak, true);
        QVERIFY(test::waitFor([&] { return n->isDormant(); }, 5000));
        QTest::qWait(300);
        QVERIFY(!e->isDormant());       // muharrirdagi yozuv saqlanmagan
        QVERIFY(!joriy->isDormant());
        bool keldi = false;
        SleepVerdict hukm = SleepVerdict::Mumkin;
        w.sleepTab(e, true, kelajak, [&](SleepVerdict v) { keldi = true; hukm = v; });
        QVERIFY(test::waitFor([&] { return keldi; }, 5000));
        QCOMPARE(int(hukm), int(SleepVerdict::SaqlanmaganMatn));
        QCOMPARE(js(e, QStringLiteral("document.getElementById('ed').textContent")).toString(), QStringLiteral("xat"));

        // Uyg'otish: o'sha joy (B), orqaga A va oldinga C yo'llari saqlangan.
        w.setCurrent(w.indexOfTab(n));
        QVERIFY(!n->isDormant());
        QVERIFY(loaded(n, QStringLiteral("Sahifa B")));
        QVERIFY(n->nav()->canBack());
        QVERIFY(n->nav()->canForward());
        n->forward();
        QVERIFY(loaded(n, QStringLiteral("Sahifa C")));
        n->back();
        QVERIFY(loaded(n, QStringLiteral("Sahifa B")));
        n->back();
        QVERIFY(loaded(n, QStringLiteral("Sahifa A")));
    }

    void h08_rangKasrliMasshtab()
    {
        const QColor ranglar[4] = {QColor(220, 40, 40), QColor(30, 160, 60), QColor(40, 80, 220), QColor(240, 200, 20)};
        for (const double dpr : {1.0, 1.25, 1.5, 1.75, 2.0}) {
            const int logical = 40;
            const int phys = int(std::ceil(logical * dpr));
            QImage img(phys, phys, QImage::Format_RGB32);
            for (int y = 0; y < phys; ++y) {
                for (int x = 0; x < phys; ++x) {
                    // Katak chegarasi mantiqiy 10 pikselda; fizik piksel markazi qaysi katakka tushsa — o'sha rang.
                    const int cx = std::min(3, int(((x + 0.5) / dpr) / 10.0));
                    const int cy = std::min(3, int(((y + 0.5) / dpr) / 10.0));
                    img.setPixelColor(x, y, ranglar[(cx + cy) % 4]);
                }
            }
            img.setDevicePixelRatio(dpr);
            const QRect view(5, 7, logical, logical);
            QWidget host;
            CaptureOverlay ov(img, view, &host);
            for (int ly = 0; ly < logical; ++ly) {
                for (int lx = 0; lx < logical; ++lx) {
                    const QColor want = ranglar[(lx / 10 + ly / 10) % 4];
                    const QColor got = ov.colorAt(view.topLeft() + QPoint(lx, ly));
                    QVERIFY2(got == want, qPrintable(QStringLiteral("dpr %1, nuqta %2,%3: %4 o'rniga %5")
                                                         .arg(dpr).arg(lx).arg(ly).arg(want.name(), got.name())));
                }
            }
            QVERIFY(!ov.colorAt(view.topLeft() - QPoint(1, 1)).isValid());
            QVERIFY(!ov.colorAt(view.bottomRight() + QPoint(1, 1)).isValid());
        }
    }

    // C16: tor panelda uzun so'z va katta shrift — tugma qator chegarasidan chiqmaydi,
    // to'liq nomi maslahatda qoladi, dastur matnni almashtirsa yangi matn ko'rinadi.
    void c16_torPaneldaUzunTugmalar()
    {
        auto ichida = [](QWidget* w) {
            const QRect host = w->parentWidget()->rect();
            return w->geometry().left() >= host.left() && w->geometry().right() <= host.right();
        };
        const QString uzun = QString(80, QLatin1Char('w'));
        DictionaryPage dp(false);
        QFont f = dp.font();
        f.setPointSizeF(f.pointSizeF() * 1.5);
        dp.setFont(f);
        dp.resize(260, 700);
        dp.show();
        QList<DictMatch> ms;
        for (const QString& w : {uzun, QStringLiteral("library"), QStringLiteral("take for granted")}) {
            DictMatch m;
            m.entry.word = w;
            m.count = 2;
            ms << m;
        }
        dp.setPageMatches(ms, true);
        QVERIFY(test::waitFor([&] {
            const auto chips = dp.findChildren<QPushButton*>(QStringLiteral("DictChip"));
            return chips.size() == 3 && chips.first()->isVisible();
        }));
        QApplication::processEvents();
        QVERIFY2(dp.minimumSizeHint().width() <= 260, qPrintable(QString::number(dp.minimumSizeHint().width())));
        bool qisqardi = false;
        for (QPushButton* b : dp.findChildren<QPushButton*>(QStringLiteral("DictChip"))) {
            QVERIFY2(ichida(b), qPrintable(b->text()));
            if (b->toolTip().contains(uzun)) {
                QVERIFY(b->text().endsWith(QChar(0x2026)));
                QVERIFY(b->accessibleName().contains(uzun));
                qisqardi = true;
            }
        }
        QVERIFY(qisqardi);

        SiteEditBar bar;
        bar.setFont(f);
        bar.resize(220, 400);
        bar.show();
        QApplication::processEvents();
        QPushButton* yashir = nullptr;
        for (QPushButton* b : bar.findChildren<QPushButton*>()) {
            if (b->toolTip().contains(QStringLiteral("faqat siz uchun yashirish"))) {
                yashir = b;
            }
        }
        QVERIFY(yashir);
        const auto tugmalar = yashir->parentWidget()->findChildren<QPushButton*>();
        QVERIFY(tugmalar.size() >= 6);
        for (QPushButton* b : tugmalar) {
            if (b->isVisible()) {
                QVERIFY2(ichida(b), qPrintable(b->text()));
            }
        }
        // Dastur matnni o'zi almashtirsa, eski to'liq matn qaytib kelmaydi.
        QPushButton* oxirgi = tugmalar.last();
        oxirgi->setText(QStringLiteral("Yangi"));
        QApplication::processEvents();
        bar.resize(221, 400);
        QApplication::processEvents();
        QCOMPARE(oxirgi->text(), QStringLiteral("Yangi"));
    }

    // C13: ikki oynadagi sozlamalar bir-biriga mos turadi; tayyor bo'lmagan til tanlab bo'lmaydi.
    void c13_sozlamalarIkkiOynada()
    {
        Settings& st = Settings::instance();
        const QString eskiEngine = st.searchEngine().key;
        const QString eskiStart = st.startup();
        const bool eskiMotion = st.reduceMotion();
        const double eskiZoom = st.defaultZoom();
        const QString eskiTheme = st.theme();
        SettingsPage a(false);
        SettingsPage b(false);
        a.resize(900, 700);
        b.resize(900, 700);
        auto combo = [](SettingsPage& p, const char* name) { return p.findChild<QComboBox*>(QString::fromLatin1(name)); };

        // Qidiruv tizimi: birinchi oynada o'zgaradi — ikkinchisida ham.
        QComboBox* engA = nullptr;
        QComboBox* engB = nullptr;
        for (QComboBox* c : a.findChildren<QComboBox*>()) {
            if (c->findData(QStringLiteral("duckduckgo")) >= 0) {
                engA = c;
            }
        }
        for (QComboBox* c : b.findChildren<QComboBox*>()) {
            if (c->findData(QStringLiteral("duckduckgo")) >= 0) {
                engB = c;
            }
        }
        QVERIFY(engA && engB);
        const QString yangi = eskiEngine == QLatin1String("bing") ? QStringLiteral("duckduckgo") : QStringLiteral("bing");
        engA->setCurrentIndex(engA->findData(yangi));
        QCOMPARE(st.searchEngine().key, yangi);
        QCOMPARE(engB->currentData().toString(), yangi);

        // Ishga tushish rejimi, harakat va masshtab.
        auto* startA = a.findChild<SegmentedControl*>(QStringLiteral("StartupMode"));
        auto* startB = b.findChild<SegmentedControl*>(QStringLiteral("StartupMode"));
        QVERIFY(startA && startB);
        const QString keyingi = eskiStart == QLatin1String("restore") ? QStringLiteral("newtab") : QStringLiteral("restore");
        startA->setCurrent(keyingi);
        emit startA->currentChanged(keyingi);
        QCOMPARE(startB->current(), keyingi);
        auto* motionB = b.findChild<QCheckBox*>(QStringLiteral("ReduceMotion"));
        QVERIFY(motionB);
        a.findChild<QCheckBox*>(QStringLiteral("ReduceMotion"))->setChecked(!eskiMotion);
        QCOMPARE(motionB->isChecked(), !eskiMotion);
        st.setDefaultZoom(1.25);   // tashqaridan o'zgarishi ham ko'rinadi
        QCOMPARE(combo(a, "DefaultZoom")->currentData().toDouble(), 1.25);
        QCOMPARE(combo(b, "DefaultZoom")->currentData().toDouble(), 1.25);
        auto* themeB = b.findChild<SegmentedControl*>(QStringLiteral("ThemeMode"));
        st.setTheme(eskiTheme == QLatin1String("light") ? QStringLiteral("dark") : QStringLiteral("light"));
        QCOMPARE(themeB->current(), st.theme());

        // Til: o'zbekcha tanlangan, boshqalari ko'rinadi, lekin o'chiq.
        QComboBox* lang = combo(a, "UiLanguage");
        QVERIFY(lang);
        QCOMPARE(lang->currentData().toString(), QStringLiteral("uz"));
        auto* m = qobject_cast<QStandardItemModel*>(lang->model());
        QVERIFY(m);
        QCOMPARE(lang->count(), 3);
        QVERIFY(!(m->item(1)->flags() & Qt::ItemIsEnabled));
        QVERIFY(!(m->item(2)->flags() & Qt::ItemIsEnabled));
        QVERIFY(m->item(1)->text().contains(QStringLiteral("tez orada")));

        st.setSearchEngine(eskiEngine);
        st.setStartup(eskiStart);
        st.setReduceMotion(eskiMotion);
        st.setDefaultZoom(eskiZoom);
        st.setTheme(eskiTheme);
        QCOMPARE(engA->currentData().toString(), eskiEngine);
    }

    // B06: eski (4-versiya) baza 5-ga o'tadi; tutuq belgilari va kirill registridan
    // mustaqil topiladi, ko'rinadigan sarlavha va URL o'zgarmaydi.
    void b06_tutuqVaKirillQidiruv()
    {
        Storage& s = Storage::instance();
        const QString asl = s.path();
        QTemporaryDir dir;
        const QString fayl = dir.filePath(QStringLiteral("eski.sqlite"));
        {
            QSqlDatabase d = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("b06-eski"));
            d.setDatabaseName(fayl);
            QVERIFY(d.open());
            QSqlQuery q(d);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE visits (id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                          " url TEXT NOT NULL, title TEXT NOT NULL DEFAULT '', visited_at INTEGER NOT NULL)")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE bookmarks (id INTEGER PRIMARY KEY AUTOINCREMENT, title TEXT NOT NULL,"
                                          " url TEXT NOT NULL, folder TEXT NOT NULL DEFAULT '', created_at INTEGER NOT NULL)")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE quick_links (pos INTEGER PRIMARY KEY, title TEXT NOT NULL, url TEXT NOT NULL)")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE live_items (id INTEGER PRIMARY KEY AUTOINCREMENT, title TEXT NOT NULL,"
                                          " url TEXT NOT NULL, selector TEXT NOT NULL)")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE site_styles (domain TEXT PRIMARY KEY, rules TEXT NOT NULL,"
                                          " updated_at INTEGER NOT NULL DEFAULT 0)")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE site_templates (id INTEGER PRIMARY KEY AUTOINCREMENT, kind TEXT NOT NULL,"
                                          " text TEXT NOT NULL, created_at INTEGER NOT NULL DEFAULT 0)")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE dictionary (id INTEGER PRIMARY KEY AUTOINCREMENT, word TEXT NOT NULL,"
                                          " word_key TEXT NOT NULL UNIQUE)")));
            q.prepare(QStringLiteral("INSERT INTO visits(url,title,visited_at) VALUES(?,?,1000)"));
            q.addBindValue(QStringLiteral("https://kitob.example/Oqish/Bob1"));
            q.addBindValue(QString::fromUtf8("O\u2018qish kitobi"));
            QVERIFY(q.exec());
            QVERIFY(q.exec(QStringLiteral("PRAGMA user_version = 4")));
            d.close();
        }
        QSqlDatabase::removeDatabase(QStringLiteral("b06-eski"));
        QVERIFY(s.open(fayl));
        QCOMPARE(s.schemaVersion(), 5);
        for (const QString& soz : {QString::fromUtf8("O\u2018qish"), QString::fromUtf8("O\u02BBqish"),
                                   QStringLiteral("O'qish"), QStringLiteral("oqish")}) {
            const auto r = s.suggestions(soz);
            QVERIFY2(r.size() == 1, qPrintable(soz));
            QCOMPARE(r.first().title, QString::fromUtf8("O\u2018qish kitobi"));   // asl ko'rinish saqlangan
            QCOMPARE(r.first().url, QStringLiteral("https://kitob.example/Oqish/Bob1"));
        }
        // Yangi yozuv: kirill registri.
        QVERIFY(s.addVisit(QStringLiteral("https://kutubxona.example/"), QString::fromUtf8("\u041A\u0438\u0442\u043E\u0431 \u0434\u0443\u043D\u0451\u0441\u0438")) > 0);
        QCOMPARE(s.suggestions(QString::fromUtf8("\u043A\u0438\u0442\u043E\u0431")).size(), 1);
        QCOMPARE(s.suggestions(QString::fromUtf8("\u041A\u0418\u0422\u041E\u0411")).size(), 1);
        QCOMPARE(s.visits(QString::fromUtf8("\u043A\u0438\u0442\u043E\u0431")).size(), 1);
        // Xatcho'p filtri ham.
        QVERIFY(s.addBookmark(QString::fromUtf8("Ma\u02BClumotlar"), QStringLiteral("https://m.example/"), QString()) > 0);
        QCOMPARE(s.bookmarks(QStringLiteral("ma'lumot")).size(), 1);
        QVERIFY(s.open(asl));
    }

    // B08: tarix paneli 500 tadan ko'rsatadi; «Yana ko'rsatish» qolganini takrorsiz qo'shadi.
    void b08_tarixYanaKorsatish()
    {
        Storage& s = Storage::instance();
        const QString asl = s.path();
        QTemporaryDir dir;
        QVERIFY(s.open(dir.filePath(QStringLiteral("tarix.sqlite"))));
        for (int i = 0; i < 1005; ++i) {
            QVERIFY(s.addVisit(QStringLiteral("https://t.example/%1").arg(i), QStringLiteral("T%1").arg(i)) > 0);
        }
        HistoryPage page(false);
        page.show();
        page.reload();
        auto* tree = page.findChild<QTreeWidget*>();
        auto* more = page.findChild<QPushButton*>(QStringLiteral("HistoryMore"));
        QVERIFY(tree && more);
        auto urls = [&] {
            QStringList out;
            for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                const QString u = tree->topLevelItem(i)->data(0, Qt::UserRole + 1).toString();
                if (!u.isEmpty()) {
                    out << u;
                }
            }
            return out;
        };
        QCOMPARE(urls().size(), HistoryPage::kPageSize);
        QVERIFY(more->isVisible());
        more->click();
        more->click();
        const QStringList hammasi = urls();
        QCOMPARE(hammasi.size(), 1005);
        QCOMPARE(QSet<QString>(hammasi.begin(), hammasi.end()).size(), 1005);
        QVERIFY(hammasi.contains(QStringLiteral("https://t.example/0")));
        QVERIFY(!more->isVisible());
        QVERIFY(s.open(asl));
    }

    // B09/J03: yo'q yozuvni o'chirish/tahrirlash muvaffaqiyat deb hisoblanmaydi.
    void j03_yoqYozuvMuvaffaqiyatEmas()
    {
        Storage& s = Storage::instance();
        QSignalSpy spy(&s, &Storage::bookmarksChanged);
        QVERIFY(!s.removeBookmark(987654321));
        Bookmark b;
        b.id = 987654321;
        b.title = QStringLiteral("Yo'q");
        b.url = QStringLiteral("https://yoq.example/");
        QVERIFY(!s.updateBookmark(b));
        QCOMPARE(spy.count(), 0);
        const qint64 id = s.addBookmark(QStringLiteral("Bor"), QStringLiteral("https://bor.example/"));
        QVERIFY2(id > 0, qPrintable(s.lastError() + QStringLiteral(" open=%1").arg(s.isOpen())));
        QVERIFY(s.removeBookmark(id));
        const int oldin = s.visitCount();
        QVERIFY(s.addVisit(QStringLiteral("https://tozalash.example/"), QStringLiteral("T")) > 0);
        QCOMPARE(s.clearVisits(), oldin + 1);
        QCOMPARE(s.visitCount(), 0);
    }

    // G03: saqlash xato bo'lsa qoidalar o'zgarmaydi va signal chiqmaydi.
    void g03_saytQoidasiSaqlanmasa()
    {
        SiteStyleStore& st = SiteStyleStore::instance();
        SiteRule r;
        r.action = QStringLiteral("hide");
        r.selector = QStringLiteral("#reklama");
        QVERIFY(st.setRules(QStringLiteral("g03.example"), {r}));
        QSignalSpy spy(&st, &SiteStyleStore::changed);
        st.setFailWritesForTest(true);
        SiteRule r2 = r;
        r2.selector = QStringLiteral("#boshqa");
        QVERIFY(!st.setRules(QStringLiteral("g03.example"), {r, r2}));
        st.setFailWritesForTest(false);
        QVERIFY(!st.lastError().isEmpty());
        QCOMPARE(spy.count(), 0);
        QCOMPARE(st.rules(QStringLiteral("g03.example")).size(), 1);
        QVERIFY(st.clearDomain(QStringLiteral("g03.example")));
        QVERIFY(st.rules(QStringLiteral("g03.example")).isEmpty());
    }

    // G04: import natijasi aniq sonlar bilan; xatoda hech narsa qo'shilmaydi.
    void g04_importNatijasi()
    {
        SiteStyleStore& st = SiteStyleStore::instance();
        SiteRule a;
        a.action = QStringLiteral("hide");
        a.selector = QStringLiteral("#a");
        SiteRule b = a;
        b.selector = QStringLiteral("#b");
        QVERIFY(st.setRules(QStringLiteral("g04.example"), {a}));
        SiteImport imp;
        imp.sites.push_back({QStringLiteral("g04.example"), {a, b}});
        st.setFailWritesForTest(true);
        SiteImportResult bad = st.applyImport(imp);
        st.setFailWritesForTest(false);
        QVERIFY(!bad.ok);
        QCOMPARE(st.rules(QStringLiteral("g04.example")).size(), 1);
        SiteImportResult res = st.applyImport(imp);
        QVERIFY(res.ok);
        QCOMPARE(res.added, 1);
        QCOMPARE(res.duplicate, 1);
        QCOMPARE(st.rules(QStringLiteral("g04.example")).size(), 2);
        QVERIFY(st.clearDomain(QStringLiteral("g04.example")));
    }

    // F01/F02/F03: xotira — tozalash bitta tranzaksiyada, avlod oshadi, eskirgan sahifa ko'rinmaydi.
    void f01_f03_xotira()
    {
        MemoryStore& m = MemoryStore::instance();
        if (!m.isOpen()) {
            QVERIFY(m.open());
        }
        Settings::instance().setMemoryEnabled(true);
        Settings::instance().setMemoryDays(30);
        m.allowSite(QStringLiteral("xotira.example"));
        const QString url = QStringLiteral("https://xotira.example/maqola");
        QVERIFY(m.indexPage(url, QStringLiteral("Maqola"), MemoryKind::Sahifa, {{QStringLiteral("qovunlar haqida maqola"), -1}}) > 0);
        QVERIFY(!m.search(QStringLiteral("qovunlar")).isEmpty());

        // F01: tozalashdan oldin boshlangan saqlash keyin yozmaydi.
        const quint64 gen = m.generation();
        QVERIFY(MemoryCapture::stillValid(gen, false, url));
        m.bumpGeneration();
        QVERIFY(!MemoryCapture::stillValid(gen, false, url));
        QVERIFY(MemoryCapture::stillValid(m.generation(), false, url));

        // F03: muddati o'tgan sahifa yangi sahifa saqlanmasa ham qidiruvda chiqmaydi.
        {
            QSqlQuery q(QSqlDatabase::database(QStringLiteral("robin-memory")));
            q.prepare(QStringLiteral("UPDATE pages SET saved_at = ? WHERE url = ?"));
            q.addBindValue(QDateTime::currentDateTime().addDays(-40).toSecsSinceEpoch());
            q.addBindValue(url);
            QVERIFY(q.exec());
        }
        QVERIFY(m.search(QStringLiteral("qovunlar")).isEmpty());
        bool topildi = false;
        for (const auto& p : m.pages()) {
            topildi = topildi || p.url == url;
        }
        QVERIFY(!topildi);

        // F02: hammasi bir yo'la o'chadi, guruhlar ham.
        QVERIFY(m.saveGroup(QStringLiteral("Guruh"), {{QStringLiteral("https://xotira.example/"), QStringLiteral("T")}}) > 0);
        QVERIFY(m.hasAnyData());
        const quint64 g2 = m.generation();
        QVERIFY(m.clearAll());
        QVERIFY(m.generation() > g2);
        QVERIFY(!m.hasAnyData());
        QVERIFY(m.groups().isEmpty());
        QCOMPARE(m.pageCount(), 0);
        Settings::instance().setMemoryDays(90);
    }
    // E01: «0.125 → 0.050» kasr sifatida o'qiladi; noaniq «1,299» kasr belgisi tanlanmaguncha xabar bermaydi.
    void e01_jonliSonKasr()
    {
        LiveItem it;
        it.kind = LiveKind::Son;
        it.selector = QStringLiteral("{\"path\":\"#narx\"}");
        it.thresholdOn = true;
        it.threshold = 0.1;
        it.thresholdBelow = true;
        it.value = QStringLiteral("0.125 kg");
        LiveResult r;
        r.ok = true;
        r.value = QStringLiteral("0.050 kg");
        QVERIFY(!LiveChecker::apply(it, r, QDateTime::currentDateTime()).isEmpty());

        LiveItem n = it;
        n.threshold = 1000;
        n.value = QStringLiteral("1,500");
        r.value = QStringLiteral("1,299");
        QVERIFY(LiveChecker::apply(n, r, QDateTime::currentDateTime()).isEmpty());   // noaniq — xabar yo'q
        LiveItem p = it;
        p.threshold = 1000;
        p.value = QStringLiteral("5000");
        setLiveDecimalMark(p, live::DecimalMark::Comma);   // «1,299» = 1.299 < 1000 → xabar
        QCOMPARE(liveDecimalMark(p), live::DecimalMark::Comma);
        QVERIFY(!LiveChecker::apply(p, r, QDateTime::currentDateTime()).isEmpty());
    }

    // E04: tanlangan qiymat yonidagi yozuv va birlik ham tekshiriladi. Ustunlar joyi almashsa to'g'ri
    // qiymat topiladi; yozuv yo'qolsa yoki birlik o'zgarsa begona qiymat qabul qilinmaydi.
    void e04_jonliYozuvVaBirlik()
    {
        g_server->addFile(QStringLiteral("/e04.html"),
            "<!doctype html><meta charset=utf-8><title>Kurs</title><body>"
            "<p>Dollar kursi</p><p id=q><span id=a>12 650,50</span> so'm</p>"
            "<table id=t><tr><td>Oltin</td><td>950</td></tr><tr><td>Kumush</td><td>12</td></tr></table></body>");
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("e04.html")));
        QVERIFY(loaded(t, QStringLiteral("Kurs")));
        auto pick = [&](const QString& clickJs) -> LivePick {
            LivePicker picker(t);
            LivePick out;
            bool got = false;
            QObject::connect(&picker, &LivePicker::picked, &picker, [&](const LivePick& p) {
                out = p;
                got = true;
            });
            picker.start();
            QTest::qWait(300);
            js(t, clickJs);
            test::waitFor([&] { return got; }, 5000);
            return out;
        };
        auto extract = [&](const QString& sel) {
            return QJsonDocument::fromJson(js(t, livescript::extract(sel, false)).toString().toUtf8()).object();
        };
        const LivePick a = pick(QStringLiteral("document.getElementById('a').click(); true"));
        QCOMPARE(a.text, QStringLiteral("12 650,50"));
        QVERIFY2(a.selector.contains(QStringLiteral("\"unit\":\"|so'm\"")), qPrintable(a.selector));
        QCOMPARE(extract(a.selector).value(QStringLiteral("text")).toString(), QStringLiteral("12 650,50"));
        // Qiymat kech chiqadi (bo'sh) — «bo'sh», keyin qaytadi.
        js(t, QStringLiteral("document.getElementById('a').textContent=''; true"));
        QCOMPARE(extract(a.selector).value(QStringLiteral("why")).toString(), QStringLiteral("empty"));
        js(t, QStringLiteral("document.getElementById('a').textContent='12 700,00'; true"));
        QCOMPARE(extract(a.selector).value(QStringLiteral("text")).toString(), QStringLiteral("12 700,00"));
        // Birlik o'zgardi: so'm o'rniga dollar — qabul qilinmaydi.
        js(t, QStringLiteral("document.getElementById('q').lastChild.textContent=' $'; true"));
        QCOMPARE(extract(a.selector).value(QStringLiteral("why")).toString(), QStringLiteral("unit"));

        const LivePick g = pick(QStringLiteral("document.querySelector('#t tr td:nth-child(2)').click(); true"));
        QCOMPARE(g.text, QStringLiteral("950"));
        QVERIFY2(g.selector.contains(QStringLiteral("row:Oltin#1")), qPrintable(g.selector));
        // Qatorlar joyi almashdi — yozuv bo'yicha to'g'ri qiymat olinadi.
        js(t, QStringLiteral("var tb=document.querySelector('#t tbody'); tb.appendChild(tb.firstElementChild); true"));
        QCOMPARE(extract(g.selector).value(QStringLiteral("text")).toString(), QStringLiteral("950"));
        // Oltin qatori olib tashlandi: avvalgi joyda Kumush (12) turibdi, lekin u qabul qilinmaydi.
        js(t, QStringLiteral("var r=document.querySelector('#t tr:last-child'); r.parentNode.removeChild(r); true"));
        const QJsonObject moved = extract(g.selector);
        QVERIFY(!moved.value(QStringLiteral("ok")).toBool());
        QCOMPARE(moved.value(QStringLiteral("why")).toString(), QStringLiteral("moved"));
        g_server->removeFile(QStringLiteral("/e04.html"));
    }

    // F04: xotiradagi joyga qaytish faqat o'sha sahifa yuklanishiga tegishli. A tiklanayotganda B
    // ochilsa, B o'zi siljimaydi va keyin oddiy ochilgan A ham siljimaydi; oddiy tiklash ishlaydi.
    void f04_tiklashFaqatOshaYuklash()
    {
        BrowserWindow w(false);
        w.resize(1000, 700);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        MemoryTarget tg;
        tg.url = page(QStringLiteral("memory_article.html")).toString();
        tg.anchor = QStringLiteral("kontrast eng muhim qoida: matn va fon orasidagi farq");
        QSignalSpy restored(&w, &BrowserWindow::memoryRestored);
        QCOMPARE(w.openMemoryTarget(tg, false), t);
        t->load(page(QStringLiteral("nav_b.html")));   // tiklash yuklanishi to'xtatilib, boshqa sahifa
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));
        QTest::qWait(800);
        QCOMPARE(restored.count(), 0);
        t->load(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QTest::qWait(800);
        QCOMPARE(restored.count(), 0);
        QCOMPARE(js(t, QStringLiteral("window.scrollY")).toInt(), 0);
        // Oddiy tiklash: yangi varaqda ochiladi va joyiga boradi.
        BrowserTab* n = w.openMemoryTarget(tg, true);
        QVERIFY(n && n != t);
        QVERIFY(test::waitFor([&] { return restored.count() == 1; }, 10000));
        QCOMPARE(restored.at(0).at(1).toBool(), true);
        QVERIFY(js(n, QStringLiteral("window.scrollY")).toInt() > 300);
    }

    // E03: saqlash xato bo'lsa tahrir oynasi yopilmaydi va soxta «saqlandi» chiqmaydi.
    void e03_jonliTahrirSaqlanmasa()
    {
        LiveStore& ls = LiveStore::instance();
        LiveItem it;
        it.title = QStringLiteral("Narx");
        it.url = QStringLiteral("https://narx.example/");
        it.selector = QStringLiteral("{\"path\":\"#narx\"}");
        it.kind = LiveKind::Son;
        it.value = QStringLiteral("1,299");
        const qint64 id = ls.add(it);
        QVERIFY(id > 0);
        auto* dlg = new LiveDialog(*ls.item(id));
        QPointer<LiveDialog> guard(dlg);
        QStringList xatolar;
        notice::setHook([&](const QString& what, const QString&) { xatolar << what; });
        QSignalSpy saved(dlg, &LiveDialog::saved);
        dlg->show();
        // Noaniq son: ogohlantirish ko'rinadi; vergulni tanlasak son o'qiladi.
        auto* hint = dlg->findChild<QLabel*>(QStringLiteral("LiveDecimalHint"));
        QVERIFY(hint && hint->text().contains(QStringLiteral("1,299")));
        dlg->decimalMark()->setCurrentIndex(dlg->decimalMark()->findData(int(live::DecimalMark::Point)));
        QVERIFY(hint->text().contains(QStringLiteral("1299")));
        ls.setFailWritesForTest(true);
        dlg->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        ls.setFailWritesForTest(false);
        QCOMPARE(xatolar.size(), 1);
        QCOMPARE(saved.count(), 0);
        QVERIFY(guard && guard->isVisible());
        dlg->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        QCOMPARE(saved.count(), 1);
        QCOMPARE(liveDecimalMark(*ls.item(id)), live::DecimalMark::Point);
        notice::setHook({});
        QVERIFY(ls.remove(id));
    }

    // F06: katta xotira arxivida qidiruv fonda ketadi va panelda faqat eng so'nggi so'rov javobi chiziladi.
    void f06_xotiraQidiruviFonda()
    {
        Settings::instance().setMemoryEnabled(true);
        MemoryStore& ms = MemoryStore::instance();
        if (!ms.isOpen()) {
            QVERIFY(ms.open());
        }
        QVERIFY(ms.clearAll());
        ms.allowSite(QStringLiteral("arxiv.test"));
        const QStringList words = {QStringLiteral("olma"), QStringLiteral("anor"), QStringLiteral("behi"),
                                   QStringLiteral("uzum"), QStringLiteral("shaftoli")};
        for (int i = 0; i < 1500; ++i) {
            QList<MemoryChunk> ch;
            for (int k = 0; k < 4; ++k) {
                MemoryChunk c;
                c.body = QStringLiteral("Sahifa %1 bo'lak %2 matni: %3 haqida uzun yozuv, bog' va hosil to'g'risida.")
                             .arg(i).arg(k).arg(words.at((i + k) % words.size()));
                ch << c;
            }
            QVERIFY(ms.indexPage(QStringLiteral("https://arxiv.test/p%1").arg(i), QStringLiteral("Sahifa %1").arg(i),
                                 MemoryKind::Sahifa, ch) > 0);
        }
        // Fon qidiruvi oddiy qidiruv bilan bir xil natija beradi.
        const QList<MemoryHit> sync = ms.search(QStringLiteral("shaftoli"), 40);
        QVERIFY(!sync.isEmpty());
        QList<MemoryHit> async;
        bool came = false;
        QObject ctx;
        ms.searchAsync(QStringLiteral("shaftoli"), 40, &ctx, [&](const QList<MemoryHit>& h) {
            async = h;
            came = true;
        });
        QVERIFY(!came);   // natija darhol emas — keyinroq, voqealar tsiklida keladi
        QVERIFY(test::waitFor([&] { return came; }, 5000));
        QCOMPARE(async.size(), sync.size());
        QCOMPARE(async.first().pageId, sync.first().pageId);
        // Kontekst o'chsa javob chaqirilmaydi.
        bool late = false;
        {
            QObject gone;
            ms.searchAsync(QStringLiteral("olma"), 40, &gone, [&](const QList<MemoryHit>&) { late = true; });
        }
        QTest::qWait(400);
        QVERIFY(!late);

        // Panel: ketma-ket yozilgan so'rovlardan faqat oxirgisining kartalari qoladi.
        MemoryPage panel(false);
        panel.reload();
        auto* search = panel.findChild<QLineEdit*>(QStringLiteral("MemorySearch"));
        QVERIFY(search);
        search->setText(QStringLiteral("olma"));
        panel.reload();
        search->setText(QStringLiteral("anor"));
        panel.reload();
        search->setText(QStringLiteral("bunday so'z yo'q"));
        panel.reload();
        QVERIFY(test::waitFor([&] { return panel.resultCount() == 0; }, 5000));
        QTest::qWait(500);   // eski so'rovlar javobi kelib qolsa ham chizilmaydi
        QCOMPARE(panel.resultCount(), 0);
        search->setText(QStringLiteral("behi"));
        panel.reload();
        QVERIFY(test::waitFor([&] { return panel.resultCount() > 0; }, 5000));
        QCOMPARE(panel.resultCount(), ms.search(QStringLiteral("behi"), 40).size());
        QVERIFY(ms.clearAll());
        ms.removeSite(QStringLiteral("arxiv.test"));
    }


    // G01: har sayt qoidasi uchun mahalliy nusxa — yashirilishi kerak bo'lganlar yashirinadi,
    // qolishi kerak bo'lganlar ko'rinib turadi, o'chirilganda sahifa asliga qaytadi.
    void g01_focusQoidalariNusxalarda()
    {
        FocusController* fc = ProfileManager::instance().focus(false);
        struct Case {
            QString site, host, file;
        };
        const QList<Case> cases = {
            {QStringLiteral("youtube"), QStringLiteral("www.youtube.com"), QStringLiteral("focus_youtube_watch.html")},
            {QStringLiteral("x"), QStringLiteral("x.com"), QStringLiteral("focus_x.html")},
            {QStringLiteral("reddit"), QStringLiteral("www.reddit.com"), QStringLiteral("focus_reddit.html")},
            {QStringLiteral("linkedin"), QStringLiteral("www.linkedin.com"), QStringLiteral("focus_linkedin.html")},
            {QStringLiteral("instagram"), QStringLiteral("www.instagram.com"), QStringLiteral("focus_instagram.html")},
        };
        const QString expected = QStringLiteral(
            "(function(){var has=CSS.supports('selector(:has(a))');var r={};"
            "document.querySelectorAll('[data-expect^=\"hide:\"]').forEach(function(e){"
            "if(e.hasAttribute('data-has')&&!has)return;var k=e.getAttribute('data-expect').slice(5);"
            "r[k]=(r[k]||0)+1;});return JSON.stringify(r);})()");
        const QString wrongOn = QStringLiteral(
            "(function(){var has=CSS.supports('selector(:has(a))');var bad=[];"
            "document.querySelectorAll('[data-expect]').forEach(function(e){var x=e.getAttribute('data-expect');"
            "var vis=e.getClientRects().length>0;if(x==='keep'&&!vis)bad.push('qolishi kerak: '+e.textContent.trim());"
            "if(x.indexOf('hide:')===0&&!(e.hasAttribute('data-has')&&!has)&&vis)bad.push('yashirilmadi: '+e.textContent.trim());"
            "});return bad.join(' | ');})()");
        const QString wrongOff = QStringLiteral(
            "(function(){var bad=[];document.querySelectorAll('[data-expect]').forEach(function(e){"
            "if(e.getClientRects().length===0)bad.push(e.textContent.trim());});return bad.join(' | ');})()");
        for (const Case& c : cases) {
            fc->resetAll();
            const FocusSite* site = nullptr;
            for (const FocusSite& s : fc->sites()) {
                if (s.id == c.site) {
                    site = &s;
                }
            }
            QVERIFY2(site, qPrintable(c.site));
            for (const FocusOption& o : site->options) {
                if (o.available) {
                    fc->setOption(c.site, o.key, true);
                }
            }
            BrowserWindow w(false);
            w.show();
            BrowserTab* t = w.addTab(page(c.file, c.host));
            QVERIFY2(test::waitFor([&] { return !t->isLoading() && t->view()->page()->title().startsWith(QStringLiteral("Focus sinovi")); }),
                     qPrintable(c.file));
            QVERIFY2(js(t, wrongOff).toString().isEmpty(), qPrintable(c.file));   // hali hammasi ko'rinadi

            // Sanash har variant bo'yicha kutilgan elementlar soniga teng.
            QHash<QString, int> got;
            bool ready = false;
            fc->countBlocks(t->page(), c.site, [&](const QHash<QString, int>& r) {
                got = r;
                ready = true;
            });
            QVERIFY(test::waitFor([&] { return ready; }, 5000));
            const QJsonObject exp = QJsonDocument::fromJson(js(t, expected).toString().toUtf8()).object();
            for (const FocusOption& o : site->options) {
                if (!o.available) {
                    continue;
                }
                QVERIFY2(exp.value(o.key).toInt() > 0, qPrintable(c.site + QLatin1Char('/') + o.key + QStringLiteral(": nusxada blok yo'q")));
                QVERIFY2(got.value(o.key) == exp.value(o.key).toInt(),
                         qPrintable(QStringLiteral("%1/%2: sanaldi %3, kutildi %4").arg(c.site, o.key)
                                        .arg(got.value(o.key)).arg(exp.value(o.key).toInt())));
            }

            w.toggleFocusMode();
            QVERIFY(fc->isEnabled(t->url()));
            QVERIFY2(test::waitFor([&] { return js(t, wrongOn).toString().isEmpty(); }, 5000),
                     qPrintable(c.file + QStringLiteral(": ") + js(t, wrongOn).toString()));
            w.toggleFocusMode();
            QVERIFY2(test::waitFor([&] { return js(t, wrongOff).toString().isEmpty(); }, 5000),
                     qPrintable(c.file + QStringLiteral(" o'chirilgandan keyin: ") + js(t, wrongOff).toString()));
            QCOMPARE(t->nav()->entries().size(), 1);   // sahifa qayta yuklanmagan
        }
        fc->resetAll();
    }

    // G01: qoidasi bor saytda mos blok topilmasa, oynacha buni tushunarli aytadi.
    void g01_mosBlokYoqHolati()
    {
        FocusController* fc = ProfileManager::instance().focus(false);
        fc->resetAll();
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("focus_empty.html"), QStringLiteral("www.reddit.com")));
        QVERIFY(loaded(t, QStringLiteral("Focus sinovi: bo'sh")));
        fc->setEnabled(t->url(), true);
        FocusPopup* p = w.showFocusPopup();
        QVERIFY(p);
        auto* holat = p->findChild<QLabel*>(QStringLiteral("FocusStatus"));
        QVERIFY(holat);
        QVERIFY(test::waitFor([&] { return holat->text().contains(QStringLiteral("mos blok topilmadi")); }, 5000));
        QVERIFY(holat->text().contains(QStringLiteral("tuzilishini o'zgartirgan")));
        p->close();
        fc->resetAll();
    }

    // G02: sayt <head> ni almashtirsa, Focus uslubi yangi head'ga qaytadi va keyin ham kuzatiladi; bitta nusxa.
    void g02_headAlmashsaUslubQaytadi()
    {
        FocusController* fc = ProfileManager::instance().focus(false);
        fc->resetAll();
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("focus_reddit.html"), QStringLiteral("www.reddit.com")));
        QVERIFY(loaded(t, QStringLiteral("Focus sinovi: Reddit")));
        w.toggleFocusMode();
        const QString count = QStringLiteral("document.querySelectorAll('#robin-focus-style').length");
        const QString inHead = QStringLiteral("!!(document.head && document.head.querySelector('#robin-focus-style'))");
        const QString hidden = QStringLiteral(
            "document.getElementById('right-sidebar-container').getClientRects().length===0");
        QVERIFY(test::waitFor([&] { return js(t, hidden).toBool(); }, 5000));
        // 1) head butunlay almashtiriladi — uslub yangi head'ga qaytadi.
        js(t, QStringLiteral("var h=document.createElement('head');h.innerHTML='<title>Yangi head</title>';"
                             "document.documentElement.replaceChild(h, document.head);true"));
        QVERIFY(test::waitFor([&] { return js(t, inHead).toBool(); }, 3000));
        QCOMPARE(js(t, count).toInt(), 1);
        // 2) yangi head ichidan uslub olib tashlanadi — kuzatuv yangi head'da ishlaydi, uslub yana qaytadi.
        js(t, QStringLiteral("document.getElementById('robin-focus-style').remove();true"));
        QVERIFY(test::waitFor([&] { return js(t, inHead).toBool(); }, 3000));
        QCOMPARE(js(t, count).toInt(), 1);
        QVERIFY(js(t, hidden).toBool());
        // 3) o'chirilganda kuzatuv uziladi: uslub qaytib kelmaydi.
        w.toggleFocusMode();
        QVERIFY(test::waitFor([&] { return js(t, count).toInt() == 0; }, 3000));
        js(t, QStringLiteral("document.head.appendChild(document.createElement('meta'));true"));
        QTest::qWait(300);
        QCOMPARE(js(t, count).toInt(), 0);
        QVERIFY(!js(t, hidden).toBool());
        fc->resetAll();
    }


    // G05: o'xshash bloklar soni ko'rsatiladi; sayt bloklar tartibini qayta chizsa ham qoida o'sha blokda qoladi;
    // tanlangan blok yo'qolsa qayta tanlash taklif qilinadi; «Asliga qaytarish» hammasini qaytaradi.
    void g05_saytMuharririOxshashBloklar()
    {
        SiteStyleStore::instance().clearAll();
        const QByteArray html =
            "<!doctype html><meta charset=utf-8><title>G05 sinovi</title><body>"
            "<div id=wrap><div class=card>Ob-havo bloki</div><div class=card>Valyuta bloki</div>"
            "<div class=card>Valyuta bloki</div><div class=card>Yangiliklar bloki</div></div>"
            "<script>window.reorder=function(){var w=document.getElementById('wrap');"
            "w.innerHTML='<div class=card>Yangiliklar bloki</div><div class=card>Valyuta bloki</div>"
            "<div class=card>Valyuta bloki</div><div class=card>Ob-havo bloki</div>';}</script>";
        g_server->addFile(QStringLiteral("/g05.html"), html);
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("g05.html"), QStringLiteral("g05.test")));
        QVERIFY(loaded(t, QStringLiteral("G05 sinovi")));
        w.startSiteEdit();
        SiteEditor* ed = w.siteEditor();
        QVERIFY(ed);
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("!!document.querySelector('[data-robin-ss-ui]')")).toBool(); }));
        auto click = [&](int i) {
            js(t, QStringLiteral("document.querySelectorAll('#wrap .card')[%1].click()").arg(i));
        };
        auto shown = [&](const QString& text) {
            return js(t, QStringLiteral("(function(){var r=[];document.querySelectorAll('#wrap .card').forEach(function(e){"
                                        "if(e.textContent==='%1'&&e.getClientRects().length>0)r.push(1);});return r.length;})()")
                             .arg(text))
                .toInt();
        };
        auto* selText = w.siteEditBar()->findChild<QLabel*>(QStringLiteral("EditSelection"));
        QVERIFY(selText);

        // Yagona blok: o'xshashi yo'q. Takrorlanuvchi blok: «yana 1 ta» deyiladi.
        click(0);
        QVERIFY(test::waitFor([&] { return ed->selectionLabel().contains(QStringLiteral("Ob-havo")); }));
        QCOMPARE(ed->selectionSimilar(), 0);
        click(1);
        QVERIFY(test::waitFor([&] { return ed->selectionLabel().contains(QStringLiteral("Valyuta")); }));
        QCOMPARE(ed->selectionSimilar(), 1);
        QVERIFY(test::waitFor([&] { return selText->text().contains(QStringLiteral("yana 1 ta")); }));

        // «Ob-havo» yashiriladi va saqlanadi.
        click(0);
        QVERIFY(test::waitFor([&] { return ed->selectionLabel().contains(QStringLiteral("Ob-havo")); }));
        ed->hideSelected();
        QVERIFY(test::waitFor([&] { return shown(QStringLiteral("Ob-havo bloki")) == 0; }));
        ed->save();
        QVERIFY(!ed->dirty());

        // Sayt bloklarni yangi tartibda qayta chizadi: yashirilgani o'sha «Ob-havo» bo'lib qoladi,
        // uning eski o'rniga kelgan «Yangiliklar» ko'rinadi.
        click(1);
        QVERIFY(test::waitFor([&] { return ed->hasSelection(); }));
        js(t, QStringLiteral("reorder();true"));
        QVERIFY(test::waitFor([&] { return shown(QStringLiteral("Ob-havo bloki")) == 0
                                           && shown(QStringLiteral("Yangiliklar bloki")) == 1; }, 4000));
        QCOMPARE(shown(QStringLiteral("Valyuta bloki")), 2);
        // Tanlangan blok qayta chizish bilan yo'qoldi — tanlov tozalanadi va qayta tanlash so'raladi.
        QVERIFY(test::waitFor([&] { return !ed->hasSelection(); }, 3000));
        QVERIFY(w.siteEditBar()->statusText().contains(QStringLiteral("qaytadan")));

        // Qayta yuklanganda ham (yangi tartib serverdan keladi) qoida to'g'ri blokka tushadi.
        w.finishSiteEdit();
        QVERIFY(test::waitFor([&] { return !w.siteEditor(); }));
        QByteArray swapped = html;
        swapped.replace("<div class=card>Ob-havo bloki</div><div class=card>Valyuta bloki</div>"
                        "<div class=card>Valyuta bloki</div><div class=card>Yangiliklar bloki</div>",
                        "<div class=card>Yangiliklar bloki</div><div class=card>Valyuta bloki</div>"
                        "<div class=card>Valyuta bloki</div><div class=card>Ob-havo bloki</div>");
        QVERIFY(swapped != html);
        g_server->addFile(QStringLiteral("/g05.html"), swapped);
        // Eski sahifaga belgi qo'yiladi: qayta yuklash haqiqatan tugaganini shu belgi yo'qolganidan bilamiz
        // (aks holda reload hali boshlanmagan eski sahifada davom etib, keyin yangi sahifa ustidan yozilishi mumkin).
        js(t, QStringLiteral("window.__g05eski=1;true"));
        t->reload();
        QVERIFY(test::waitFor([&] { return !t->isLoading() && !js(t, QStringLiteral("!!window.__g05eski")).toBool(); }));
        QVERIFY(test::waitFor([&] { return shown(QStringLiteral("Ob-havo bloki")) == 0
                                           && shown(QStringLiteral("Yangiliklar bloki")) == 1; }, 4000));

        // «Asliga qaytarish»: hamma blok ko'rinadi.
        w.startSiteEdit();
        ed = w.siteEditor();
        QVERIFY(ed);
        ed->resetSite();
        QVERIFY(test::waitFor([&] { return shown(QStringLiteral("Ob-havo bloki")) == 1; }));
        ed->save();
        w.finishSiteEdit();
        QVERIFY(SiteStyleStore::instance().rules(QStringLiteral("g05.test")).isEmpty());
        g_server->removeFile(QStringLiteral("/g05.html"));
    }


    // H01: katta lug'at va uzun sahifa — oxiridagi so'z ham topiladi, iboralar sanaladi, juda uzun matn
    // to'liq tekshirilmaganda panel buni aytadi.
    void h01_lugatKattaVaUzunSahifa()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        QElapsedTimer add;
        add.start();
        for (int i = 0; i < 5000; ++i) {
            DictEntry e;
            e.word = QStringLiteral("soz%1x").arg(i);
            QString err;
            QVERIFY2(ds.save(e, &err) > 0, qPrintable(err));
        }
        for (const QString& p : {QStringLiteral("ko'z yumib"), QStringLiteral("qo'l keladi"), QStringLiteral("bosh qotirmoq")}) {
            DictEntry e;
            e.word = p;
            QVERIFY(ds.save(e) > 0);
        }
        DictEntry last;
        last.word = QStringLiteral("oxirgiso'z");
        QVERIFY(ds.save(last) > 0);
        qInfo("5004 ta so'z qo'shildi: %lld ms", static_cast<long long>(add.elapsed()));

        // ~900 000 belgilik matn: so'zlar boshida, o'rtasida va eng oxirida; turli apostroflar.
        QString text;
        text.reserve(dictscript::kPageTextLimit);
        text += QStringLiteral("soz1x soz2x Ko\u2018z yumib qaradi. ");
        const QString filler = QStringLiteral("oddiy matn bo'lagi uzun maqola davom etadi ");
        while (text.size() < 900000) {
            text += filler;
        }
        text += QStringLiteral(" soz4999x qo`l keladi OXIRGISO\u2019Z.");
        QVERIFY(!dictscript::isTruncated(text));
        QElapsedTimer t;
        t.start();
        const QList<DictMatch> m = ds.matchText(text, 600);
        const qint64 ms = t.elapsed();
        qInfo("moslik qidiruvi: %lld ms", static_cast<long long>(ms));
        QStringList found;
        for (const DictMatch& d : m) {
            found << d.entry.word;
        }
        for (const QString& w : {QStringLiteral("soz1x"), QStringLiteral("soz2x"), QStringLiteral("soz4999x"),
                                 QStringLiteral("ko'z yumib"), QStringLiteral("qo'l keladi"), QStringLiteral("oxirgiso'z")}) {
            QVERIFY2(found.contains(w), qPrintable(w + QStringLiteral(" topilmadi: ") + found.join(QLatin1Char(','))));
        }
        QVERIFY(!found.contains(QStringLiteral("bosh qotirmoq")));
        QCOMPARE(found.size(), 6);
        QVERIFY2(ms < 3000, "moslik qidiruvi juda sekin");

        // Chegaradan uzun matn: tekshirilmagan qism borligi aniqlanadi va panelda aytiladi.
        QString huge = text;
        while (huge.size() <= dictscript::kPageTextLimit) {
            huge += filler;
        }
        QVERIFY(dictscript::isTruncated(huge));
        DictionaryPage dp(false);
        dp.setPageMatches(ds.matchText(huge, 60), true, QString(), true);
        auto* pt = dp.findChild<QLabel*>(QStringLiteral("DictPageText"));
        QVERIFY(pt);
        QVERIFY(pt->text().contains(QStringLiteral("faqat boshidagi")));
        dp.setPageMatches(m, true);
        QVERIFY(!pt->text().contains(QStringLiteral("faqat boshidagi")));
        ds.clearAll();
    }


    // H02: takrorlashda javob saqlanmasa karta joyida qoladi, hisob oshmaydi; yakuniy son bazaga mos.
    void h02_takrorlashSaqlanmasa()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        QList<qint64> ids;
        for (const QString& w : {QStringLiteral("birinchi"), QStringLiteral("ikkinchi"), QStringLiteral("uchinchi")}) {
            DictEntry e;
            e.word = w;
            e.level = 0;
            ids << ds.save(e);
            QTest::qWait(1100);   // navbat updated_at bo'yicha — tartib aniq bo'lsin
        }
        DictReviewDialog d;
        d.show();
        QCOMPARE(d.total(), 3);
        auto* word = d.findChild<QLabel*>(QStringLiteral("ReviewWord"));
        auto* err = d.findChild<QLabel*>(QStringLiteral("ReviewError"));
        auto* skip = d.findChild<QPushButton*>(QStringLiteral("ReviewSkip"));
        QVERIFY(word && err && skip);
        QCOMPARE(word->text(), QStringLiteral("birinchi"));
        d.reveal();
        d.answer(true);
        QCOMPARE(d.position(), 1);
        QCOMPARE(word->text(), QStringLiteral("ikkinchi"));
        // Ikkinchi so'z boshqa joyda o'chirildi — daraja yozilmaydi.
        QVERIFY(ds.remove(ids.at(1)));
        d.reveal();
        d.answer(true);
        QCOMPARE(d.position(), 1);               // karta joyida
        QVERIFY(err->isVisible() && err->text().contains(QStringLiteral("saqlanmadi")));
        QVERIFY(skip->isVisible());
        d.answer(true);                          // qayta urinish — yana saqlanmaydi
        QCOMPARE(d.position(), 1);
        skip->click();
        QCOMPARE(d.position(), 2);
        QVERIFY(!err->isVisible() && !skip->isVisible());
        d.reveal();
        d.answer(true);
        auto* summary = d.findChild<QLabel*>(QStringLiteral("ReviewSummary"));
        QVERIFY(summary && summary->isVisible());
        // Bazada «o'rganyapman»ga o'tgan so'zlar soni = «esladingiz» soni.
        const int learned = ds.count(1);
        QCOMPARE(learned, 2);
        QVERIFY2(summary->text().contains(QStringLiteral("2 ta so'zdan 2 tasini")), qPrintable(summary->text()));
        QVERIFY(summary->text().contains(QStringLiteral("1 ta so'zning javobi saqlanmadi")));
        ds.clearAll();
    }

    // H03: lug'at CSV'si asl apostrofni, formula belgilarini va oddiy matnni aynan qaytaradi; eski fayllar ham o'qiladi.
    void h03_lugatCsvAslApostrof()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        const QStringList notes = {QStringLiteral("'+998 raqami"), QStringLiteral("'@book"), QStringLiteral("+998 90"),
                                   QStringLiteral("=SUM(A1)"), QStringLiteral("-15.4"), QStringLiteral("'oddiy, vergul"),
                                   QStringLiteral("ko'z, \"qo'shtirnoq\"\nikkinchi qator")};
        for (int i = 0; i < notes.size(); ++i) {
            DictEntry e;
            e.word = QStringLiteral("csvsoz%1").arg(i);
            e.note = notes.at(i);
            e.context = QStringLiteral("'") + notes.at(i);
            QVERIFY(ds.save(e) > 0);
        }
        QString err;
        const QByteArray csv = ds.exportCsv(&err);
        QVERIFY2(!csv.isEmpty(), qPrintable(err));
        QVERIFY(csv.contains("robin-format-2"));
        ds.clearAll();
        const DictImport imp = ds.parseCsv(csv);
        QVERIFY2(imp.errors.isEmpty(), qPrintable(imp.errors.join(QLatin1Char('\n'))));
        QCOMPARE(imp.entries.size(), notes.size());
        QCOMPARE(ds.applyImport(imp), notes.size());
        QCOMPARE(ds.count(), notes.size());   // hisobot = bazadagi yozuvlar soni (H04)
        for (int i = 0; i < notes.size(); ++i) {
            const auto e = ds.find(QStringLiteral("csvsoz%1").arg(i));
            QVERIFY(e.has_value());
            QCOMPARE(e->note, notes.at(i));
            // Misol (kontekst) bir qatorga yig'iladi — bu saqlashdagi odatiy qoida, CSV emas.
            QCOMPARE(e->context, QString(QStringLiteral("'") + notes.at(i)).replace(QLatin1Char('\n'), QLatin1Char(' ')));
        }
        // Eski (formatsiz) fayl: «'oddiy» o'zgarmaydi, «'+998» dan himoya olinadi.
        ds.clearAll();
        const QByteArray old = "\xEF\xBB\xBFsoz,izoh,daraja,kontekst,til,manba,qoshilgan\r\neski,'oddiy,yangi,'+998,,,\r\n";
        const DictImport oi = ds.parseCsv(old);
        QCOMPARE(oi.entries.size(), 1);
        QCOMPARE(oi.entries.at(0).note, QStringLiteral("'oddiy"));
        QCOMPARE(oi.entries.at(0).context, QStringLiteral("+998"));
        ds.clearAll();
    }

    // H04: zaxira fayli xavfsiz yoziladi — yozib bo'lmasa eski fayl o'zgarmaydi.
    void h04_zaxiraXavfsizYoziladi()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("robin-lugat.csv"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("ESKI ZAXIRA");
        }
        QString err;
        QVERIFY(saveFileAtomically(path, QByteArray("yangi mazmun"), &err));
        QFile r(path);
        QVERIFY(r.open(QIODevice::ReadOnly));
        QCOMPARE(r.readAll(), QByteArray("yangi mazmun"));
        r.close();
        // Mavjud bo'lmagan papka — xato va sabab.
        QVERIFY(!saveFileAtomically(dir.filePath(QStringLiteral("yoq/fayl.csv")), QByteArray("x"), &err));
        QVERIFY(!err.isEmpty());
        // Faqat o'qish uchun fayl (Windows CI'da tekshiriladi; root uchun Linux'da hamma narsa yoziladi).
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::ReadUser);
        if (!QFileInfo(path).isWritable()) {
            QVERIFY(!saveFileAtomically(path, QByteArray("buzilgan"), &err));
            QVERIFY(r.open(QIODevice::ReadOnly));
            QCOMPARE(r.readAll(), QByteArray("yangi mazmun"));
            r.close();
        }
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        // Bo'sh lug'at ham sarlavhali to'liq fayl beradi (bo'sh natija faqat xatoda).
        DictionaryStore::instance().clearAll();
        QVERIFY(!DictionaryStore::instance().exportCsv().isEmpty());
        QVERIFY(!SiteStyleStore::instance().exportPackage().isEmpty());
    }


    // I02: Robin Kids tarixi — saqlangan va ko'rinayotgan son aniq, tozalash tasdiqlanadi va natija aytiladi.
    void i02_kidsTarixiSoni()
    {
        KidsMode& km = KidsMode::instance();
        km.clearHistory();
        for (int i = 0; i < 35; ++i) {
            km.recordVisit(QUrl(QStringLiteral("https://kids%1.example/sahifa?q=%1#bolim").arg(i)), QString(300, QLatin1Char('a')));
        }
        QCOMPARE(km.history().size(), 35);
        QVERIFY(!km.history().first().url.hasFragment());       // keraksiz «#…» yozilmaydi
        QCOMPARE(km.history().first().title.size(), 200);
        KidsSettings set;
        auto* list = set.findChild<QListWidget*>(QStringLiteral("KidsHistory"));
        auto* count = set.findChild<QLabel*>(QStringLiteral("KidsHistoryCount"));
        auto* note = set.findChild<QLabel*>(QStringLiteral("KidsHistoryNote"));
        QVERIFY(list && count && note);
        QCOMPARE(list->count(), 30);
        QVERIFY2(count->text().contains(QStringLiteral("35 ta saqlangan")) && count->text().contains(QStringLiteral("30 tasi")),
                 qPrintable(count->text()));
        QPushButton* clear = nullptr;
        for (QPushButton* b : set.findChildren<QPushButton*>()) {
            if (b->text() == QStringLiteral("Ro'yxatni tozalash")) {
                clear = b;
            }
        }
        QVERIFY(clear);
        QString asked;
        BrowserWindow::setConfirmHook([&](const QString&, const QString& text) {
            asked = text;
            return false;                                       // ota-ona «Bekor qilish»ni bosdi
        });
        clear->click();
        QVERIFY(asked.contains(QStringLiteral("35 ta")));
        QCOMPARE(km.history().size(), 35);
        BrowserWindow::setConfirmHook([](const QString&, const QString&) { return true; });
        clear->click();
        BrowserWindow::setConfirmHook({});
        QCOMPARE(km.history().size(), 0);
        QVERIFY(note->text().contains(QStringLiteral("0")));
        QVERIFY(!note->isHidden());
        QCOMPARE(list->count(), 1);                              // «Hozircha bo'sh»
        km.recordVisit(QUrl(QStringLiteral("https://kids.example/")), QStringLiteral("Bitta"));
        QVERIFY(count->text().contains(QStringLiteral("1 ta")));
        km.clearHistory();
    }


    // H07: tanish tili ish boshlanmasdan aniqlanadi; javob asosiy oqimga keladi, oyna yopilsa — jim.
    void h07_tanishTiliOldindan()
    {
        bool got = false;
        QString used, error;
        QObject ctx;
        ocr::languages(&ctx, [&](const QString& u, const QString&, const QString& e) {
            got = true;
            used = u;
            error = e;
        });
        QVERIFY(test::waitFor([&] { return got; }, 10000));
#ifdef Q_OS_WIN
        // Windows CI: kamida bitta til (odatda English) yoki tushunarli «til topilmadi» izohi.
        QVERIFY2(!used.isEmpty() || error.contains(QStringLiteral("til")), qPrintable(used + QLatin1Char('|') + error));
        qInfo("Tanish tili: %s %s", qPrintable(used), qPrintable(error));
#else
        QVERIFY(error.contains(QStringLiteral("Windows")));
#endif
        bool late = false;
        {
            QObject gone;
            ocr::languages(&gone, [&](const QString&, const QString&, const QString&) { late = true; });
        }
        QTest::qWait(1500);
        QVERIFY(!late);
    }


    // J04: login/parol so'raydigan sayt — oyna chiqadi, noto'g'ri parolda qayta so'raladi,
    // to'g'risida sahifa ochiladi; bekor qilinsa aniq xabar beriladi. Parol hech qayerga yozilmaydi.
    void j04_httpKirishOynasi()
    {
        g_server->addFile(QStringLiteral("/yopiq.html"),
                          "<!doctype html><meta charset=utf-8><title>Yopiq sahifa</title>ichkarida");
        g_server->setAuth(QStringLiteral("/yopiq.html"), "Robin sinov", "robin:sir123");
        QList<AuthRequest> sorovlar;
        authprompt::setTestHook([&](const AuthRequest& r, QString* u, QString* p) {
            sorovlar << r;
            *u = QStringLiteral("robin");
            *p = sorovlar.size() == 1 ? QStringLiteral("xato") : QStringLiteral("sir123");
            return true;
        });
        auto* w = new BrowserWindow(false);
        w->show();
        BrowserTab* t = w->addTab(page(QStringLiteral("yopiq.html")));
        QVERIFY(loaded(t, QStringLiteral("Yopiq sahifa")));
        QCOMPARE(sorovlar.size(), 2);
        QCOMPARE(sorovlar.at(0).url.host(), QStringLiteral("ensiklopediya.test"));
        QCOMPARE(sorovlar.at(0).realm, QStringLiteral("Robin sinov"));
        QVERIFY(!sorovlar.at(0).retry);
        QVERIFY(sorovlar.at(1).retry);
        QVERIFY(sorovlar.at(0).proxyHost.isEmpty());

        // Bekor qilish: sayt o'z javobini ko'rsatadi, foydalanuvchiga aniq xabar chiqadi.
        g_server->addFile(QStringLiteral("/yopiq2.html"), "<!doctype html><title>Ikkinchi</title>x");
        g_server->setAuth(QStringLiteral("/yopiq2.html"), "Boshqa", "a:b");
        authprompt::setTestHook([&](const AuthRequest&, QString*, QString*) { return false; });
        QStringList xabarlar;
        connect(t, &BrowserTab::message, this, [&](const QString& m) { xabarlar << m; });
        t->load(page(QStringLiteral("yopiq2.html")));
        QVERIFY(test::waitFor([&] { return !xabarlar.isEmpty(); }));
        QVERIFY(xabarlar.first().contains(QStringLiteral("Kirish bekor qilindi")));
        QVERIFY(test::waitFor([&] { return !t->isLoading(); }));
        QVERIFY(t->view()->page()->title() != QStringLiteral("Ikkinchi"));

        // Uch marta noto'g'ri — to'xtatiladi, cheksiz so'ralmaydi.
        int marta = 0;
        xabarlar.clear();
        authprompt::setTestHook([&](const AuthRequest&, QString* u, QString* p) {
            ++marta;
            *u = QStringLiteral("a");
            *p = QStringLiteral("noto'g'ri");
            return true;
        });
        t->load(page(QStringLiteral("yopiq2.html")));
        QVERIFY(test::waitFor([&] { return !xabarlar.isEmpty(); }));
        QVERIFY(xabarlar.last().contains(QStringLiteral("3 marta")));
        QCOMPARE(marta, 3);
        authprompt::setTestHook({});

        // Oynaning o'zi: parol maydoni yashirin, http'da ogohlantirish bor.
        AuthRequest r;
        r.url = page(QStringLiteral("yopiq.html"));
        r.realm = QStringLiteral("Robin sinov");
        AuthDialog d(r);
        auto* pass = d.findChild<QLineEdit*>(QStringLiteral("AuthPassword"));
        QVERIFY(pass);
        QCOMPARE(pass->echoMode(), QLineEdit::Password);
        QVERIFY(d.findChild<QLabel*>(QStringLiteral("AuthInsecure")));
        r.url.setScheme(QStringLiteral("https"));
        AuthDialog d2(r);
        QVERIFY(!d2.findChild<QLabel*>(QStringLiteral("AuthInsecure")));
        w->close();
    }

    // J04: forma natijasini yangilash yoki xato sahifasida «Qayta urinish» formani ikkinchi
    // marta yubormaydi; mavjud bo'lmagan fayl xato sahifasini ko'rsatadi.
    void j04_formaIkkiMartaYuborilmaydi()
    {
        g_server->addFile(QStringLiteral("/forma.html"),
                          "<!doctype html><meta charset=utf-8><title>Forma</title>"
                          "<form method=post action=/yubor><input name=a value=1></form>");
        auto* w = new BrowserWindow(false);
        w->show();
        BrowserTab* t = w->addTab(page(QStringLiteral("forma.html")));
        QVERIFY(loaded(t, QStringLiteral("Forma")));
        const int oldin = g_server->hits(QStringLiteral("/yubor"));
        js(t, QStringLiteral("document.forms[0].submit(); true"));
        QVERIFY(loaded(t, QStringLiteral("Forma yuborildi")));
        QCOMPARE(g_server->hits(QStringLiteral("/yubor")), oldin + 1);

        QStringList xabarlar;
        connect(t, &BrowserTab::message, this, [&](const QString& m) { xabarlar << m; });
        t->reload();
        QTest::qWait(600);
        QCOMPARE(g_server->hits(QStringLiteral("/yubor")), oldin + 1);
        QVERIFY(!xabarlar.isEmpty() && xabarlar.last().contains(QStringLiteral("ikkinchi marta yuborilmaydi")));

        // Mavjud bo'lmagan mahalliy fayl — xato sahifasi, orqaga tugmasi ishlaydi.
        QTemporaryDir dir;
        t->load(QUrl::fromLocalFile(dir.filePath(QStringLiteral("yoq.html"))));
        QVERIFY(test::waitFor([&] { return t->isErrorShown(); }));
        t->back();
        QVERIFY(loaded(t, QStringLiteral("Forma yuborildi")) || loaded(t, QStringLiteral("Forma")));
        w->close();
    }

    // F07: guruh saqlanganda chiqarib qo'yilgan kirish sahifalari va qayta ochishda ochilmagan
    // manzillar soni aytiladi; faqat guruh qolgan xotira ham tozalanadi.
    void f07_ishGuruhiSonlari()
    {
        MemoryStore& m = MemoryStore::instance();
        if (!m.isOpen()) {
            QVERIFY(m.open());
        }
        QVERIFY(m.clearAll());
        Settings::instance().setMemoryEnabled(true);
        auto* w = new BrowserWindow(false);
        w->show();
        BrowserTab* a = w->addTab(page(QStringLiteral("nav_a.html")));
        BrowserTab* b = w->addTab(page(QStringLiteral("nav_b.html"), QStringLiteral("login.example.test")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
        QVERIFY(loaded(b, QStringLiteral("Sahifa B")));
        a->setGroup(QStringLiteral("Loyiha"));
        b->setGroup(QStringLiteral("Loyiha"));
        QCOMPARE(w->saveGroupToMemory(QStringLiteral("Loyiha")), 1);
        QCOMPARE(w->lastGroupSkipped(), 1);

        MemoryGroup g = m.groups().first();
        g.tabs.append({QStringLiteral("javascript:alert(1)"), QStringLiteral("Yomon")});
        const int oldin = w->tabCount();
        w->restoreMemoryGroup(g);
        QCOMPARE(w->tabCount(), oldin + 1);
        auto* toast = w->findChild<Toast*>();
        QVERIFY(toast);
        QVERIFY2(toast->text().contains(QStringLiteral("1 tasi ochilmadi")), qPrintable(toast->text()));

        // Faqat guruh qolgan (sahifasiz) xotira ham tozalanadi.
        QCOMPARE(m.pageCount(), 0);
        QVERIFY(m.hasAnyData());
        QVERIFY(m.clearAll());
        QVERIFY(!m.hasAnyData());
        w->close();
    }

    // C05: Eclipse 1100 px chegarasida guruh sakramaydi (1100 da chapga, 1060 gacha chapda qoladi);
    // qidiruv matni almashinuvda yo'qolmaydi; yon panel ochilsa markazga o'tadi.
    void c05_eclipseChegarasi()
    {
        Settings& st = Settings::instance();
        const QString eski = st.design();
        st.setDesign(QStringLiteral("eclipse"));
        QWidget host;
        host.resize(640, 480);
        auto* ntp = new NewTabPage(false, &host);
        ntp->setGeometry(0, 0, 1099, 800);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        ntp->searchEdit()->setText(QStringLiteral("robin qidiruv"));
        ntp->searchEdit()->setCursorPosition(5);
        auto at = [&](int w) {
            ntp->resize(w, 800);
            QCoreApplication::processEvents();
            return ntp->isLeftAligned();
        };
        QVERIFY(!at(1099));
        QVERIFY(at(NewTabPage::kEclipseLeftOn));
        QVERIFY(at(1080));   // chegaradan biroz pastda ham chapda qoladi
        QVERIFY(at(1099));
        QVERIFY(!at(NewTabPage::kEclipseLeftOff - 1));
        QVERIFY(!at(1080));  // qaytish uchun yana 1100 kerak
        QVERIFY(at(1200));
        QCOMPARE(ntp->searchEdit()->text(), QStringLiteral("robin qidiruv"));
        QCOMPARE(ntp->searchEdit()->cursorPosition(), 5);
        ntp->setReservedRight(400);
        QCoreApplication::processEvents();
        QVERIFY(!ntp->isLeftAligned());
        QVERIFY(ntp->groupGeometry().right() <= ntp->width() - 400);
        ntp->setReservedRight(0);
        st.setDesign(eski);
    }

    // C09: ikki xil o'lcham almashib tursa fon qayta masshtablanmaydi; kesh 4 o'lchamdan oshmaydi.
    void c09_fonKeshi()
    {
        Settings& st = Settings::instance();
        const QString eski = st.design();
        const QString eskiFon = st.ntpBackground();
        st.setNtpBackground(QStringLiteral("wallpaper"));
        st.setDesign(QStringLiteral("aurora"));
        QWidget host;
        host.resize(640, 480);
        auto* ntp = new NewTabPage(false, &host);
        ntp->setGeometry(0, 0, 900, 600);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        auto chiz = [&](const QSize& s) {
            ntp->resize(s);
            // Sifatli nusxa o'lcham to'xtagach quriladi.
            // (Har chizish kutish taymerini qaytadan boshlaydi — shuning uchun bir marta chiziladi.)
            (void)ntp->grab();
            QVERIFY(test::waitFor([&] { return ntp->wallpaperReady(); }, 5000));
            (void)ntp->grab();
        };
        chiz({900, 600});
        chiz({1000, 640});
        const int keyin = NewTabPage::wallpaperScaleCount();
        for (int i = 0; i < 3; ++i) {
            chiz({900, 600});
            chiz({1000, 640});
        }
        QCOMPARE(NewTabPage::wallpaperScaleCount(), keyin);
        for (int i = 0; i < 4; ++i) {
            chiz({700 + i * 40, 500});
        }
        QVERIFY(NewTabPage::wallpaperCacheEntries() <= 4);
        QVERIFY(NewTabPage::wallpaperCacheEntries() >= 1);
        st.setNtpBackground(eskiFon);
        st.setDesign(eski);
    }

    // C02 C04 C06: 1024×640 oynada (yangi varaq maydoni ~1024×560) jonli kartalar, 10 ta havola
    // va «Davom etish» bilan ham qidiruv, havolalar va taklif sig'adi, bir-birini yopmaydi.
    // Pearl'da uzun nom kesiladi, to'liq nomi esa maslahat va ekran o'quvchi uchun qoladi.
    void c02_qisqaOynadaHammaDizayn()
    {
        Settings& st = Settings::instance();
        const QString eski = st.design();
        const QList<QuickLink> eskiHavola = Storage::instance().quickLinks();
        QList<QuickLink> l;
        const QString uzun = QStringLiteral("O'zbekiston Respublikasi Davlat Kutubxonasi");   // 43 belgi
        l << QuickLink{uzun, QStringLiteral("https://kutubxona.example/")};
        for (int i = 1; i < 10; ++i) {
            l << QuickLink{QStringLiteral("Havola %1").arg(i), QStringLiteral("https://h%1.example/").arg(i)};
        }
        QVERIFY(Storage::instance().setQuickLinks(l));
        LiveStore::instance().clear();
        for (int i = 0; i < 3; ++i) {
            LiveItem it;
            it.title = QStringLiteral("Jonli %1").arg(i);
            it.url = QStringLiteral("https://jonli%1.example/").arg(i);
            it.value = QStringLiteral("12 845");
            it.valueAt = QDateTime::currentDateTime();
            QVERIFY(LiveStore::instance().add(it) > 0);
        }
        NewTabPage::setResumeInfo(QStringLiteral("kechagi ish"), 7);

        QWidget host;
        host.resize(640, 480);
        auto* ntp = new NewTabPage(false, &host);
        ntp->setGeometry(0, 0, 1024, 560);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        for (const DesignInfo& d : Theme::designs()) {
            st.setDesign(d.id);
            QCoreApplication::processEvents();
            QVERIFY2(test::waitFor([&] { return ntp->linksFit(); }, 3000), qPrintable(d.id));
            auto* search = ntp->findChild<QWidget*>(QStringLiteral("NtpSearch"));
            QVERIFY(search && search->isVisible());
            const QRect sr(search->mapTo(ntp, QPoint(0, 0)), search->size());
            QVERIFY2(ntp->rect().contains(sr), qPrintable(d.id));
            const QRect g = ntp->groupGeometry();
            QVERIFY2(g.top() >= 0, qPrintable(d.id));
            auto* resume = ntp->findChild<QWidget*>(QStringLiteral("ResumeBar"));
            QVERIFY(resume);
            QVERIFY2(resume->isVisible(), qPrintable(d.id));
            QVERIFY2(resume->geometry().bottom() < ntp->height(), qPrintable(d.id));
            const QRect vis = ntp->groupVisibleRect();
            QVERIFY2(vis.bottom() <= resume->geometry().top() + 2,
                     qPrintable(QStringLiteral("%1: guruh %2, taklif %3").arg(d.id).arg(vis.bottom()).arg(resume->geometry().top())));
            if (ntp->groupOverflow() > 0) {
                // Sig'magan qismi g'ildirak bilan ko'rinadi; oxirida eng pastki narsa ham ko'rinadi.
                qInfo("%s: %d px aylantiriladi", qPrintable(d.id), ntp->groupOverflow());
                QWheelEvent we(QPointF(500, 300), ntp->mapToGlobal(QPointF(500, 300)), QPoint(), QPoint(0, -2400),
                               Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(ntp, &we);
                QCOMPARE(ntp->groupScroll(), ntp->groupOverflow());
                QWheelEvent up(QPointF(500, 300), ntp->mapToGlobal(QPointF(500, 300)), QPoint(), QPoint(0, 2400),
                               Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(ntp, &up);
                QCOMPARE(ntp->groupScroll(), 0);
            }
            // Tab bilan qidiruvdan havolalarga o'tiladi (fokus ko'rinadigan elementga tushadi).
            const QList<QWidget*> tiles = ntp->linkTiles();
            QVERIFY(tiles.size() >= 10);
            QCOMPARE(tiles.first()->toolTip().section(QLatin1Char('\n'), 0, 0), uzun);
            QCOMPARE(tiles.first()->accessibleName(), uzun);
            QVERIFY(tiles.first()->focusPolicy() & Qt::TabFocus);
            for (QWidget* t : tiles) {
                QVERIFY2(t->isVisible(), qPrintable(d.id));
            }
        }
        NewTabPage::clearResumeInfo();
        LiveStore::instance().clear();
        Storage::instance().setQuickLinks(eskiHavola);
        st.setDesign(eski);
    }

    // C03 C06: yozuvlar (havola nomlari, «Robin», izoh) fonning eng yorug'/to'q joyida ham o'qiladi.
    // Fon sahifaning o'zi chizgan qatlam (rasm + qoplama) bilan o'lchanadi; havola nomi soyali.
    void c03_yozuvKontrasti()
    {
        Settings& st = Settings::instance();
        const QString eski = st.design();
        const QString eskiFon = st.ntpBackground();
        st.setNtpBackground(QStringLiteral("wallpaper"));
        auto lum = [](const QColor& c) {
            auto ch = [](double v) {
                v /= 255.0;
                return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * ch(c.red()) + 0.7152 * ch(c.green()) + 0.0722 * ch(c.blue());
        };
        auto ratio = [&](const QColor& a, const QColor& b) {
            const double x = lum(a), y = lum(b);
            return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
        };
        QWidget host;
        host.resize(640, 480);
        auto* ntp = new NewTabPage(false, &host);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        const QList<QSize> sizes{{1024, 560}, {1366, 700}, {1920, 960}};
        for (const DesignInfo& d : Theme::designs()) {
            st.setDesign(d.id);
            const NtpLook n = Theme::instance().ntp();
            for (const QSize& s : sizes) {
                ntp->resize(s);
                QCoreApplication::processEvents();
                (void)ntp->grab();
                QTest::qWait(260);
                QImage bg(ntp->size(), QImage::Format_ARGB32_Premultiplied);
                bg.fill(Qt::black);
                ntp->render(&bg, QPoint(), QRegion(), QWidget::DrawWindowBackground);   // bolalarsiz
                // Hudud ichidagi eng yomon (matnga eng yaqin) 10% fon bilan solishtiriladi.
                auto worst = [&](const QRect& r, const QColor& text) {
                    QList<double> v;
                    const QRect c = r.intersected(bg.rect());
                    for (int y = c.top(); y <= c.bottom(); y += 2) {
                        for (int x = c.left(); x <= c.right(); x += 2) {
                            v << ratio(text, QColor(bg.pixel(x, y)));
                        }
                    }
                    std::sort(v.begin(), v.end());
                    return v.isEmpty() ? 21.0 : v.at(v.size() / 10);
                };
                const QString joy = QStringLiteral("%1 %2x%3").arg(d.id).arg(s.width()).arg(s.height());
                if (qEnvironmentVariableIsSet("ROBIN_KONTRAST_RASM")) {
                    bg.save(QStringLiteral("/tmp/kontrast-%1-%2.png").arg(d.id).arg(s.width()));
                    ntp->grab().save(QStringLiteral("/tmp/kontrast-%1-%2-toliq.png").arg(d.id).arg(s.width()));
                }
                auto* wm = ntp->findChild<QWidget*>(QStringLiteral("Wordmark"));
                if (wm && wm->isVisible()) {
                    const double k = worst(QRect(wm->mapTo(ntp, QPoint(0, 0)), wm->size()), n.wordmark);
                    qInfo("%s Robin yozuvi: %.2f", qPrintable(joy), k);
                    QVERIFY2(k >= 3.0, qPrintable(joy));
                }
                auto* hint = ntp->findChild<QWidget*>(QStringLiteral("NtpHint"));
                if (hint && hint->isVisible() && d.id != QStringLiteral("pearl")) {   // Pearl'da izoh o'z fonida
                    const double k = worst(QRect(hint->mapTo(ntp, QPoint(0, 0)), hint->size()), n.yordamchi);
                    qInfo("%s izoh: %.2f", qPrintable(joy), k);
                    QVERIFY2(k >= 3.0, qPrintable(joy));
                }
                if (n.shakl != LinkShape::Tugma) {   // Pearl tugmalari nomni karta ichida yozadi
                    for (QWidget* t : ntp->linkTiles()) {
                        const QRect tr(t->mapTo(ntp, QPoint(0, 0)), t->size());
                        const QRect nameR(tr.left() + 6, tr.bottom() - 26, tr.width() - 12, 20);
                        const double k = worst(nameR, n.matn);
                        // Original'da soya yo'q — 4.5; boshqalarida nom soyali — 3.
                        const double kerak = d.id == QStringLiteral("original") ? 4.5 : 3.0;
                        if (k < kerak) {
                            qWarning("%s havola nomi: %.2f (%d,%d %dx%d)", qPrintable(joy), k, nameR.x(), nameR.y(), nameR.width(), nameR.height());
                        }
                        QVERIFY2(k >= kerak, qPrintable(joy));
                    }
                } else {
                    QVERIFY2(ratio(n.kartaMatn, n.kartaFon) >= 4.5, qPrintable(joy));
                }
                // Qidiruv fokusi (urg'u rangi) fonda ko'rinadi.
                auto* search = ntp->findChild<QWidget*>(QStringLiteral("NtpSearch"));
                const QRect sr(search->mapTo(ntp, QPoint(0, 0)), search->size());
                const double f = worst(sr.adjusted(-4, -4, 4, 4).intersected(QRect(sr.left() - 4, sr.top() - 4, sr.width() + 8, 4)),
                                       Theme::instance().palette().urgu);
                qInfo("%s fokus chizig'i: %.2f", qPrintable(joy), f);
                QVERIFY2(f >= 1.5, qPrintable(joy));
            }
        }
        st.setNtpBackground(eskiFon);
        st.setDesign(eski);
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
