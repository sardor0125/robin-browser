// «Bolalar bo'limi» sinovlari.
// Internetga chiqilmaydi: sinov ichidagi kichik HTTP server proksi sifatida ishlaydi,
// shuning uchun "kids-ok.test", "www.google.com" kabi nomlar shu serverga keladi.
// Server har bir so'rovni (to'liq manzil va sarlavhalari bilan) yozib boradi.

#include "AppInit.h"
#include "BrowserWindow.h"
#include "KidsHome.h"
#include "KidsMode.h"
#include "KidsSettings.h"
#include "KidsWindow.h"
#include "Settings.h"
#include "TestSupport.h"

#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QWebEngineView>
#include <QtTest>

using namespace robin;

namespace {

struct Request {
    QUrl url;
    QByteArray headers;
};

class PageServer : public QTcpServer {
public:
    explicit PageServer(const QString& dir) : dir_(dir)
    {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* s = nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, s, [this, s] { handle(s); });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
    }

    void addFile(const QString& path, const QByteArray& body, const QByteArray& extraHeaders = {})
    {
        extra_.insert(path, body);
        extraHeaders_.insert(path, extraHeaders);
    }
    QList<Request> requests;

    int hitsForHost(const QString& host) const
    {
        int n = 0;
        for (const Request& r : requests) {
            if (r.url.host() == host) {
                ++n;
            }
        }
        return n;
    }

private:
    void handle(QTcpSocket* s)
    {
        buf_[s] += s->readAll();
        const QByteArray& b = buf_[s];
        const int end = b.indexOf("\r\n\r\n");
        if (end < 0) {
            return;
        }
        const QList<QByteArray> line = b.left(b.indexOf("\r\n")).split(' ');
        const QUrl url(QString::fromLatin1(line.value(1)));
        requests.append({url, b.left(end)});
        QString path = url.path();
        if (path.isEmpty() || path == QLatin1String("/")) {
            path = QStringLiteral("/nav_a.html");
        }
        QByteArray body;
        QByteArray status = "200 OK";
        QByteArray headers;
        if (extra_.contains(path)) {
            body = extra_.value(path);
            headers = extraHeaders_.value(path);
        } else {
            QFile f(dir_ + path);
            if (path.contains(QLatin1String("..")) || !f.open(QIODevice::ReadOnly)) {
                status = "404 Not Found";
                body = "<!doctype html><title>404</title>yo'q";
            } else {
                body = f.readAll();
            }
        }
        if (headers.isEmpty()) {
            headers = "Content-Type: text/html; charset=utf-8\r\n";
        }
        s->write("HTTP/1.1 " + status + "\r\n" + headers + "Content-Length: " + QByteArray::number(body.size())
                 + "\r\nConnection: close\r\n\r\n" + body);
        s->disconnectFromHost();
        buf_.remove(s);
    }

    QString dir_;
    QHash<QTcpSocket*, QByteArray> buf_;
    QHash<QString, QByteArray> extra_;
    QHash<QString, QByteArray> extraHeaders_;
};

PageServer* g_server = nullptr;

bool webTitle(KidsWindow* k, const QString& title)
{
    return test::waitFor([&] {
        return k->screen() == KidsWindow::Screen::Web && k->view()->title() == title;
    });
}

} // namespace

class KidsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(g_server && g_server->isListening());
        Settings::instance().setSaveSession(false);
        KidsMode& km = KidsMode::instance();
        km.resetSites();
        QVERIFY(!km.addSite(QStringLiteral("kids-ok.test")).isEmpty());
        QVERIFY(!km.addSite(QStringLiteral("https://www.Google.com/")).isEmpty());
        QVERIFY(!km.addSite(QStringLiteral("youtube.com")).isEmpty());
        km.setLimitMinutes(0);
        km.clearHistory();

        g_server->addFile(QStringLiteral("/fayl.bin"), QByteArray(2048, 'x'),
                          "Content-Type: application/octet-stream\r\n"
                          "Content-Disposition: attachment; filename=\"oyin.exe\"\r\n");
        g_server->addFile(QStringLiteral("/ramka.html"),
                          "<!doctype html><meta charset=utf-8><title>Ramka</title>"
                          "<iframe src=\"http://kids-ok.test/ramka_ichki.html\"></iframe>"
                          "<iframe src=\"http://begona-ramka.test/nav_b.html\"></iframe>");
        g_server->addFile(QStringLiteral("/ramka_ichki.html"), "<!doctype html><title>Ichki</title>ichki");
    }

    // Kirish ham, chiqish ham bitta tugma: PIN yoki parol so'ralmaydi.
    void kirishVaChiqish()
    {
        auto* w = new BrowserWindow(false);
        w->addTab();
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));

        KidsWindow* k = KidsWindow::enter();
        QVERIFY(k);
        QCOMPARE(KidsWindow::current(), k);
        QVERIFY(k->isVisible());
        QVERIFY(w->isHidden());
        QVERIFY(KidsMode::instance().active());
        QCOMPARE(k->screen(), KidsWindow::Screen::Home);
        QCOMPARE(k->home()->tiles().size(), KidsMode::instance().allowedSites().size());
        // Ikkinchi marta bosilsa yangi oyna ochilmaydi
        QCOMPARE(KidsWindow::enter(), k);

        auto* exit = k->findChild<QPushButton*>(QStringLiteral("KidsExit"));
        QVERIFY(exit);
        QCOMPARE(exit->text(), QStringLiteral("Bolalar bo'limidan chiqish"));
        exit->click();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
        QVERIFY(w->isVisible());
        QVERIFY(!KidsMode::instance().active());
        delete w;
    }

    void ruxsatliSaytOchiladi()
    {
        KidsWindow* k = KidsWindow::enter();
        k->openUrl(QUrl(QStringLiteral("http://kids-ok.test/nav_a.html")));
        QVERIFY(webTitle(k, QStringLiteral("Sahifa A")));
        // Kattalar uchun «oxirgi ochilgan sahifalar» ro'yxatiga yozildi
        QVERIFY(test::waitFor([] {
            const auto h = KidsMode::instance().history();
            return !h.isEmpty() && h.first().url.host() == QLatin1String("kids-ok.test");
        }));
        // Bosh sahifaga qaytish
        k->goHome();
        QCOMPARE(k->screen(), KidsWindow::Screen::Home);
        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
    }

    void ruxsatsizSaytYopiq()
    {
        KidsWindow* k = KidsWindow::enter();
        // To'g'ridan-to'g'ri
        k->openUrl(QUrl(QStringLiteral("http://begona.test/nav_a.html")));
        QCOMPARE(k->screen(), KidsWindow::Screen::Notice);
        QCOMPARE(k->notice()->kind(), KidsNotice::Kind::Blocked);
        // Ruxsatli sahifadan begona saytga o'tish (havola yoki skript orqali)
        k->openUrl(QUrl(QStringLiteral("http://kids-ok.test/nav_a.html")));
        QVERIFY(webTitle(k, QStringLiteral("Sahifa A")));
        k->view()->page()->runJavaScript(QStringLiteral("location.href='http://begona.test/nav_b.html'"));
        QVERIFY(test::waitFor([&] { return k->screen() == KidsWindow::Screen::Notice; }));
        QCOMPARE(g_server->hitsForHost(QStringLiteral("begona.test")), 0);
        // «Orqaga» — ruxsatli sahifa joyida turibdi
        emit k->notice()->backRequested();
        QCOMPARE(k->screen(), KidsWindow::Screen::Web);
        QCOMPARE(k->view()->title(), QStringLiteral("Sahifa A"));
        // Sahifa ichidagi begona ramka yuklanmaydi
        k->openUrl(QUrl(QStringLiteral("http://kids-ok.test/ramka.html")));
        QVERIFY(webTitle(k, QStringLiteral("Ramka")));
        // Ruxsatli ichki ramka keldi (sahifa ramkalarni yuklagani aniq), begonasi esa yo'q
        QVERIFY(test::waitFor([] {
            for (const Request& r : g_server->requests) {
                if (r.url.path() == QLatin1String("/ramka_ichki.html")) {
                    return true;
                }
            }
            return false;
        }));
        QTest::qWait(300);
        QCOMPARE(g_server->hitsForHost(QStringLiteral("begona-ramka.test")), 0);
        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
    }

    void xavfsizQidiruvVaYouTube()
    {
        KidsWindow* k = KidsWindow::enter();
        k->openUrl(QUrl(QStringLiteral("http://www.google.com/search?q=mushuk")));
        QVERIFY(test::waitFor([] {
            for (const Request& r : g_server->requests) {
                if (r.url.host() == QLatin1String("www.google.com") && r.url.query().contains(QLatin1String("safe=active"))) {
                    return true;
                }
            }
            return false;
        }));
        k->openUrl(QUrl(QStringLiteral("http://www.youtube.com/")));
        QVERIFY(test::waitFor([] {
            for (const Request& r : g_server->requests) {
                if (r.url.host() == QLatin1String("www.youtube.com")
                    && r.headers.toLower().contains("youtube-restrict: strict")) {
                    return true;
                }
            }
            return false;
        }));
        // Qidiruv maydoni Kiddle orqali (Kiddle boshlang'ich ro'yxatda bor)
        const QUrl s = KidsHome::searchUrl(QStringLiteral("quyosh tizimi"));
        QCOMPARE(s.host(), QStringLiteral("www.kiddle.co"));
        QVERIFY(s.query(QUrl::FullyDecoded).contains(QStringLiteral("quyosh tizimi")));
        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
    }

    void yuklabOlishYoq()
    {
        KidsWindow* k = KidsWindow::enter();
        QSignalSpy spy(&KidsMode::instance(), &KidsMode::downloadBlocked);
        k->openUrl(QUrl(QStringLiteral("http://kids-ok.test/fayl.bin")));
        QVERIFY(test::waitFor([&] { return spy.count() > 0; }));
        QVERIFY(k->toastText().contains(QStringLiteral("yuklab olinmaydi")));
        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
    }

    void kunlikVaqt()
    {
        KidsMode& km = KidsMode::instance();
        km.resetToday();
        km.setLimitMinutes(10);
        KidsWindow* k = KidsWindow::enter();
        auto* time = k->findChild<QLabel*>(QStringLiteral("KidsTime"));
        QVERIFY(time && time->isVisible());
        QCOMPARE(time->text(), QStringLiteral("Qoldi: 10 daqiqa"));
        // 5 daqiqa qolganda ogohlantirish
        k->advanceClock(5 * 60 + 1);
        QVERIFY(k->toastText().contains(QStringLiteral("5 daqiqa qoldi")));
        QVERIFY(time->property("low").toBool());
        // Vaqt tugadi
        k->openUrl(QUrl(QStringLiteral("http://kids-ok.test/nav_a.html")));
        QVERIFY(webTitle(k, QStringLiteral("Sahifa A")));
        k->advanceClock(5 * 60);
        QCOMPARE(k->screen(), KidsWindow::Screen::Notice);
        QCOMPARE(k->notice()->kind(), KidsNotice::Kind::TimeUp);
        QCOMPARE(time->text(), QStringLiteral("Vaqt tugadi"));
        k->openUrl(QUrl(QStringLiteral("http://kids-ok.test/nav_b.html")));
        QCOMPARE(k->screen(), KidsWindow::Screen::Notice);   // vaqt tugagach hech narsa ochilmaydi
        // Kattalar vaqtni uzaytirsa — bosh sahifa qaytadi
        km.setLimitMinutes(30);
        QCOMPARE(k->screen(), KidsWindow::Screen::Home);
        QCOMPARE(time->text(), QStringLiteral("Qoldi: 19 daqiqa"));
        // Ertasi kun hisob noldan
        km.setTodayOverride(QStringLiteral("2099-01-02"));
        k->advanceClock(1);
        QCOMPARE(km.usedSecondsToday(), 1);
        km.setTodayOverride(QString());
        km.setLimitMinutes(0);
        QVERIFY(time->isHidden());
        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
    }

    void kattalarSozlamasi()
    {
        KidsSettings s;
        s.show();
        auto* input = s.findChild<QLineEdit*>(QStringLiteral("KidsSiteInput"));
        auto* add = s.findChild<QPushButton*>(QStringLiteral("KidsSiteAdd"));
        auto* list = s.findChild<QListWidget*>(QStringLiteral("KidsSites"));
        QVERIFY(input && add && list);
        input->setText(QStringLiteral("https://www.Misol-Bolalar.uz/oyinlar?x=1"));
        add->click();
        QVERIFY(KidsMode::instance().allowedSites().contains(QStringLiteral("misol-bolalar.uz")));
        QVERIFY(!list->findItems(QStringLiteral("misol-bolalar.uz"), Qt::MatchExactly).isEmpty());
        QVERIFY(KidsMode::instance().isAllowed(QUrl(QStringLiteral("https://oyin.misol-bolalar.uz/"))));
        // Yaroqsiz manzil qo'shilmaydi
        QSignalSpy msg(&s, &KidsSettings::message);
        const int before = KidsMode::instance().allowedSites().size();
        input->setText(QStringLiteral("user@yomon"));
        add->click();
        QCOMPARE(KidsMode::instance().allowedSites().size(), before);
        QCOMPARE(msg.count(), 1);
        // Olib tashlash
        list->setCurrentItem(list->findItems(QStringLiteral("misol-bolalar.uz"), Qt::MatchExactly).first());
        s.findChild<QPushButton*>(QStringLiteral("KidsSiteRemove"))->click();
        QVERIFY(!KidsMode::instance().allowedSites().contains(QStringLiteral("misol-bolalar.uz")));
        // Kunlik vaqt tanlovi
        auto* limit = s.findChild<QComboBox*>(QStringLiteral("KidsLimit"));
        limit->setCurrentIndex(limit->findData(60));
        QCOMPARE(KidsMode::instance().limitMinutes(), 60);
        limit->setCurrentIndex(0);
        QCOMPARE(KidsMode::instance().limitMinutes(), 0);
    }

    // X bilan yopilsa butun dastur yopiladi; keyingi ochilishda yana bolalar bo'limi.
    void xBilanYopish()
    {
        auto* w = new BrowserWindow(false);
        w->addTab();
        w->show();
        KidsWindow* k = KidsWindow::enter();
        QVERIFY(w->isHidden());
        QPointer<BrowserWindow> pw(w);
        k->close();
        QVERIFY(test::waitFor([&] { return KidsWindow::current() == nullptr && pw.isNull(); }));
        QVERIFY(KidsMode::instance().active());
        KidsMode::instance().setActive(false);
    }
};

int main(int argc, char* argv[])
{
    test::tempProfile();
    QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    prepareApplication();
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    auto* server = new PageServer(QStringLiteral(ROBIN_TEST_PAGES));
    if (!server->listen(QHostAddress::LocalHost, 0)) {
        qFatal("Sinov serveri ishga tushmadi");
    }
    g_server = server;
    flags += " --proxy-server=http://127.0.0.1:" + QByteArray::number(server->serverPort());
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags.trimmed());
    initApplication(app);
    KidsTest t;
    const int r = QTest::qExec(&t, argc, argv);
    shutdownApplication();
    delete server;
    return r;
}

#include "test_kids.moc"
