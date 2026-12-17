// Brauzer integratsiya sinovlari: haqiqiy WebEngine sahifalari bilan.
// Internetga chiqilmaydi: sinov ichidagi kichik HTTP server (proksi sifatida) tests/gui/pages
// papkasidagi sahifalarni beradi. Profil — vaqtinchalik papka.
#include "AppInit.h"
#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "NavigationController.h"
#include "SessionStore.h"
#include "Settings.h"
#include "Storage.h"
#include "TestSupport.h"
#include "CommandPalette.h"
#include "DownloadManager.h"
#include "Panels.h"
#include "ProfileManager.h"
#include "Sidebar.h"
#include "Theme.h"
#include "Toolbar.h"
#include "MemoryCapture.h"
#include "MemoryPanel.h"
#include "MemoryStore.h"
#include "MemoryText.h"

#include <QAbstractButton>
#include <QApplication>
#include <QTimer>
#include <QDir>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QTcpServer>
#include <QTcpSocket>
#include <QDateTime>
#include <QTest>
#include <QWebEnginePage>
#include <QBuffer>
#include <QNetworkProxy>
#include <QPainter>
#include <QPdfWriter>
#include <QSignalSpy>

using namespace robin;

namespace {

// Juda oddiy HTTP javob beruvchi: so'rov qatoridagi yo'l bo'yicha fayl qaytaradi.
// Brauzer proksi orqali yuborgani uchun so'rov qatorida to'liq manzil keladi.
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

    void addFile(const QString& path, const QByteArray& body) { extra_.insert(path, body); }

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
        const QByteArray method = line.value(0);
        QUrl url(QString::fromLatin1(line.value(1)));
        QString path = url.path();
        if (path.isEmpty() || path == QLatin1String("/")) {
            path = url.host().endsWith(QLatin1String("youtube.com")) ? QStringLiteral("/youtube.html")
                                                                     : QStringLiteral("/article.html");
        }
        if (path == QLatin1String("/sekin.bin")) {
            // Sekin yuklama: sarlavha va birinchi bo'lak yuboriladi, qolgani hech qachon kelmaydi.
            // Ulanish ochiq qoladi — yuklamani bekor qilish sinovi uchun.
            s->write("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
                     "Content-Disposition: attachment; filename=\"sekin.bin\"\r\n"
                     "Content-Length: 50000000\r\n\r\n");
            s->write(QByteArray(64 * 1024, 'r'));
            buf_.remove(s);
            return;
        }
        QByteArray body;
        QByteArray status = "200 OK";
        if (method == "POST") {
            body = "<!doctype html><meta charset=utf-8><title>Forma yuborildi</title><h1>Forma qabul qilindi</h1>";
        } else if (extra_.contains(path)) {
            body = extra_.value(path);
        } else {
            QFile f(dir_ + path);
            if (path.contains(QLatin1String("..")) || !f.open(QIODevice::ReadOnly)) {
                status = "404 Not Found";
                body = "<!doctype html><title>404</title>yo'q";
            } else {
                body = f.readAll();
            }
        }
        QByteArray type = "text/html; charset=utf-8";
        if (path.endsWith(QLatin1String(".vtt"))) {
            type = "text/vtt; charset=utf-8";
        } else if (path.endsWith(QLatin1String(".pdf"))) {
            type = "application/pdf";
        }
        s->write("HTTP/1.1 " + status + "\r\nContent-Type: " + type + "\r\nContent-Length: "
                 + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
        s->disconnectFromHost();
        buf_.remove(s);
    }

    QString dir_;
    QHash<QTcpSocket*, QByteArray> buf_;
    QHash<QString, QByteArray> extra_;
};

PageServer* g_server = nullptr;

QUrl page(const QString& file, const QString& host = QStringLiteral("ensiklopediya.test"))
{
    return QUrl(QStringLiteral("http://%1/%2").arg(host, file));
}

bool loaded(BrowserTab* t, const QString& title)
{
    return test::waitFor([&] { return !t->isLoading() && t->view() && t->view()->page()->title() == title; });
}

QVariant js(BrowserTab* t, const QString& code)
{
    QVariant out;
    bool done = false;
    t->view()->page()->runJavaScript(code, [&](const QVariant& v) {
        out = v;
        done = true;
    });
    test::waitFor([&] { return done; }, 5000);
    return out;
}

int indexOf(const BrowserWindow& w, const BrowserTab* t)
{
    for (int i = 0; i < w.tabCount(); ++i) {
        if (w.tabAt(i) == t) {
            return i;
        }
    }
    return -1;
}

QStringList urls(const NavigationController* nav)
{
    QStringList l;
    for (const auto& e : nav->entries()) {
        l << QUrl(e.url).path();
    }
    return l;
}

// Xotira sinovlari uchun: sahifa ochiladi va eslab qolinishi (yoki rad etilishi) kutiladi.
struct Captured {
    bool ok = false;
    int chunks = 0;
    QString error;
};

Captured waitCapture(BrowserWindow& w, BrowserTab* t, int timeout = 15000)
{
    Captured c;
    QMetaObject::Connection con = QObject::connect(&w, &BrowserWindow::memoryCaptured, &w,
        [&](BrowserTab* tab, int chunks, const QString& error) {
            if (tab == t) {
                c.ok = true;
                c.chunks = chunks;
                c.error = error;
            }
        });
    test::waitFor([&] { return c.ok; }, timeout);
    QObject::disconnect(con);
    return c;
}

bool hasHit(const QString& q, const QString& urlPart = {})
{
    for (const MemoryHit& h : MemoryStore::instance().search(q)) {
        if (urlPart.isEmpty() || h.url.contains(urlPart)) {
            return true;
        }
    }
    return false;
}

// Xotirada aynan shu ibora saqlanganmi (qidiruv «istalgan so'z» rejimiga o'tsa ham aldanmaymiz).
bool stored(const QString& phrase)
{
    for (const MemoryHit& h : MemoryStore::instance().search(phrase)) {
        if (h.body.contains(phrase, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

void prepareMemory()
{
    Settings::instance().setMemoryEnabled(true);
    MemoryStore& ms = MemoryStore::instance();
    if (!ms.isOpen()) {
        ms.open();
    }
    ms.clearAll();
    ms.allowSite(QStringLiteral("ensiklopediya.test"));
}

QByteArray makePdf()
{
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QPdfWriter pdf(&buf);
        pdf.setTitle(QStringLiteral("Kimyo darsi"));
        QPainter p(&pdf);
        p.drawText(QPointF(200, 400), QStringLiteral("Birinchi bet: suvning tarkibi haqida."));
        pdf.newPage();
        p.drawText(QPointF(200, 400), QStringLiteral("Ikkinchi bet: molekula massasini hisoblash usuli."));
    }
    return buf.data();
}

} // namespace

class BrowserTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QVERIFY(g_server && g_server->isListening());
        Settings::instance().setSaveSession(false);
    }

    void yangiVaraqYozuvQoshmaydi()
    {
        BrowserWindow w(false);
        BrowserTab* t = w.addTab();
        QVERIFY(t->isNewTab());
        QVERIFY(t->nav()->isEmpty());
        QVERIFY(!t->nav()->canBack());
        w.show();
        t->load(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        QCOMPARE(t->nav()->entries().size(), 1);   // yangi varaq tarixga kirmadi
        QVERIFY(!t->nav()->canBack());
    }

    // Talabdagi asosiy integratsiya: A→B→C, orqaga B, D ochiladi ⇒ A↔B↔D, oldinga yo'q,
    // tashriflar jurnalida C qoladi, ikkinchi varaq tarixi o'zgarmaydi.
    void abcOrqagaD()
    {
        Storage::instance().clearVisits();
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        BrowserTab* ikkinchi = w.addTab(page(QStringLiteral("page2.html")), false);
        w.setCurrent(indexOf(w, t));

        t->load(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));
        t->load(page(QStringLiteral("nav_c.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa C")));
        QCOMPARE(urls(t->nav()), QStringList({"/nav_a.html", "/nav_b.html", "/nav_c.html"}));

        t->back();
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));
        QVERIFY(t->nav()->canForward());
        t->load(page(QStringLiteral("nav_d.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa D")));

        QCOMPARE(urls(t->nav()), QStringList({"/nav_a.html", "/nav_b.html", "/nav_d.html"}));
        QCOMPARE(t->nav()->currentIndex(), 2);
        QVERIFY(!t->nav()->canForward());
        QVERIFY(t->nav()->canBack());

        // Jurnal: C tashrifi saqlanib qoladi (u varaq tarixidan chiqdi, lekin tashrif bo'lgan).
        bool cBor = false;
        for (const auto& v : Storage::instance().visits()) {
            cBor = cBor || v.url.endsWith(QLatin1String("/nav_c.html"));
        }
        QVERIFY(cBor);

        // Ikkinchi varaq — alohida tarix, o'zgarmagan.
        QVERIFY(test::waitFor([&] { return !ikkinchi->isDormant(); }, 2000) || true);
        QVERIFY(ikkinchi->nav()->entries().size() <= 1);
        QVERIFY(!ikkinchi->nav()->canBack());

        // Ikki marta orqaga, keyin oldinga — model va dvigatel mos.
        t->back();
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));
        t->back();
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        QVERIFY(!t->nav()->canBack());
        t->forward();
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));
        QCOMPARE(t->nav()->currentIndex(), 1);
    }

    void royxatdanTanlash()
    {
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        t->load(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));
        t->load(page(QStringLiteral("nav_c.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa C")));
        const auto orqa = t->nav()->backEntries(10);
        QCOMPARE(orqa.size(), 2);
        QCOMPARE(orqa.first().title, QStringLiteral("Sahifa B"));   // eng yaqini birinchi
        t->goToEntry(orqa.last().id);
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        QCOMPARE(t->nav()->forwardEntries(10).size(), 2);
    }

    void faqatKeraklisiIkkiMarta()
    {
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QString(), QStringLiteral("www.youtube.com")));
        QVERIFY(loaded(t, QStringLiteral("YouTube (mahalliy sinov nusxasi)")));
        const QString ko = QStringLiteral(
            "(function(){var e=document.querySelector('ytd-rich-grid-renderer');"
            "return e ? getComputedStyle(e).display : 'yoq';})()");
        const QString shorts = QStringLiteral(
            "getComputedStyle(document.querySelector('ytd-rich-shelf-renderer[is-shorts]')).display");
        const QString soni = QStringLiteral("document.querySelectorAll('*').length");
        const QString asl = js(t, ko).toString();
        const int aslSoni = js(t, soni).toInt();
        QVERIFY(asl != QLatin1String("none") && asl != QLatin1String("yoq"));

        for (int i = 0; i < 2; ++i) {
            w.toggleFocusMode();
            QVERIFY(test::waitFor([&] { return js(t, ko).toString() == QLatin1String("none"); }, 5000));
            QCOMPARE(js(t, shorts).toString(), QStringLiteral("none"));
            // Hech narsa o'chirilmaydi — faqat yashiriladi.
            QVERIFY(js(t, QStringLiteral("!!document.querySelector('ytd-rich-grid-renderer')")).toBool());
            w.toggleFocusMode();
            QVERIFY(test::waitFor([&] { return js(t, ko).toString() == asl; }, 5000));
            QVERIFY(js(t, shorts).toString() != QLatin1String("none"));
        }
        // Sahifa qayta yuklanmagan: tarixda bitta yozuv, elementlar soni o'zgarmagan (uslub tegi bundan mustasno).
        QCOMPARE(t->nav()->entries().size(), 1);
        QVERIFY(std::abs(js(t, soni).toInt() - aslSoni) <= 2);
    }

    void qoidasizSaytdaSahifaOzgarmaydi()
    {
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("article.html")));
        QVERIFY(loaded(t, QStringLiteral("Robin qushi — Ensiklopediya (sinov sahifasi)")));
        const int oldin = js(t, QStringLiteral("document.querySelectorAll('*').length")).toInt();
        w.toggleFocusMode();   // qoida yo'q: oyna sozlash oynasini ko'rsatadi, sahifaga tegmaydi
        QTest::qWait(300);
        if (QWidget* p = QApplication::activePopupWidget()) {
            p->close();
        }
        QCOMPARE(js(t, QStringLiteral("document.querySelectorAll('*').length")).toInt(), oldin);
    }

    void varaqAmallari()
    {
        BrowserWindow w(false);
        w.show();
        BrowserTab* a = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
        BrowserTab* b = w.addTab(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(b, QStringLiteral("Sahifa B")));
        QCOMPARE(w.tabCount(), 2);

        // Yopish va qayta ochish
        w.closeTab(indexOf(w, b));
        QCOMPARE(w.tabCount(), 1);
        w.reopenClosedTab();
        QCOMPARE(w.tabCount(), 2);
        BrowserTab* qaytgan = w.currentTab();
        QVERIFY(loaded(qaytgan, QStringLiteral("Sahifa B")));

        // Ko'chirish
        w.moveTab(1, 0);
        QCOMPARE(w.tabAt(0), qaytgan);

        // Oxirgi varaq yopilsa — bo'sh yangi varaq qoladi
        w.closeTab(1);
        w.closeTab(0);
        QCOMPARE(w.tabCount(), 1);
        QVERIFY(w.tabAt(0)->isNewTab());
    }

    void xatoSahifasi()
    {
        BrowserWindow w(false);
        w.show();
        // Hech kim tinglamaydigan mahalliy port — ulanish rad etiladi.
        BrowserTab* t = w.addTab(QUrl(QStringLiteral("http://127.0.0.1:8799/")));
        QVERIFY(test::waitFor([&] { return t->hasError(); }));
        QCOMPARE(t->url(), QUrl(QStringLiteral("http://127.0.0.1:8799/")));
    }

    void mavzuAlmashadi()
    {
        Settings::instance().setTheme(QStringLiteral("light"));
        QVERIFY(!Theme::instance().palette().qorongi);
        Settings::instance().setTheme(QStringLiteral("dark"));
        QVERIFY(Theme::instance().palette().qorongi);
        Settings::instance().setTheme(QStringLiteral("system"));
    }

    // Talab: har bir tugma bosib ko'riladi. Menyu yoki dialog ochilsa, taymer uni yopadi.
    void barchaTugmalarniBosish()
    {
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        QTimer yopuvchi;
        yopuvchi.setInterval(150);
        connect(&yopuvchi, &QTimer::timeout, [] {
            if (QWidget* p = QApplication::activePopupWidget()) {
                p->close();
            }
            if (QWidget* m = QApplication::activeModalWidget()) {
                m->close();
            }
        });
        yopuvchi.start();
        int bosildi = 0;
        const QList<QWidget*> joylar = {w.sidebar(), w.toolbar()};
        for (QWidget* joy : joylar) {
            for (QAbstractButton* b : joy->findChildren<QAbstractButton*>()) {
                if (!b->isVisible() || !b->isEnabled()) {
                    continue;
                }
                QVERIFY2(!b->accessibleName().isEmpty() || !b->text().isEmpty() || !b->toolTip().isEmpty(),
                         qPrintable(QStringLiteral("nomsiz tugma: %1").arg(b->objectName())));
                QTest::mouseClick(b, Qt::LeftButton);
                QTest::qWait(60);
                ++bosildi;
                if (w.palette()->isVisible()) {
                    w.palette()->close();
                }
            }
        }
        yopuvchi.stop();
        QVERIFY(bosildi >= 10);
        QVERIFY(w.tabCount() >= 1);
    }

    // Talab: qisqa tugmalar veb-sahifa fokusda turganda ham ishlaydi.
    void klaviaturaVebFokusda()
    {
        BrowserWindow w(false);
        w.show();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        t->load(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));

        auto veb = [&]() -> QWidget* {
            BrowserTab* c = w.currentTab();
            QWidget* v = c->view();
            v->setFocus();
            QWidget* f = v->focusProxy() ? v->focusProxy() : v;
            f->setFocus();
            return f;
        };
        QWidget* f = veb();
        QVERIFY(test::waitFor([&] { return f->hasFocus(); }, 3000));

        QTest::keyClick(f, Qt::Key_Left, Qt::AltModifier);           // Alt+Left — orqaga
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        QTest::keyClick(veb(), Qt::Key_Right, Qt::AltModifier);      // Alt+Right — oldinga
        QVERIFY(loaded(t, QStringLiteral("Sahifa B")));
        QCOMPARE(t->nav()->entries().size(), 2);                     // orqaga/oldinga yozuv qo'shmaydi

        QTest::keyClick(veb(), Qt::Key_T, Qt::ControlModifier);      // Ctrl+T — yangi varaq
        QCOMPARE(w.tabCount(), 2);
        QTest::keyClick(QApplication::focusWidget() ? QApplication::focusWidget() : &w, Qt::Key_W,
                        Qt::ControlModifier);                         // Ctrl+W — yopish
        QCOMPARE(w.tabCount(), 1);
        QCOMPARE(w.currentTab(), t);

        QTest::keyClick(veb(), Qt::Key_H, Qt::ControlModifier);      // Ctrl+H — tarix paneli
        QCOMPARE(w.sidePanel()->current(), QStringLiteral("history"));
        QVERIFY(w.sidePanel()->isVisible());
        QTest::keyClick(QApplication::focusWidget() ? QApplication::focusWidget() : &w, Qt::Key_Escape);
        QVERIFY(test::waitFor([&] { return !w.sidePanel()->isVisible(); }, 3000));

        QTest::keyClick(veb(), Qt::Key_L, Qt::ControlModifier);      // Ctrl+L — manzil satri
        QVERIFY(test::waitFor([&] { return w.toolbar()->addressEdit()->hasFocus(); }, 3000));

        QTest::keyClick(veb(), Qt::Key_K, Qt::ControlModifier);      // Ctrl+K — buyruqlar paneli
        QVERIFY(test::waitFor([&] { return w.palette()->isVisible(); }, 3000));
        QTest::keyClick(QApplication::focusWidget() ? QApplication::focusWidget() : &w, Qt::Key_Escape);
        QVERIFY(test::waitFor([&] { return !w.palette()->isVisible(); }, 3000));
    }

    // Talab: yuklamani bekor qilish; yuklama varaq tarixini buzmaydi.
    void yuklamaBekorQilinadi()
    {
        QTemporaryDir papka;
        QVERIFY(papka.isValid());
        Settings::instance().setDownloadDir(papka.path());
        DownloadManager* dm = ProfileManager::instance().downloads(false);
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        const int oldin = dm->items().size();
        t->load(page(QStringLiteral("sekin.bin")));
        QVERIFY(test::waitFor([&] { return dm->activeCount() > 0; }));
        QCOMPARE(dm->items().size(), oldin + 1);
        const DownloadItem item = dm->items().first();
        QCOMPARE(item.fileName, QStringLiteral("sekin.bin"));
        QCOMPARE(QDir::cleanPath(item.directory), QDir::cleanPath(papka.path()));
        dm->cancel(item.id);
        QVERIFY(test::waitFor([&] { return dm->activeCount() == 0; }));
        QCOMPARE(dm->items().first().state, DownloadItem::State::BekorQilindi);
        // Yuklama yangi tarix yozuvi emas: varaq hali ham A da, oldinga yo'l yo'q.
        QCOMPARE(t->nav()->entries().size(), 1);
        QCOMPARE(t->view()->page()->title(), QStringLiteral("Sahifa A"));
        QVERIFY(!QFileInfo::exists(QDir(papka.path()).filePath(QStringLiteral("sekin.bin"))));
    }

    // Talab: 25 varaq — ro'yxat hammasini ko'rsatadi, almashish va yopish ishlaydi.
    void yigirmaBeshVaraq()
    {
        BrowserWindow w(false);
        w.resize(1440, 900);
        w.show();
        for (int i = 0; i < 25; ++i) {
            w.addTab(page(QStringLiteral("article.html"), QStringLiteral("sayt%1.test").arg(i)), false, false);
        }
        QCOMPARE(w.tabCount(), 25);
        QCOMPARE(w.sidebar()->tabs()->rowCount(), 25);
        w.setCurrent(24);
        QCOMPARE(w.currentTab(), w.tabAt(24));
        QVERIFY(test::waitFor([&] { return !w.currentTab()->isLoading(); }));
        for (int i = 24; i >= 0; --i) {
            w.closeTab(i);
        }
        QCOMPARE(w.tabCount(), 1);
        QVERIFY(w.tabAt(0)->isNewTab());
    }

    // Tejamkorlik: fondagi varaq uxlaydi, bosilganda o'sha joyidan (tarixi bilan) uyg'onadi;
    // formasida yozilgan matn bor varaq va ochiq varaq uxlatilmaydi.
    void varaqUxlaydiVaUygonadi()
    {
        BrowserWindow w(false);
        w.resize(1200, 800);
        w.show();
        BrowserTab* a = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
        a->load(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa B")));
        BrowserTab* f = w.addTab(page(QStringLiteral("form.html")));
        QVERIFY(loaded(f, QStringLiteral("Forma")));
        BrowserTab* joriy = w.addTab(page(QStringLiteral("page2.html")));
        QVERIFY(test::waitFor([&] { return !joriy->isLoading(); }));

        // Formaga foydalanuvchi sifatida yozamiz (haqiqiy klaviatura hodisalari).
        w.setCurrent(indexOf(w, f));
        QVERIFY(f->view());
        js(f, QStringLiteral("document.getElementById('matn').focus(); true"));
        QTest::qWait(100);
        QWidget* fp = f->view()->focusProxy() ? f->view()->focusProxy() : f->view();
        QTest::keyClicks(fp, QStringLiteral("salom"));
        QVERIFY(test::waitFor([&] {
            return js(f, QStringLiteral("document.getElementById('matn').value")).toString() == QLatin1String("salom");
        }));
        w.setCurrent(indexOf(w, joriy));

        const qint64 kelajak = QDateTime::currentMSecsSinceEpoch() + 3LL * 3600 * 1000;
        QCOMPARE(w.sleepIdleTabs(kelajak, true), 2);   // a va f nomzod; joriy — yo'q
        QVERIFY(test::waitFor([&] { return a->isDormant(); }, 5000));
        QTest::qWait(300);
        QVERIFY(!f->isDormant());          // yuborilmagan matn bor
        QVERIFY(!joriy->isDormant());      // ochiq turgan varaq
        QVERIFY(!a->view());               // sahifa xotiradan chiqdi
        QCOMPARE(a->title(), QStringLiteral("Sahifa B"));
        QCOMPARE(w.dormantCount(), 1);

        // Qo'lda: ochiq varaqni uxlatib bo'lmaydi.
        bool keldi = false;
        SleepVerdict hukm = SleepVerdict::Mumkin;
        w.sleepTab(joriy, true, kelajak, [&](SleepVerdict v) { keldi = true; hukm = v; });
        QVERIFY(keldi);
        QCOMPARE(int(hukm), int(SleepVerdict::Joriy));
        keldi = false;
        w.sleepTab(f, true, kelajak, [&](SleepVerdict v) { keldi = true; hukm = v; });
        QVERIFY(test::waitFor([&] { return keldi; }, 5000));
        QCOMPARE(int(hukm), int(SleepVerdict::SaqlanmaganMatn));
        // Forma yuborilgach — matn «saqlangan», endi uxlatsa bo'ladi.
        js(f, QStringLiteral("document.getElementById('f').dispatchEvent(new Event('submit', {cancelable:true})); true"));
        keldi = false;
        w.sleepTab(f, true, kelajak, [&](SleepVerdict v) { keldi = true; hukm = v; });
        QVERIFY(test::waitFor([&] { return keldi; }, 5000));
        QCOMPARE(int(hukm), int(SleepVerdict::Mumkin));
        QVERIFY(f->isDormant());

        // Uyg'otish: o'sha sahifa va orqaga tarix joyida.
        w.setCurrent(indexOf(w, a));
        QVERIFY(!a->isDormant());
        QVERIFY(loaded(a, QStringLiteral("Sahifa B")));
        QVERIFY(a->nav()->canBack());
        a->back();
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
    }

    void maxfiyOynaTarixYozmaydi()
    {
        Storage::instance().clearVisits();
        BrowserWindow w(true);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        QCOMPARE(Storage::instance().visitCount(), 0);
    }

    // ---------------------------------------------------------------- Brauzer xotirasi

    void xotiraOchiqBolsaHechNarsaYozilmaydi()
    {
        prepareMemory();
        Settings::instance().setMemoryEnabled(false);
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(!waitCapture(w, t, 1500).ok);
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
        Settings::instance().setMemoryEnabled(true);
    }

    void xotiraRuxsatsizSaytniOlmaydi()
    {
        prepareMemory();
        MemoryStore::instance().removeSite(QStringLiteral("ensiklopediya.test"));
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(!waitCapture(w, t, 1500).ok);
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
    }

    void xotiraSahifaMatniniOladi()
    {
        prepareMemory();
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        const Captured c = waitCapture(w, t);
        QVERIFY2(c.ok, "sahifa eslab qolinmadi");
        QVERIFY2(c.error.isEmpty(), qPrintable(c.error));
        QVERIFY(c.chunks > 3);
        QVERIFY(hasHit(QStringLiteral("interfeys ranglari kontrast"), QStringLiteral("memory_article")));
        QVERIFY(hasHit(QStringLiteral("tipografiya")));
        // Forma qiymati, tahrirlanadigan blok, yashirin matn, navigatsiya va pastki qism olinmaydi.
        QVERIFY(!stored(QStringLiteral("Formadagi maxfiy")));
        QVERIFY(!stored(QStringLiteral("Tahrirlanayotgan shaxsiy")));
        QVERIFY(!stored(QStringLiteral("Yashirin xatboshi")));
        QVERIFY(!stored(QStringLiteral("Navigatsiyadagi")));
        QVERIFY(!stored(QStringLiteral("mualliflik")));
        // Panelda qidirish
        MemoryPage panel(false);
        panel.reload();
        auto* search = panel.findChild<QLineEdit*>(QStringLiteral("MemorySearch"));
        QVERIFY(search);
        search->setText(QStringLiteral("kontrast"));
        QVERIFY(test::waitFor([&] { return panel.resultCount() == 1; }, 3000));
        search->setText(QStringLiteral("bunaqa so'z umuman yo'q"));
        QVERIFY(test::waitFor([&] { return panel.resultCount() == 0; }, 3000));
    }

    void xotiraParolSahifasiniOlmaydi()
    {
        prepareMemory();
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("kirish.html")));
        QVERIFY(loaded(t, QStringLiteral("Kirish")));
        const Captured c = waitCapture(w, t);
        QVERIFY(c.ok);
        QVERIFY(!c.error.isEmpty());
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
        // Kirish/to'lov manzillari umuman ruxsat etilmaydi.
        QVERIFY(!MemoryCapture::allowed(QUrl(QStringLiteral("https://login.ensiklopediya.test/")), false, true));
        QVERIFY(!MemoryCapture::allowed(page(QStringLiteral("account/login.html")), false, true));
    }

    void xotiraMaxfiyOynadaYozilmaydi()
    {
        prepareMemory();
        BrowserWindow w(true);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(!waitCapture(w, t, 1500).ok);
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
    }

    void xotiraJoygaQaytadi()
    {
        prepareMemory();
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.resize(1000, 700);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(waitCapture(w, t).ok);
        // O'qish chizig'i — ekranning yuqori uchdan biri: kerakli xatboshini o'sha yerga keltiramiz.
        js(t, QStringLiteral("var e=document.getElementById('maqsad');"
                             "window.scrollTo(0, e.getBoundingClientRect().top + scrollY - innerHeight*0.3 + 4); 1"));
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("window.scrollY")).toInt() > 300; }, 3000));
        bool saved = false;
        w.memoryCapture()->savePlace(t, [&] { saved = true; });
        QVERIFY(test::waitFor([&] { return saved; }, 5000));
        const QString clean = memtext::cleanUrl(t->url()).toString();
        const auto pl = MemoryStore::instance().place(clean);
        QVERIFY(pl.has_value());
        QVERIFY2(pl->anchor.contains(QStringLiteral("Interfeys ranglarini")), qPrintable(pl->anchor));

        // Boshiga qaytib, xotiradan ochamiz — o'sha xatboshiga qaytishi kerak.
        js(t, QStringLiteral("window.scrollTo(0,0); 1"));
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("window.scrollY")).toInt() == 0; }, 3000));
        MemoryTarget tg;
        tg.url = clean;
        tg.anchor = pl->anchor;
        tg.fraction = pl->fraction;
        QSignalSpy restored(&w, &BrowserWindow::memoryRestored);
        QCOMPARE(w.openMemoryTarget(tg, false), t);
        QVERIFY(test::waitFor([&] { return restored.count() == 1; }, 5000));
        QCOMPARE(restored.at(0).at(1).toBool(), true);
        QVERIFY(test::waitFor([&] {
            return js(t, QStringLiteral("(function(){var r=document.getElementById('maqsad').getBoundingClientRect();"
                                        "return r.top>=0 && r.bottom<=innerHeight;})()")).toBool();
        }, 3000));

        // Matn o'zgargan: eski joy topilmaydi, taxminiy joy (ulush) ochiladi va bu aytiladi.
        js(t, QStringLiteral("window.scrollTo(0,0); 1"));
        tg.anchor = QStringLiteral("Bu jumla sahifada endi umuman uchramaydi");
        tg.fraction = 0.5;
        QCOMPARE(w.openMemoryTarget(tg, false), t);
        QVERIFY(test::waitFor([&] { return restored.count() == 2; }, 5000));
        QCOMPARE(restored.at(1).at(1).toBool(), false);
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("window.scrollY")).toInt() > 300; }, 3000));
    }

    void xotiraBoshqaVaraqdaOchiladi()
    {
        prepareMemory();
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.resize(1000, 700);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(waitCapture(w, t).ok);
        const auto hits = MemoryStore::instance().search(QStringLiteral("kontrast"));
        QVERIFY(!hits.isEmpty());
        MemoryTarget tg;
        tg.url = hits.first().url;
        tg.anchor = hits.first().body.left(80);
        QSignalSpy restored(&w, &BrowserWindow::memoryRestored);
        const int before = w.tabCount();
        BrowserTab* n = w.openMemoryTarget(tg, true);
        QVERIFY(n && n != t);
        QCOMPARE(w.tabCount(), before + 1);
        QVERIFY(test::waitFor([&] { return restored.count() == 1; }, 10000));
        QCOMPARE(restored.at(0).at(1).toBool(), true);
        QVERIFY(js(n, QStringLiteral("window.scrollY")).toInt() > 300);
    }

    void xotiraVideoSubtitrlari()
    {
        prepareMemory();
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("video.html")));
        QVERIFY(loaded(t, QStringLiteral("Video dars")));
        const Captured c = waitCapture(w, t);
        QVERIFY(c.ok);
        QVERIFY2(c.error.isEmpty(), qPrintable(c.error));
        const auto hits = MemoryStore::instance().search(QStringLiteral("gradient"));
        QCOMPARE(hits.size(), 1);
        QCOMPARE(hits.first().kind, MemoryKind::Video);
        QCOMPARE(hits.first().loc, qint64(65));
    }

    void xotiraPdfBetlari()
    {
        prepareMemory();
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("dars.pdf")));
        QVERIFY(test::waitFor([&] { return !t->isLoading(); }, 10000));
        Captured c;
        w.memoryCapture()->capture(t, false, [&](int chunks, const QString& error) {
            c.ok = true;
            c.chunks = chunks;
            c.error = error;
        });
        QVERIFY(test::waitFor([&] { return c.ok; }, 10000));
        QVERIFY2(c.error.isEmpty(), qPrintable(c.error));
        const auto hits = MemoryStore::instance().search(QStringLiteral("molekula"));
        QCOMPARE(hits.size(), 1);
        QCOMPARE(hits.first().kind, MemoryKind::Pdf);
        QCOMPARE(hits.first().loc, qint64(2));
    }

    void xotiraIshGuruhi()
    {
        prepareMemory();
        BrowserWindow w(false);
        w.show();
        BrowserTab* a = w.addTab(page(QStringLiteral("nav_a.html")));
        BrowserTab* b = w.addTab(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
        QVERIFY(loaded(b, QStringLiteral("Sahifa B")));
        a->setGroup(QStringLiteral("Diplom ishi"));
        b->setGroup(QStringLiteral("Diplom ishi"));
        QCOMPARE(w.saveGroupToMemory(QStringLiteral("Diplom ishi")), 2);
        const auto groups = MemoryStore::instance().groups();
        QCOMPARE(groups.size(), 1);
        QCOMPARE(groups.first().tabs.size(), 2);

        BrowserWindow w2(false);
        w2.show();
        const int before = w2.tabCount();
        w2.restoreMemoryGroup(groups.first());
        QCOMPARE(w2.tabCount(), before + 2);
        BrowserTab* r = w2.tabAt(before);
        QCOMPARE(r->group(), QStringLiteral("Diplom ishi"));
        QVERIFY(loaded(r, QStringLiteral("Sahifa A")));
    }

    void xotiraTozalanadi()
    {
        prepareMemory();
        BrowserWindow w(false);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(waitCapture(w, t).ok);
        QVERIFY(MemoryStore::instance().pageCount() > 0);
        MemoryStore::instance().removeSite(QStringLiteral("ensiklopediya.test"));
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
        QVERIFY(!stored(QStringLiteral("kontrast")));
        Settings::instance().setMemoryEnabled(false);
    }
};

int main(int argc, char* argv[])
{
    test::tempProfile();
    PageServer* server = nullptr;
    // Sinov sahifalari proksi orqali keladi (127.0.0.1 o'zi to'g'ridan-to'g'ri qoladi).
    QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    prepareApplication();
    QApplication app(argc, argv);
    server = new PageServer(QStringLiteral(ROBIN_TEST_PAGES));
    if (!server->listen(QHostAddress::LocalHost, 0)) {
        qFatal("Sinov serveri ishga tushmadi");
    }
    g_server = server;
    server->addFile(QStringLiteral("/dars.pdf"), makePdf());
    // Xotira PDF'ni Qt tarmog'i orqali alohida yuklab oladi — u ham sinov serveridan o'tsin.
    QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), server->serverPort()));
    flags += " --proxy-server=http://127.0.0.1:" + QByteArray::number(server->serverPort());
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags.trimmed());
    initApplication(app);
    BrowserTest t;
    const int r = QTest::qExec(&t, argc, argv);
    shutdownApplication();
    delete server;
    return r;
}

#include "test_browser.moc"
