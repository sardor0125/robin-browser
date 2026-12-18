// «Robin Kids» sinovlari.
// Internetga chiqilmaydi: sinov ichidagi kichik HTTP server proksi sifatida ishlaydi,
// shuning uchun "kids-ok.test", "www.google.com" kabi nomlar shu serverga keladi.
// Server har bir so'rovni (to'liq manzil va sarlavhalari bilan) yozib boradi.

#include "AppInit.h"
#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "KidsHome.h"
#include "KidsMode.h"
#include "KidsSettings.h"
#include "KidsTheme.h"
#include "KidsWindow.h"
#include "ProfileManager.h"
#include "Storage.h"
#include "Settings.h"
#include "TestSupport.h"
#include "Toolbar.h"

#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QToolButton>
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
        // Ruxsatli sahifa ichida YouTube pleyeri, boshqa ramkalar, reklama va kattalar sayti rasmi
        g_server->addFile(QStringLiteral("/pleyer.html"),
                          "<!doctype html><meta charset=utf-8><title>Pleyer</title>"
                          "<script>addEventListener('message', function (e) { document.title = 'css:' + e.data; });</script>"
                          "<iframe src=\"http://www.youtube.com/embed/video1?autoplay=1\"></iframe>"
                          "<iframe src=\"http://www.youtube.com/watch?v=kattalar\"></iframe>"
                          "<iframe src=\"http://www.google.com/search?q=ramka\"></iframe>"
                          "<iframe src=\"http://www.google.com/recaptcha/api2/anchor\"></iframe>"
                          "<img src=\"http://pagead2.googlesyndication.com/reklama.png\">"
                          "<img src=\"http://www.porn-misol.test/rasm.png\">");
        // Soxta YouTube pleyeri: «boshqa videolar» oynasi bor; ko'rinish holatini ota sahifaga yuboradi
        g_server->addFile(QStringLiteral("/embed/video1"),
                          "<!doctype html><title>Pleyer ichi</title>"
                          "<div class=\"ytp-endscreen-content\">boshqa videolar</div>"
                          "<a class=\"ytp-youtube-button\" href=\"http://www.youtube.com/\">YouTube</a>"
                          "<script>setTimeout(function () {"
                          " var a = getComputedStyle(document.querySelector('.ytp-endscreen-content')).display;"
                          " var b = getComputedStyle(document.querySelector('.ytp-youtube-button')).display;"
                          " parent.postMessage(a + '/' + b, '*'); }, 300);</script>");
        g_server->addFile(QStringLiteral("/recaptcha/api2/anchor"), "<!doctype html><title>Tekshiruv</title>ok");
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
        QCOMPARE(exit->text(), QStringLiteral("Robin Kids'dan chiqish"));
        exit->click();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
        QVERIFY(w->isVisible());
        QVERIFY(!KidsMode::instance().active());
        delete w;
    }

    // Asboblar qatoridagi «Kids» tugmasi: bir bosishda Robin Kids, tor oynada faqat belgi,
    // juda torda yashirinadi, sozlamada o'chirilsa ko'rinmaydi.
    void asboblarQatoridagiTugma()
    {
        Settings::instance().setKidsButton(true);
        auto* w = new BrowserWindow(false);
        w->addTab();
        w->resize(1400, 860);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QToolButton* b = w->toolbar()->kidsButton();
        QVERIFY(b);
        QCOMPARE(b->objectName(), QStringLiteral("KidsButton"));
        QVERIFY(test::waitFor([b] { return b->isVisible(); }));
        QCOMPARE(b->text(), QStringLiteral("Kids"));
        QCOMPARE(b->accessibleName(), QStringLiteral("Robin Kids"));
        QVERIFY(!b->toolTip().isEmpty());
        QVERIFY(!b->icon().isNull());
        // Keng asboblar qatorida yozuv ham ko'rinadi. CI ekrani kichik bo'lishi mumkin
        // (oyna 1400 px gacha kengaymaydi), shuning uchun keng holat to'g'ridan-to'g'ri tekshiriladi.
        w->toolbar()->resize(1000, w->toolbar()->height());
        QCOMPARE(b->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
        // Focus va «…» tugmalari orasida
        QVERIFY(b->x() > w->toolbar()->focusButton()->x());
        QVERIFY(b->x() < w->toolbar()->moreButton()->x());

        b->click();
        QVERIFY(test::waitFor([] { return KidsWindow::current() && KidsWindow::current()->isVisible(); }));
        QVERIFY(w->isHidden());
        QVERIFY(KidsMode::instance().active());
        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
        QVERIFY(w->isVisible());

        // Tor oyna: faqat belgi; juda tor: yashirinadi (Robin Kids «…» menyusida qoladi)
        w->toolbar()->resize(820, w->toolbar()->height());
        QVERIFY(test::waitFor([b] { return b->toolButtonStyle() == Qt::ToolButtonIconOnly; }));
        QVERIFY(b->isVisible());
        w->toolbar()->resize(640, w->toolbar()->height());
        QVERIFY(test::waitFor([b] { return !b->isVisible(); }));
        w->resize(1400, 860);
        // Oyna qayta kengaygach tugma yana ko'rinadi (asboblar qatori 680 px dan keng bo'lsa).
        QVERIFY(test::waitFor([b, w] { return b->isVisible() == (w->toolbar()->width() >= 680); }));

        // Sozlama: o'chirilsa ko'rinmaydi, boshqa oynalarda ham
        auto* w2 = new BrowserWindow(false);
        w2->addTab();
        w2->resize(1400, 860);
        w2->show();
        QVERIFY(QTest::qWaitForWindowExposed(w2));
        Settings::instance().setKidsButton(false);
        QVERIFY(test::waitFor([b, w2] { return !b->isVisible() && !w2->toolbar()->kidsButton()->isVisible(); }));
        Settings::instance().setKidsButton(true);
        QVERIFY(test::waitFor([b, w2] { return b->isVisible() && w2->toolbar()->kidsButton()->isVisible(); }));
        delete w2;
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

    // Umumiy saytlar ro'yxatga qo'shilmaydi: oddiy YouTube o'rniga YouTube Kids, qidiruv o'rniga Kiddle.
    void umumiySaytlarQoshilmaydi()
    {
        KidsMode& km = KidsMode::instance();
        QString note;
        QCOMPARE(km.addSite(QStringLiteral("https://www.youtube.com/watch?v=1"), &note), QStringLiteral("youtubekids.com"));
        QVERIFY(note.contains(QStringLiteral("YouTube Kids")));
        QVERIFY(!km.allowedSites().contains(QStringLiteral("youtube.com")));
        QVERIFY(km.addSite(QStringLiteral("google.com"), &note).isEmpty());
        QVERIFY(note.contains(QStringLiteral("Kiddle")));
        QVERIFY(km.addSite(QStringLiteral("tiktok.com"), &note).isEmpty());
        QVERIFY(!note.isEmpty());
        QVERIFY(km.addSite(QStringLiteral("porn-misol.test"), &note).isEmpty());
        QVERIFY(!km.allowedSites().contains(QStringLiteral("google.com")));

        // Eski versiyada saqlangan umumiy sayt ham ishlamaydi
        QStringList eski = km.allowedSites();
        Settings::instance().raw().setValue(QStringLiteral("kids/sites"), eski << QStringLiteral("youtube.com")
                                                                               << QStringLiteral("facebook.com"));
        QVERIFY(!km.allowedSites().contains(QStringLiteral("youtube.com")));
        QVERIFY(!km.allowedSites().contains(QStringLiteral("facebook.com")));
        QVERIFY(!km.isAllowed(QUrl(QStringLiteral("https://www.youtube.com/"))));

        // Sozlamalar oynasida kattalarga sababi aytiladi
        KidsSettings set;
        auto* input = set.findChild<QLineEdit*>(QStringLiteral("KidsSiteInput"));
        QVERIFY(input);
        QSignalSpy msg(&set, &KidsSettings::message);
        input->setText(QStringLiteral("instagram.com"));
        emit input->returnPressed();
        QCOMPARE(msg.count(), 1);
        QVERIFY(msg.first().first().toString().startsWith(QStringLiteral("Qo'shilmadi.")));

        // Oddiy YouTube sahifasi bola oynasida ochilmaydi
        KidsWindow* k = KidsWindow::enter();
        k->openUrl(QUrl(QStringLiteral("http://www.youtube.com/")));
        QCOMPARE(k->screen(), KidsWindow::Screen::Notice);
        QCOMPARE(k->notice()->kind(), KidsNotice::Kind::Blocked);
        // Qidiruv maydoni Kiddle orqali (Kiddle boshlang'ich ro'yxatda bor)
        const QUrl s = KidsHome::searchUrl(QStringLiteral("quyosh tizimi"));
        QCOMPARE(s.host(), QStringLiteral("www.kiddle.co"));
        QVERIFY(s.query(QUrl::FullyDecoded).contains(QStringLiteral("quyosh tizimi")));
        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
    }

    // Ruxsatli sayt ichida: YouTube faqat pleyer (tavsiyalarsiz), boshqa ramka, reklama, kattalar sayti yo'q.
    void saytIchidagiNarsalar()
    {
        KidsWindow* k = KidsWindow::enter();
        k->openUrl(QUrl(QStringLiteral("http://kids-ok.test/pleyer.html")));
        // Pleyer ichidagi «boshqa videolar» va «YouTube'da ochish» yashirin
        QVERIFY(webTitle(k, QStringLiteral("css:none/none")));
        auto seen = [](const QString& host, const QString& path) {
            for (const Request& r : g_server->requests) {
                if (r.url.host() == host && r.url.path() == path) {
                    return true;
                }
            }
            return false;
        };
        // Pleyer: rel=0 va boshqa belgilar qo'shildi, «qat'iy cheklangan rejim» sarlavhasi bor
        bool pleyer = false;
        for (const Request& r : g_server->requests) {
            if (r.url.host() == QLatin1String("www.youtube.com") && r.url.path() == QLatin1String("/embed/video1")) {
                const QString q = r.url.query();
                QVERIFY2(q.contains(QLatin1String("rel=0")) && q.contains(QLatin1String("iv_load_policy=3"))
                             && q.contains(QLatin1String("autoplay=1")), qPrintable(q));
                QVERIFY(r.headers.toLower().contains("youtube-restrict: strict"));
                pleyer = true;
            }
        }
        QVERIFY(pleyer);
        QVERIFY(seen(QStringLiteral("www.google.com"), QStringLiteral("/recaptcha/api2/anchor")));
        QTest::qWait(300);
        QVERIFY(!seen(QStringLiteral("www.youtube.com"), QStringLiteral("/watch")));
        QVERIFY(!seen(QStringLiteral("www.google.com"), QStringLiteral("/search")));
        QCOMPARE(g_server->hitsForHost(QStringLiteral("pagead2.googlesyndication.com")), 0);
        QCOMPARE(g_server->hitsForHost(QStringLiteral("www.porn-misol.test")), 0);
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

    // I01: Robin Kids tarixi oddiy profil tarixidan ajralgan: bolalar ochgan sahifa oddiy tarixga
    // yozilmaydi, oddiy oynada ochilgan sahifa esa Robin Kids tarixida ko'rinmaydi; profil ham alohida.
    void tarixAlohida()
    {
        KidsMode& km = KidsMode::instance();
        km.setLimitMinutes(0);
        km.clearHistory();
        Storage::instance().clearVisits();
        QVERIFY(km.profile() != ProfileManager::instance().profile(false));
        QVERIFY(km.profile() != ProfileManager::instance().profile(true));

        KidsWindow* k = KidsWindow::enter();
        k->openUrl(QUrl(QStringLiteral("http://kids-ok.test/nav_a.html")));
        QVERIFY(webTitle(k, QStringLiteral("Sahifa A")));
        QVERIFY(test::waitFor([&] {
            for (const KidsVisit& v : km.history()) {
                if (v.url.toString().contains(QStringLiteral("nav_a"))) {
                    return true;
                }
            }
            return false;
        }, 5000));
        QTest::qWait(300);
        QCOMPARE(Storage::instance().visitCount(), 0);
        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));

        const int kidsSoni = int(km.history().size());
        {
            BrowserWindow w(false);
            w.show();
            BrowserTab* t = w.addTab(QUrl(QStringLiteral("http://kids-ok.test/nav_b.html")));
            QVERIFY(test::waitFor([&] { return t->title() == QStringLiteral("Sahifa B"); }, 8000));
            QVERIFY(test::waitFor([] { return Storage::instance().visitCount() > 0; }, 5000));
        }
        QCOMPARE(int(km.history().size()), kidsSoni);
        for (const KidsVisit& v : km.history()) {
            QVERIFY(!v.url.toString().contains(QStringLiteral("nav_b")));
        }
        km.clearHistory();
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

    // Sozlamalar paneli tor: hech bir qator (shu jumladan Robin Kids qismi) o'ngdan kesilmasligi kerak.
    void sozlamalarSigadi()
    {
        auto* w = new BrowserWindow(false);
        w->addTab();
        w->resize(1440, 900);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        w->openPanel(QStringLiteral("settings"));
        KidsSettings* ks = nullptr;
        QVERIFY(test::waitFor([&] {
            ks = w->findChild<KidsSettings*>();
            return ks && ks->isVisible();
        }));
        QScrollArea* area = nullptr;
        for (QWidget* p = ks; p && !area; p = p->parentWidget()) {
            area = qobject_cast<QScrollArea*>(p);
        }
        QVERIFY(area && area->widget());
        QTest::qWait(200);
        const int vw = area->viewport()->width();
        QVERIFY2(area->widget()->minimumSizeHint().width() <= vw,
                 qPrintable(QStringLiteral("%1 > %2").arg(area->widget()->minimumSizeHint().width()).arg(vw)));
        QVERIFY(area->widget()->width() <= vw);
        delete w;
    }

    // X bilan yopilsa butun dastur yopiladi; keyingi ochilishda yana bolalar bo'limi.
    // I03: katta shrift (150%), tor/past oyna, uzun nomlar va klaviatura bilan boshqarish.
    void kichikOynaVaKattaShrift()
    {
        KidsMode& km = KidsMode::instance();
        const QString uzun = QStringLiteral("juda-uzun-nomli-bolalar-sayti-misol-uchun.test");
        QVERIFY(!km.addSite(uzun).isEmpty());
        kidstheme::setTextScaleOverride(1.5);

        KidsWindow* k = KidsWindow::enter();
        QVERIFY(k);
        QVERIFY(QTest::qWaitForWindowExposed(k));
        // Eng kichik o'lcham 1366×768 ekranga 150% masshtabda ham sig'adi.
        QVERIFY(k->minimumWidth() <= 720 && k->minimumHeight() <= 440);
        k->resize(720, 440);
        QTest::qWait(150);

        // Yuqori panel: chiqish tugmasi to'liq ko'rinadi.
        auto* exit = k->findChild<QPushButton*>(QStringLiteral("KidsExit"));
        QVERIFY(exit && exit->isVisible());
        const QRect exitR(exit->mapTo(k, QPoint(0, 0)), exit->size());
        QVERIFY2(exitR.right() <= k->width(), qPrintable(QStringLiteral("chiqish: %1").arg(exitR.right())));
        // Tugma matni qirqilmaydi: kerak bo'lsa qisqa «Chiqish», to'liq nomi ekran o'quvchida.
        QVERIFY2(exit->width() >= exit->sizeHint().width(), qPrintable(exit->text()));
        QCOMPARE(exit->accessibleName(), QStringLiteral("Robin Kids'dan chiqish"));
        auto* name = k->findChild<QLabel*>(QStringLiteral("KidsName"));
        QVERIFY(name);
        QVERIFY(!name->isVisible() || name->width() >= name->sizeHint().width());

        KidsHome* home = k->home();
        const QList<KidsTile*> tiles = home->tiles();
        QVERIFY(tiles.size() >= 2);
        // Plitkalar shrift bilan birga kattalashdi va oynadan chiqmaydi.
        QCOMPARE(tiles.first()->height(), qRound(176 * 1.5));
        for (KidsTile* t : tiles) {
            const QPoint tl = t->mapTo(home, QPoint(0, 0));
            QVERIFY2(tl.x() >= 0 && tl.x() + t->width() <= home->width(),
                     qPrintable(t->text() + QStringLiteral(" x=%1").arg(tl.x())));
            // Izoh ko'pi bilan ikki qator; to'liq ma'no maslahat va ekran o'quvchida bor.
            QVERIFY(!t->shownAbout().isEmpty());
            QVERIFY(t->shownAbout().count(QLatin1Char('\n')) <= 1);
            QCOMPARE(t->accessibleName(), t->text());
            QVERIFY(t->toolTip().contains(t->about()) && t->toolTip().contains(t->domain()));
            QVERIFY(t->accessibleDescription().contains(t->domain()));
        }
        // Qidiruv va salomlashish qatordan chiqmaydi.
        QLineEdit* search = home->searchBox();
        if (search->isVisible()) {
            const QPoint sp = search->mapTo(home, QPoint(0, 0));
            QVERIFY(sp.x() >= 0 && sp.x() + search->width() <= home->width());
        }
        auto* hello = home->findChild<QLabel*>(QStringLiteral("KidsHello"));
        QVERIFY(hello && hello->wordWrap());
        QVERIFY(hello->mapTo(home, QPoint(0, 0)).x() + hello->width() <= home->width());

        // Klaviatura: strelka keyingi plitkaga o'tadi, Enter saytni ochadi.
        k->activateWindow();
        tiles.first()->setFocus(Qt::TabFocusReason);
        QVERIFY(test::waitFor([&] { return tiles.first()->hasFocus(); }, 3000));
        QTest::keyClick(tiles.first(), Qt::Key_Down);
        KidsTile* second = qobject_cast<KidsTile*>(QApplication::focusWidget());
        QVERIFY2(second && second != tiles.first(), "strelka bilan o'tilmadi");
        QTest::keyClick(second, Qt::Key_Up);
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(tiles.first()));
        QSignalSpy opened(home, &KidsHome::openUrl);
        QTest::keyClick(tiles.first(), Qt::Key_Return);
        QVERIFY(test::waitFor([&] { return opened.count() == 1; }, 3000));
        QCOMPARE(opened.first().first().toUrl(), tiles.first()->url());
        k->goHome();

        KidsWindow::leave();
        QVERIFY(test::waitFor([] { return KidsWindow::current() == nullptr; }));
        km.removeSite(uzun);

        // Xabar sahifasi tor va past oynada: tugmalar ustma-ust, hammasi sig'adi.
        KidsNotice n;
        n.setStyleSheet(kidstheme::styleSheet());
        n.resize(460, 420);
        n.showBlocked(QUrl(QStringLiteral("http://begona.test/")));
        n.show();
        QVERIFY(QTest::qWaitForWindowExposed(&n));
        QVERIFY(n.accessibleDescription().contains(n.titleText()));
        const auto buttons = n.findChildren<QPushButton*>();
        QCOMPARE(buttons.size(), 2);
        for (QPushButton* b : buttons) {
            QVERIFY(b->isVisible());
            QVERIFY(!b->accessibleName().isEmpty());
            const QPoint bp = b->mapTo(&n, QPoint(0, 0));
            QVERIFY2(bp.x() >= 0 && bp.x() + b->width() <= n.width(), qPrintable(b->text()));
            QVERIFY(b->height() >= b->sizeHint().height()); // siqilmagan (kerak bo'lsa aylantiriladi)
        }
        QVERIFY(buttons[0]->y() != buttons[1]->y()); // ustma-ust
        for (QLabel* lbl : n.findChildren<QLabel*>()) {
            if (lbl->isVisible() && lbl->wordWrap()) {
                QVERIFY2(lbl->height() >= lbl->heightForWidth(lbl->width()), qPrintable(lbl->text()));
            }
        }
        n.showTimeUp();
        for (QPushButton* b : buttons) {
            QVERIFY(!b->isVisible());
        }
        kidstheme::setTextScaleOverride(0);
    }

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
