// Ma'lumotlar bazasi (SQLite), sessiya fayli va sozlamalar sinovlari — vaqtinchalik profilda.
#include "AppInit.h"
#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "SessionStore.h"
#include "Settings.h"
#include "Storage.h"
#include "TestSupport.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPointer>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTest>

using namespace robin;

class StorageSessionTest : public QObject {
    Q_OBJECT
private slots:
    void profilVaqtinchalik()
    {
        // Sinov hech qachon haqiqiy profilga yozmasligi kerak.
        QCOMPARE(QDir(Settings::profileDir()).absolutePath(), QDir(test::tempProfile().path()).absolutePath());
        QVERIFY(Storage::instance().isOpen());
        QVERIFY(Storage::instance().schemaVersion() >= 1);
    }

    void tashriflar()
    {
        Storage& s = Storage::instance();
        const int oldin = s.visitCount();
        const qint64 id = s.addVisit(QStringLiteral("https://example.com/a"), QStringLiteral("Misol A"));
        QVERIFY(id > 0);
        s.updateVisitTitle(id, QStringLiteral("Misol A (yangi)"));
        QCOMPARE(s.visitCount(), oldin + 1);
        const auto topilgan = s.visits(QStringLiteral("yangi"));
        QCOMPARE(topilgan.size(), 1);
        QCOMPARE(topilgan.first().url, QStringLiteral("https://example.com/a"));
        s.removeVisit(id);
        QCOMPARE(s.visitCount(), oldin);
    }

    void sqlInyeksiyaXavfsiz()
    {
        // Parametrlangan so'rovlar: tirnoq va ';' matn sifatida saqlanadi, jadval buzilmaydi.
        Storage& s = Storage::instance();
        const QString yomon = QStringLiteral("x'); DROP TABLE visits; --");
        s.addVisit(QStringLiteral("https://example.com/q"), yomon);
        QCOMPARE(s.visits(yomon).size(), 1);
        QVERIFY(s.visitCount() >= 1);
        s.clearVisits();
        QCOMPARE(s.visitCount(), 0);
    }

    void davrBoyichaTozalash()
    {
        Storage& s = Storage::instance();
        s.addVisit(QStringLiteral("https://example.com/1"), QStringLiteral("Bir"));
        s.addVisit(QStringLiteral("https://example.com/2"), QStringLiteral("Ikki"));
        s.clearVisits(QDateTime::currentDateTime().addSecs(-3600), {});
        QCOMPARE(s.visitCount(), 0);
    }

    void xatchoplar()
    {
        Storage& s = Storage::instance();
        const qint64 id = s.addBookmark(QStringLiteral("Qt hujjatlari"), QStringLiteral("https://doc.qt.io/"),
                                        QStringLiteral("Dasturlash"));
        QVERIFY(id > 0);
        QVERIFY(s.folders().contains(QStringLiteral("Dasturlash")));
        auto b = s.bookmarkForUrl(QStringLiteral("https://doc.qt.io/"));
        QVERIFY(b.has_value());
        b->title = QStringLiteral("Qt 6");
        b->folder = QStringLiteral("Ish");
        s.updateBookmark(*b);
        QCOMPARE(s.bookmarks(QStringLiteral("Qt 6")).size(), 1);
        QVERIFY(s.folders().contains(QStringLiteral("Ish")));
        s.removeBookmark(id);
        QVERIFY(!s.bookmarkForUrl(QStringLiteral("https://doc.qt.io/")).has_value());
    }

    void tezkorHavolalar()
    {
        Storage& s = Storage::instance();
        auto l = s.quickLinks();
        QVERIFY(l.size() >= 4);   // standart: Google, YouTube, GitHub, Wikipedia
        l.swapItemsAt(0, 1);
        s.setQuickLinks(l);
        QCOMPARE(s.quickLinks().first().title, l.first().title);
    }

    void sessiyaJson()
    {
        WindowState w;
        TabState a;
        a.url = QStringLiteral("https://example.com/");
        a.title = QStringLiteral("Misol");
        a.pinned = true;
        a.group = QStringLiteral("Dizayn");
        a.entries = {{1, QStringLiteral("https://example.com/"), QStringLiteral("Misol")}};
        a.current = 0;
        TabState b;
        b.url = QStringLiteral("https://kun.uz/");
        b.title = QStringLiteral("Kun.uz");
        b.zoom = 1.25;
        b.muted = true;
        w.tabs = {a, b};
        w.current = 1;
        const QList<WindowState> qaytgan = SessionStore::fromJson(SessionStore::toJson({w}));
        QCOMPARE(qaytgan.size(), 1);
        QCOMPARE(qaytgan[0].tabs.size(), 2);
        QCOMPARE(qaytgan[0].current, 1);
        QCOMPARE(qaytgan[0].tabs[0].pinned, true);
        QCOMPARE(qaytgan[0].tabs[0].group, QStringLiteral("Dizayn"));
        QCOMPARE(qaytgan[0].tabs[1].zoom, 1.25);
        QCOMPARE(qaytgan[0].tabs[1].muted, true);
        QCOMPARE(SessionStore::realTabCount(qaytgan), 2);
        // Nom faol varaqdan olinadi: guruhi bo'lmasa — domen, guruhi bo'lsa — guruh nomi.
        QCOMPARE(SessionStore::label(qaytgan), QStringLiteral("kun.uz"));
        w.current = 0;
        QCOMPARE(SessionStore::label({w}), QStringLiteral("Dizayn"));
    }

    // A05: ruxsat etilmagan varaq tashlansa, faol varaq indeksi yangi ro'yxatga moslanadi.
    void sessiyaFaolVaraqSurilmaydi()
    {
        auto tab = [](const QString& u) {
            TabState t;
            t.url = u;
            return t;
        };
        WindowState w;
        w.tabs = {tab(QStringLiteral("https://a.uz/")), tab(QStringLiteral("javascript:alert(1)")),
                  tab(QStringLiteral("https://c.uz/")), tab(QStringLiteral("https://d.uz/"))};
        w.current = 2;   // c.uz
        QList<WindowState> q = SessionStore::fromJson(SessionStore::toJson({w}));
        QCOMPARE(q[0].tabs.size(), 3);
        QCOMPARE(q[0].tabs[q[0].current].url, QStringLiteral("https://c.uz/"));
        // Faol varaqning o'zi tashlansa — keyingi eng yaqin varaq faol bo'ladi.
        w.current = 1;
        q = SessionStore::fromJson(SessionStore::toJson({w}));
        QCOMPARE(q[0].tabs[q[0].current].url, QStringLiteral("https://c.uz/"));
        // Oxirgi varaq tashlansa — oldingisi.
        w.tabs = {tab(QStringLiteral("https://a.uz/")), tab(QStringLiteral("data:text/html,x"))};
        w.current = 1;
        q = SessionStore::fromJson(SessionStore::toJson({w}));
        QCOMPARE(q[0].tabs[q[0].current].url, QStringLiteral("https://a.uz/"));
    }

    void buzilganSessiya()
    {
        QVERIFY(SessionStore::fromJson("bu json emas").isEmpty());
        QVERIFY(SessionStore::fromJson(QByteArray()).isEmpty());
    }

    void maxfiyOynaSessiyagaYozilmaydi()
    {
        SessionStore::clear();
        Settings::instance().setSaveSession(true);
        auto* w = new BrowserWindow(true);
        w->addTab(QUrl(QStringLiteral("about:blank")));
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QPointer<BrowserWindow> p(w);
        w->close();   // oyna yopilganda o'zini o'chiradi (WA_DeleteOnClose)
        QVERIFY(test::waitFor([&] { return p.isNull(); }));
        QVERIFY2(!QFile::exists(SessionStore::path()), "maxfiy oyna session.json yozmasligi kerak");
    }

    void oddiyOynaSessiyagaYoziladi()
    {
        SessionStore::clear();
        auto* w = new BrowserWindow(false);
        BrowserTab* t = w->addTab(QUrl(QStringLiteral("about:blank")));
        Q_UNUSED(t);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QPointer<BrowserWindow> p(w);
        w->close();
        QVERIFY(test::waitFor([&] { return p.isNull(); }));
        QVERIFY(QFile::exists(SessionStore::path()));
        SessionStore::clear();
    }

    void sozlamalarSaqlanadi()
    {
        Settings::instance().setTheme(QStringLiteral("light"));
        QCOMPARE(Settings::instance().theme(), QStringLiteral("light"));
        Settings::instance().raw().sync();
        QSettings qayta(QDir(Settings::profileDir()).filePath(QStringLiteral("robin.ini")), QSettings::IniFormat);
        QCOMPARE(qayta.value(QStringLiteral("appearance/theme")).toString(), QStringLiteral("light"));
        Settings::instance().setTheme(QStringLiteral("system"));
    }
};

ROBIN_TEST_MAIN(StorageSessionTest)
#include "test_storage_session.moc"
