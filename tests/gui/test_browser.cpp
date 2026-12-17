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
#include "Graphics.h"
#include "ProcessStats.h"
#include <QComboBox>
#include <QPushButton>
#include "ProfileManager.h"
#include "Sidebar.h"
#include <QScrollArea>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include "Theme.h"
#include "Toolbar.h"
#include "MemoryCapture.h"
#include "MemoryPanel.h"
#include "MemoryStore.h"
#include "MemoryText.h"
#include "LiveChecker.h"
#include "LiveDialog.h"
#include "LivePicker.h"
#include "LiveStore.h"
#include "SiteDialogs.h"
#include "DictDialog.h"
#include "DictionaryPanel.h"
#include "DictionaryStore.h"
#include "SiteEditBar.h"
#include "SiteEditor.h"
#include "SiteStyleStore.h"
#include "Overlays.h"
#include "CaptureController.h"
#include "CaptureDialog.h"
#include "CaptureOverlay.h"
#include "OcrEngine.h"
#include "WebPage.h"
#include "FocusController.h"
#include "FocusPopup.h"
#include "DictHighlight.h"
#include "DictReview.h"
#include <QWebEngineScript>
#include "SettingsKit.h"
#include "SettingsPage.h"
#include "DesignPicker.h"
#include "NewTabPage.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

#include <QAbstractButton>
#include <QMouseEvent>
#include <QClipboard>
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
#include <QWebEngineScript>
#include <QBuffer>
#include <QNetworkProxy>
#include <QPainter>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QSignalSpy>
#include <QComboBox>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>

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
    void removeFile(const QString& path) { extra_.remove(path); }
    // Shu yo'lga HTTP holati (masalan "429 Too Many Requests") qaytariladi; bo'sh — oddiy.
    void setStatus(const QString& path, const QByteArray& status) { status_.insert(path, status); }
    int hits(const QString& path) const { return hits_.value(path); }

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
        hits_[path] += 1;
        if (!status_.value(path).isEmpty()) {
            status = status_.value(path);
            body = "<!doctype html><title>Cheklov</title>keyinroq";
        } else if (method == "POST") {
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
    QHash<QString, QByteArray> status_;
    QHash<QString, int> hits_;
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

// Robin'ning o'z dunyosida (ApplicationWorld) — sayt skriptlari ko'rmaydigan joyda.
QVariant appJs(BrowserTab* t, const QString& code)
{
    QVariant out;
    bool done = false;
    t->view()->page()->runJavaScript(code, QWebEngineScript::ApplicationWorld, [&](const QVariant& v) {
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

// Oyna yaratilishi bilan ulanadi: eslab qolish sahifa yuklanishi davomida (loaded() kutilayotganda)
// tugab qolsa ham natija yo'qolmaydi (tez kompyuterda shunday bo'ladi).
struct CaptureLog {
    explicit CaptureLog(BrowserWindow& w)
    {
        QObject::connect(&w, &BrowserWindow::memoryCaptured, &w, [this](BrowserTab* tab, int chunks, const QString& error) {
            Captured c;
            c.ok = true;
            c.chunks = chunks;
            c.error = error;
            got.insert(tab, c);
        });
    }
    QHash<BrowserTab*, Captured> got;
};

Captured waitCapture(CaptureLog& log, BrowserTab* t, int timeout = 15000)
{
    test::waitFor([&] { return log.got.contains(t); }, timeout);
    return log.got.take(t);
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

QString style(BrowserTab* t, const QString& id, const QString& prop)
{
    return js(t, QStringLiteral("(function(){var e=document.getElementById('%1');"
                                "return e?getComputedStyle(e)['%2']:'yo\\'q';})()").arg(id, prop)).toString();
}


// Lug'at sinovlari: sahifada elementning matnini belgilash (faqat oddiy matn uchun).
void selectText(BrowserTab* t, const QString& id)
{
    js(t, QStringLiteral("(function(){var e=document.getElementById('%1');var r=document.createRange();"
                         "r.selectNodeContents(e);var s=getSelection();s.removeAllRanges();s.addRange(r);})()")
              .arg(id));
}

DictDialog* waitDictDialog(BrowserWindow& w)
{
    DictDialog* d = nullptr;
    test::waitFor([&] {
        for (DictDialog* x : w.findChildren<DictDialog*>()) {
            if (x->isVisible()) {
                d = x;
            }
        }
        return d != nullptr;
    });
    return d;
}

SiteEditor* openEditor(BrowserWindow& w, BrowserTab* t)
{
    w.startSiteEdit();
    SiteEditor* ed = w.siteEditor();
    if (!ed) {
        return nullptr;
    }
    if (!test::waitFor([&] { return js(t, QStringLiteral("!!document.querySelector('[data-robin-ss-ui]')")).toBool(); })) {
        return nullptr;
    }
    return ed;
}


// ---------------------------------------------------------------- B/6 yordamchilari
// Sahifa elementining qatlamdagi to'rtburchagi (CSS → qatlam koordinatasi).
static QRect elRect(BrowserWindow& w, BrowserTab* t, const QString& sel)
{
    const QVariant v = js(t, QStringLiteral("(function(){var r=document.querySelector('%1').getBoundingClientRect();"
                                            "return [r.left,r.top,r.width,r.height].join(',');})()").arg(sel));
    const QStringList p = v.toString().split(QLatin1Char(','));
    if (p.size() != 4) {
        return {};
    }
    const qreal z = t->page()->zoomFactor();
    const QPoint o = t->view()->mapTo(w.captureController()->overlay()->parentWidget(), QPoint(0, 0));
    return QRectF(o.x() + p[0].toDouble() * z, o.y() + p[1].toDouble() * z, p[2].toDouble() * z, p[3].toDouble() * z)
        .toAlignedRect();
}
static void sendMouse(QWidget* wdg, QEvent::Type type, const QPoint& pos, Qt::MouseButtons buttons)
{
    QMouseEvent e(type, QPointF(pos), wdg->mapToGlobal(QPointF(pos)), Qt::LeftButton, buttons, Qt::NoModifier);
    QApplication::sendEvent(wdg, &e);
}
static void dragOverlay(QWidget* ov, const QPoint& a, const QPoint& b)
{
    sendMouse(ov, QEvent::MouseButtonPress, a, Qt::LeftButton);
    sendMouse(ov, QEvent::MouseMove, (a + b) / 2, Qt::LeftButton);
    sendMouse(ov, QEvent::MouseMove, b, Qt::LeftButton);
    sendMouse(ov, QEvent::MouseButtonRelease, b, Qt::NoButton);
}
// Hudud sahifasini ochadi va Alt+C rejimini boshlaydi.
static BrowserTab* openCapture(BrowserWindow& w)
{
    w.resize(1100, 760);
    w.show();
    BrowserTab* t = w.addTab(page(QStringLiteral("hudud.html")));
    if (!loaded(t, QStringLiteral("Hudud sinovi"))) {
        return nullptr;
    }
    QTest::qWait(400);
    w.startCapture();
    return w.captureController()->isActive() ? t : nullptr;
}
static CaptureDialog* captureRegion(BrowserWindow& w, const QRect& r)
{
    dragOverlay(w.captureController()->overlay(), r.topLeft(), r.bottomRight());
    CaptureDialog* d = nullptr;
    test::waitFor([&] { return (d = w.findChild<CaptureDialog*>()) != nullptr; }, 8000);
    return d;
}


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

    void robinFocusIkkiMarta()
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

    // Silliq aylantirish standart o'chiq (sekin kompyuterda qotirmasin), sozlamadan darhol yoqiladi.
    void silliqAylantirishSozlamasi()
    {
        QWebEngineProfile* p = ProfileManager::instance().profile(false);
        QCOMPARE(Settings::instance().smoothScroll(), false);
        QCOMPARE(p->settings()->testAttribute(QWebEngineSettings::ScrollAnimatorEnabled), false);
        Settings::instance().setSmoothScroll(true);
        QCOMPARE(p->settings()->testAttribute(QWebEngineSettings::ScrollAnimatorEnabled), true);
        Settings::instance().setSmoothScroll(false);
        QCOMPARE(p->settings()->testAttribute(QWebEngineSettings::ScrollAnimatorEnabled), false);
    }

    // Manzil satriga chrome://gpu yozilsa — qidiruv emas, brauzerning video karta sahifasi ochiladi.
    void chromeGpuOchiladi()
    {
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(t, QStringLiteral("Sahifa A")));
        QLineEdit* e = w.toolbar()->addressEdit();
        e->setFocus();
        e->setText(QStringLiteral("chrome://gpu"));
        QTest::keyClick(e, Qt::Key_Return);
        BrowserTab* c = w.currentTab();
        QVERIFY(test::waitFor([&] { return c->page() && c->page()->url().scheme() == QLatin1String("chrome"); }, 10000));
        QCOMPARE(c->page()->url().host(), QStringLiteral("gpu"));
        QVERIFY(test::waitFor([&] { return !c->isLoading(); }, 15000));
        QVERIFY(!c->page()->url().toString().contains(QLatin1String("google")));
    }

    // Video karta rejimlari: avtomatik rejim Chromium ro'yxatiga qaramay GPU'ni yoqadi,
    // oldingi urinish muvaffaqiyatsiz bo'lsa — majburlamaydi; «o'chiq» faqat protsessor.
    void videoKartaRejasi()
    {
        using namespace robin::graphics;
        const Plan a = plan(Mode::Avtomatik, false);
        QVERIFY(a.chromiumFlags.contains(QStringLiteral("--ignore-gpu-blocklist")));
        QVERIFY(a.chromiumFlags.contains(QStringLiteral("--enable-gpu-rasterization")));
        QVERIFY(a.needsProbe);
        QVERIFY(!a.openGL);
        const Plan af = plan(Mode::Avtomatik, true);
        QVERIFY(af.chromiumFlags.isEmpty());
        QVERIFY(!af.needsProbe);
        const Plan g = plan(Mode::OpenGL, false);
        QVERIFY(g.openGL);
        QVERIFY(g.chromiumFlags.contains(QStringLiteral("--ignore-gpu-blocklist")));
        const Plan o = plan(Mode::Ochiq, false);
        QVERIFY(o.chromiumFlags.contains(QStringLiteral("--disable-gpu")));
        QVERIFY(!o.needsProbe);
        for (Mode m : {Mode::Avtomatik, Mode::OpenGL, Mode::Ochiq}) {
            QCOMPARE(modeFromKey(keyOf(m)), m);
        }
        QCOMPARE(modeFromKey(QStringLiteral("bilmayman")), Mode::Avtomatik);
        // Sinov dasturi ham Robin kabi ishga tushdi: bayroqlar Chromium'ga yetgan.
        QVERIFY(qgetenv("QTWEBENGINE_CHROMIUM_FLAGS").contains("--ignore-gpu-blocklist"));
    }

    // Rejim tanlansa, «zaxira yo'l» holati tozalanadi va Sozlamalarda tanlov ko'rinadi.
    void videoKartaSozlamasi()
    {
        Settings& s = Settings::instance();
        QCOMPARE(s.graphicsMode(), QStringLiteral("auto"));
        s.setGraphicsFallback(true);
        s.setGraphicsMode(QStringLiteral("opengl"));
        QCOMPARE(s.graphicsFallback(), false);
        s.setGraphicsMode(QStringLiteral("auto"));

        BrowserWindow w(false);
        w.show();
        w.openPanel(QStringLiteral("settings"));
        auto* combo = w.findChild<QComboBox*>(QStringLiteral("GraphicsMode"));
        QVERIFY(combo);
        QCOMPARE(combo->count(), 3);
        QCOMPARE(combo->currentData().toString(), QStringLiteral("auto"));
        QVERIFY(w.findChild<QPushButton*>(QStringLiteral("GraphicsStatusButton")));
        auto* low = w.findChild<QCheckBox*>(QStringLiteral("LowMemorySleep"));
        QVERIFY(low);
        QVERIFY(low->isChecked());
        // Kompyuter xotirasi o'lchanadi (Linux va Windows).
        const int load = ProcessStats::systemMemoryLoad();
        QVERIFY2(load >= 0 && load <= 100, qPrintable(QString::number(load)));
    }

    // Uxlatish o'chiq bo'lsa ham, xotira tugay boshlaganda faqat eski fon varaqlari uxlaydi.
    void xotiraKamdaUxlatish()
    {
        Settings& s = Settings::instance();
        s.setTabSleepEnabled(false);
        BrowserWindow w(false);
        w.show();
        BrowserTab* a = w.addTab(page(QStringLiteral("nav_a.html")));
        QVERIFY(loaded(a, QStringLiteral("Sahifa A")));
        BrowserTab* b = w.addTab(page(QStringLiteral("nav_b.html")));
        QVERIFY(loaded(b, QStringLiteral("Sahifa B")));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const bool kam = ProcessStats::systemMemoryLoad() >= BrowserWindow::kLowMemoryLoad;
        // 10 daqiqa: hech qachon uxlamaydi.
        QCOMPARE(w.sleepIdleTabs(now + 10LL * 60 * 1000), 0);
        // 2 soat: faqat xotira haqiqatan kam bo'lsa.
        QCOMPARE(w.sleepIdleTabs(now + 120LL * 60 * 1000), kam ? 1 : 0);
        s.setLowMemorySleep(false);
        QCOMPARE(w.sleepIdleTabs(now + 120LL * 60 * 1000), 0);
        s.setLowMemorySleep(true);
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
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(!waitCapture(cap, t, 1500).ok);
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
        Settings::instance().setMemoryEnabled(true);
    }

    void xotiraRuxsatsizSaytniOlmaydi()
    {
        prepareMemory();
        MemoryStore::instance().removeSite(QStringLiteral("ensiklopediya.test"));
        BrowserWindow w(false);
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(!waitCapture(cap, t, 1500).ok);
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
    }

    void xotiraSahifaMatniniOladi()
    {
        prepareMemory();
        BrowserWindow w(false);
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        const Captured c = waitCapture(cap, t);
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
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("kirish.html")));
        QVERIFY(loaded(t, QStringLiteral("Kirish")));
        const Captured c = waitCapture(cap, t);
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
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(!waitCapture(cap, t, 1500).ok);
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
    }

    void xotiraJoygaQaytadi()
    {
        prepareMemory();
        BrowserWindow w(false);
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.resize(1000, 700);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(waitCapture(cap, t).ok);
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
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.resize(1000, 700);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(waitCapture(cap, t).ok);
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
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("video.html")));
        QVERIFY(loaded(t, QStringLiteral("Video dars")));
        const Captured c = waitCapture(cap, t);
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
        CaptureLog cap(w);
        w.setMemoryCaptureDelay(0);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("memory_article.html")));
        QVERIFY(loaded(t, QStringLiteral("Dizayn qo'llanmasi")));
        QVERIFY(waitCapture(cap, t).ok);
        QVERIFY(MemoryStore::instance().pageCount() > 0);
        MemoryStore::instance().removeSite(QStringLiteral("ensiklopediya.test"));
        QCOMPARE(MemoryStore::instance().pageCount(), 0);
        QVERIFY(!stored(QStringLiteral("kontrast")));
        Settings::instance().setMemoryEnabled(false);
    }

    // ---- Jonli bosh sahifa ----

    // Sahifadagi sonni tanlash → qo'shish oynasi → saqlash: yozuv to'g'ri turda va qiymatda.
    void jonliQiymatniTanlashVaQoshish()
    {
        LiveStore::instance().clear();
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("live.html")));
        QVERIFY(loaded(t, QStringLiteral("Valyuta kurslari")));
        w.startLivePick();
        QVERIFY(w.livePicker());
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("!!document.querySelector('[data-robin-live]')")).toBool(); }));
        // Forma maydoni rad etiladi, rejim davom etadi.
        js(t, QStringLiteral("document.querySelector('input').click()"));
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("Forma maydoni")); }));
        QVERIFY(w.livePicker());
        js(t, QStringLiteral("document.getElementById('kurs').click()"));
        LiveDialog* dlg = nullptr;
        QVERIFY(test::waitFor([&] { return (dlg = w.findChild<LiveDialog*>()) != nullptr; }));
        QVERIFY(dlg->findChild<QLabel*>(QStringLiteral("LivePreview"))->text().contains(QStringLiteral("12 650,50")));
        QVERIFY(dlg->findChild<QLabel*>(QStringLiteral("LiveConsent")));
        // Belgi sahifadan olib tashlangan.
        QVERIFY(test::waitFor([&] { return !js(t, QStringLiteral("!!document.querySelector('[data-robin-live]')")).toBool(); }));
        auto* iv = dlg->findChild<QComboBox*>(QStringLiteral("LiveInterval"));
        iv->setCurrentIndex(iv->findData(30));
        dlg->findChild<QCheckBox*>(QStringLiteral("LiveThresholdOn"))->setChecked(true);
        dlg->findChild<QDoubleSpinBox*>(QStringLiteral("LiveThreshold"))->setValue(12000);
        dlg->findChild<QPushButton*>(QStringLiteral("Primary"))->click();
        QVERIFY(test::waitFor([&] { return LiveStore::instance().count() == 1; }));
        const LiveItem it = LiveStore::instance().items().first();
        QCOMPARE(it.kind, LiveKind::Son);
        QCOMPARE(it.value, QStringLiteral("12 650,50"));
        QCOMPARE(it.intervalMin, 30);
        QVERIFY(it.thresholdOn);
        QCOMPARE(it.threshold, 12000.0);
        QVERIFY(it.nextAt > QDateTime::currentDateTime().addSecs(25 * 60));
        LiveStore::instance().clear();
    }

    // Maxfiy oyna va kirish sahifasida tanlash rejimi boshlanmaydi.
    void jonliMaxfiyVaKirishRadEtiladi()
    {
        BrowserWindow m(true);
        m.show();
        BrowserTab* pt = m.addTab(page(QStringLiteral("live.html")));
        QVERIFY(loaded(pt, QStringLiteral("Valyuta kurslari")));
        m.startLivePick();
        QVERIFY(!m.livePicker());
        QVERIFY(m.findChild<Toast*>()->text().contains(QStringLiteral("Maxfiy")));

        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("kirish.html")));
        QVERIFY(loaded(t, QStringLiteral("Kirish")));
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("!!document.querySelector('h1')")).toBool(); }));
        // Parol maydoni bor sahifada hech narsa tanlanmaydi.
        w.startLivePick();
        QVERIFY(w.livePicker());
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("!!document.querySelector('[data-robin-live]')")).toBool(); }));
        js(t, QStringLiteral("document.querySelector('h1').click()"));
        QVERIFY2(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("parol")); }),
                 qPrintable(w.findChild<Toast*>()->text()));
        QVERIFY(!w.findChild<LiveDialog*>());
        w.livePicker()->cancel();
        QVERIFY(test::waitFor([&] { return !w.livePicker(); }));
        QVERIFY(!LivePicker::refusal(QUrl(QStringLiteral("https://bank.test/login")), false).isEmpty());
        QVERIFY(LivePicker::refusal(QUrl(QStringLiteral("file:///C:/a.html")), false).contains(QStringLiteral("internet")));
    }

    // Fon tekshiruvi: qiymat o'zgaradi → oldingisi saqlanadi, chegaradan o'tsa xabar keladi;
    // jadvalda o'zgargan kataklar soni aytiladi. Bitta sahifa bitta yuklashda tekshiriladi.
    void jonliTekshiruvOzgarishniTopadi()
    {
        LiveStore::instance().clear();
        const QByteArray asl = [] {
            QFile f(QStringLiteral(ROBIN_TEST_PAGES "/live.html"));
            f.open(QIODevice::ReadOnly);
            return f.readAll();
        }();
        g_server->addFile(QStringLiteral("/live_ozg.html"), asl);
        const QString url = page(QStringLiteral("live_ozg.html")).toString();
        LiveItem son;
        son.title = QStringLiteral("Dollar");
        son.url = url;
        son.selector = QStringLiteral(R"({"path":"#kurs","tag":"span","label":"prev:Dollar kursi"})");
        son.kind = LiveKind::Son;
        son.value = QStringLiteral("12 650,50");
        son.status = LiveStatus::Ok;
        son.thresholdOn = true;
        son.threshold = 12500;
        son.thresholdBelow = true;
        son.nextAt = QDateTime::currentDateTime().addSecs(3600);
        const qint64 idSon = LiveStore::instance().add(son);
        LiveItem jad;
        jad.title = QStringLiteral("Dars jadvali");
        jad.url = url;
        jad.selector = QStringLiteral(R"({"path":"#jadval","tag":"table","label":"","tablePath":"#jadval"})");
        jad.kind = LiveKind::Jadval;
        jad.value = QStringLiteral(R"([["Fan","Xona"],["Matematika","204"],["Fizika","310"]])");
        jad.status = LiveStatus::Ok;
        jad.notifyChange = true;
        jad.nextAt = QDateTime::currentDateTime().addSecs(3600);
        const qint64 idJad = LiveStore::instance().add(jad);
        QVERIFY(idSon > 0 && idJad > 0);

        QByteArray yangi = asl;
        yangi.replace("12 650,50", "12 480,00");
        yangi.replace("<td>310</td>", "<td>112</td>");
        g_server->addFile(QStringLiteral("/live_ozg.html"), yangi);
        const int oldin = g_server->hits(QStringLiteral("/live_ozg.html"));

        LiveChecker& lc = LiveChecker::instance();
        lc.setSettleMs(200);
        QSignalSpy checked(&lc, &LiveChecker::checked);
        QSignalSpy alerts(&lc, &LiveChecker::alert);
        lc.checkNow(idSon);
        lc.checkNow(idJad);
        QVERIFY(test::waitFor([&] { return checked.size() >= 2; }, 60000));
        const LiveItem s2 = *LiveStore::instance().item(idSon);
        QCOMPARE(s2.status, LiveStatus::Ok);
        QCOMPARE(s2.value, QStringLiteral("12 480,00"));
        QCOMPARE(s2.prevValue, QStringLiteral("12 650,50"));
        QVERIFY(s2.changedAt.isValid());
        QVERIFY(s2.nextAt > QDateTime::currentDateTime().addSecs(50 * 60));
        const LiveItem j2 = *LiveStore::instance().item(idJad);
        QCOMPARE(j2.status, LiveStatus::Ok);
        QVERIFY(j2.value.contains(QStringLiteral("112")));
        QVERIFY(test::waitFor([&] { return alerts.size() >= 2; }, 3000));
        QStringList texts;
        for (const auto& a : alerts) {
            texts << a.at(2).toString();
        }
        const QString all = texts.join(QLatin1Char('|')).simplified();
        QVERIFY2(all.contains(QStringLiteral("12 500 dan past")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("1 ta katak")), qPrintable(all));
        // Ikki qiymat bir sahifada — sahifa bir marta yuklangan.
        QCOMPARE(g_server->hits(QStringLiteral("/live_ozg.html")) - oldin, 1);
        g_server->removeFile(QStringLiteral("/live_ozg.html"));
        LiveStore::instance().clear();
    }

    // Sayt 429 qaytarsa: eski qiymat tegilmaydi, holat «xato», keyingi tekshiruv kamida 1 soatdan keyin.
    // Element topilmasa ham eski qiymat «yangi» deb ko'rsatilmaydi.
    void jonliXatodaEskiQiymatQoladi()
    {
        LiveStore::instance().clear();
        g_server->setStatus(QStringLiteral("/live429.html"), "429 Too Many Requests");
        LiveItem it;
        it.title = QStringLiteral("Narx");
        it.url = page(QStringLiteral("live429.html")).toString();
        it.selector = QStringLiteral(R"({"path":"#kurs","tag":"span","label":""})");
        it.kind = LiveKind::Son;
        it.value = QStringLiteral("100");
        it.status = LiveStatus::Ok;
        it.valueAt = QDateTime::currentDateTime().addSecs(-7200);
        const qint64 id = LiveStore::instance().add(it);
        LiveChecker& lc = LiveChecker::instance();
        lc.setSettleMs(200);
        QSignalSpy checked(&lc, &LiveChecker::checked);
        lc.checkNow(id);
        QVERIFY(test::waitFor([&] { return checked.size() >= 1; }, 60000));
        QCOMPARE(checked.first().at(1).toBool(), false);
        LiveItem x = *LiveStore::instance().item(id);
        QCOMPARE(x.status, LiveStatus::Xato);
        QCOMPARE(x.value, QStringLiteral("100"));
        QVERIFY2(x.error.contains(QStringLiteral("429")), qPrintable(x.error));
        QVERIFY(x.nextAt >= QDateTime::currentDateTime().addSecs(3500));
        QCOMPARE(x.valueAt.toSecsSinceEpoch(), it.valueAt.toSecsSinceEpoch());

        // Sahifa ochiladi, lekin element yo'q.
        g_server->setStatus(QStringLiteral("/live429.html"), {});
        g_server->addFile(QStringLiteral("/live429.html"),
                          "<!doctype html><meta charset=utf-8><title>Bo'sh</title><p>Hech narsa</p>");
        checked.clear();
        lc.checkNow(id);
        QVERIFY(test::waitFor([&] { return checked.size() >= 1; }, 60000));
        x = *LiveStore::instance().item(id);
        QCOMPARE(x.status, LiveStatus::Xato);
        QCOMPARE(x.value, QStringLiteral("100"));
        QCOMPARE(x.failCount, 2);
        g_server->removeFile(QStringLiteral("/live429.html"));
        LiveStore::instance().clear();
    }

    // ---- Saytni moslash ----

    // Element tanlash → yashirish, rang, ajratish, eslatma (matn sifatida) → ortga → saqlash;
    // qayta yuklanganda saqlangan ko'rinish o'zi qo'llanadi.
    void saytniMoslashAmallarVaSaqlash()
    {
        SiteStyleStore::instance().clearAll();
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("site.html")));
        QVERIFY(loaded(t, QStringLiteral("Moslash sinovi")));
        SiteEditor* ed = openEditor(w, t);
        QVERIFY(ed);
        QVERIFY(w.siteEditBar()->isVisible());
        // Tanlanmasdan amal — tushunarli xato.
        ed->hideSelected();
        QVERIFY(w.siteEditBar()->statusText().contains(QStringLiteral("Avval")));

        js(t, QStringLiteral("document.getElementById('reklama').click()"));
        QVERIFY(test::waitFor([&] { return ed->hasSelection(); }));
        QVERIFY(ed->selectionLabel().contains(QStringLiteral("Reklama")));
        auto barButton = [&](const QString& text) -> QPushButton* {
            for (QPushButton* b : w.siteEditBar()->findChildren<QPushButton*>()) {
                if (b->text() == text) {
                    return b;
                }
            }
            return nullptr;
        };
        QVERIFY(test::waitFor([&] { return barButton(QStringLiteral("Yashirish"))->isEnabled(); }));
        QVERIFY(w.siteEditBar()->findChild<QLabel*>(QStringLiteral("EditSelection"))->text().contains(QStringLiteral("yon blok")));
        barButton(QStringLiteral("Yashirish"))->click();
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("reklama"), QStringLiteral("display")) == QStringLiteral("none"); }));
        QVERIFY(ed->dirty());

        js(t, QStringLiteral("document.getElementById('matn').click()"));
        QVERIFY(test::waitFor([&] { return ed->selectionLabel().contains(QStringLiteral("Asosiy")); }));
        ed->colorSelected(QStringLiteral("#ffffff"), QStringLiteral("#203040"));
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("matn"), QStringLiteral("color")) == QStringLiteral("rgb(255, 255, 255)"); }));
        QCOMPARE(style(t, QStringLiteral("matn"), QStringLiteral("backgroundColor")), QStringLiteral("rgb(32, 48, 64)"));
        // Qayta rang — eski rang qoidasi almashtiriladi, yangisi qo'shilmaydi.
        ed->colorSelected(QStringLiteral("#c0392b"), QString());
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("matn"), QStringLiteral("color")) == QStringLiteral("rgb(192, 57, 43)"); }));
        QCOMPARE(ed->draft().size(), 2);

        js(t, QStringLiteral("document.getElementById('xatboshi').click()"));
        QVERIFY(test::waitFor([&] { return ed->selectionLabel().contains(QStringLiteral("birinchi")); }));
        ed->highlightSelected();
        QVERIFY(test::waitFor([&] {
            return js(t, QStringLiteral("document.getElementById('xatboshi').getAttribute('data-robin-ss')||''")).toString().contains(QLatin1Char('x'));
        }));
        // Eslatma faqat matn: skript ishlamaydi, element yaratilmaydi.
        ed->addBlock(QStringLiteral("note"), QStringLiteral("<script>window.__xss=1</script><b>Eslatma</b>"), false);
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("!!document.querySelector('[data-robin-ss-block=note]')")).toBool(); }));
        QCOMPARE(js(t, QStringLiteral("document.querySelector('[data-robin-ss-block=note]').textContent")).toString(),
                 QStringLiteral("<script>window.__xss=1</script><b>Eslatma</b>"));
        QCOMPARE(js(t, QStringLiteral("document.querySelector('[data-robin-ss-block=note]').children.length")).toInt(), 0);
        QCOMPARE(js(t, QStringLiteral("typeof window.__xss")).toString(), QStringLiteral("undefined"));
        QCOMPARE(js(t, QStringLiteral("document.getElementById('xatboshi').nextElementSibling.getAttribute('data-robin-ss-block')")).toString(),
                 QStringLiteral("note"));
        // Bo'sh eslatma qabul qilinmaydi.
        ed->addBlock(QStringLiteral("note"), QStringLiteral("   "), false);
        QVERIFY(w.siteEditBar()->statusText().contains(QStringLiteral("matn")));
        QCOMPARE(ed->draft().size(), 4);
        // Ortga: oxirgi amal qaytadi.
        barButton(QStringLiteral("Ortga"))->click();
        QVERIFY(test::waitFor([&] { return !js(t, QStringLiteral("!!document.querySelector('[data-robin-ss-block=note]')")).toBool(); }));
        QCOMPARE(ed->draft().size(), 3);
        // Kattaroq blok: ota element tanlanadi.
        const QString oldingi = ed->selectionLabel();
        ed->selectParent();
        QVERIFY(test::waitFor([&] { return ed->selectionLabel() != oldingi; }));
        QVERIFY2(ed->selectionLabel().startsWith(QStringLiteral("maqola")), qPrintable(ed->selectionLabel()));
        ed->addBlock(QStringLiteral("heading"), QStringLiteral("Mening sarlavham"), true);
        QVERIFY(test::waitFor([&] {
            return js(t, QStringLiteral("(function(){var m=document.getElementById('maqola').previousElementSibling;"
                                        "return m?m.getAttribute('data-robin-ss-block')+'|'+m.textContent:'';})()")).toString()
                == QStringLiteral("heading|Mening sarlavham");
        }));

        QCOMPARE(barButton(QStringLiteral("Qoidalar (4) ▾")) != nullptr, true);
        // Panel oyna ichiga sig'adi.
        QVERIFY(w.siteEditBar()->geometry().right() <= w.siteEditBar()->parentWidget()->width());
        barButton(QStringLiteral("Saqlash"))->click();
        QVERIFY(!ed->dirty());
        QVERIFY(barButton(QStringLiteral("Saqlangan")) && !barButton(QStringLiteral("Saqlangan"))->isEnabled());
        QCOMPARE(SiteStyleStore::instance().rules(QStringLiteral("ensiklopediya.test")).size(), 4);
        w.finishSiteEdit();
        QVERIFY(test::waitFor([&] { return !w.siteEditor(); }));
        QVERIFY(!w.siteEditBar()->isVisible());
        QVERIFY(test::waitFor([&] { return !js(t, QStringLiteral("!!document.querySelector('[data-robin-ss-ui]')")).toBool(); }));
        // Saqlangan ko'rinish qoladi.
        QCOMPARE(style(t, QStringLiteral("reklama"), QStringLiteral("display")), QStringLiteral("none"));

        // Yangi varaqda (va qayta yuklashda) ham o'zi qo'llanadi.
        BrowserTab* t2 = w.addTab(page(QStringLiteral("site.html")));
        QVERIFY(loaded(t2, QStringLiteral("Moslash sinovi")));
        QVERIFY(test::waitFor([&] { return style(t2, QStringLiteral("reklama"), QStringLiteral("display")) == QStringLiteral("none"); }));
        QCOMPARE(style(t2, QStringLiteral("matn"), QStringLiteral("color")), QStringLiteral("rgb(192, 57, 43)"));
        QVERIFY(test::waitFor([&] { return js(t2, QStringLiteral("!!document.querySelector('[data-robin-ss-block=heading]')")).toBool(); }));
        // Boshqa saytga tegmaydi.
        BrowserTab* t3 = w.addTab(page(QStringLiteral("site.html"), QStringLiteral("boshqa.test")));
        QVERIFY(loaded(t3, QStringLiteral("Moslash sinovi")));
        QVERIFY(test::waitFor([&] { return js(t3, QStringLiteral("!!window.document.body")).toBool(); }));
        QCOMPARE(style(t3, QStringLiteral("reklama"), QStringLiteral("display")), QStringLiteral("block"));
        SiteStyleStore::instance().clearAll();
    }

    // Saqlanmay yopilsa — sahifa saqlangan holiga qaytadi; yopishda so'raladi; Asliga qaytarish.
    void saytniMoslashSaqlamasdanYopish()
    {
        SiteStyleStore::instance().clearAll();
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("site.html")));
        QVERIFY(loaded(t, QStringLiteral("Moslash sinovi")));
        SiteEditor* ed = openEditor(w, t);
        QVERIFY(ed);
        js(t, QStringLiteral("document.getElementById('reklama').click()"));
        QVERIFY(test::waitFor([&] { return ed->hasSelection(); }));
        ed->hideSelected();
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("reklama"), QStringLiteral("display")) == QStringLiteral("none"); }));
        // Yopishda so'raladi: «Tahrirga qaytish» — hech narsa o'zgarmaydi.
        QTimer::singleShot(300, [] {
            for (QWidget* top : QApplication::topLevelWidgets()) {
                if (auto* mb = qobject_cast<QMessageBox*>(top); mb && mb->isVisible()) {
                    for (QAbstractButton* b : mb->buttons()) {
                        if (b->text() == QStringLiteral("Tahrirga qaytish")) {
                            b->click();
                        }
                    }
                }
            }
        });
        w.finishSiteEdit();
        QVERIFY(w.siteEditor());
        QVERIFY(ed->dirty());
        // Sahifa qayta yuklansa — tahrir davom etadi, saqlanmagan ko'rinish qaytadi.
        t->view()->reload();
        QVERIFY(test::waitFor([&] { return !t->isLoading(); }));
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("!!document.querySelector('[data-robin-ss-ui]')")).toBool(); }));
        QVERIFY(w.siteEditor());
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("reklama"), QStringLiteral("display")) == QStringLiteral("none"); }));
        // «Saqlamasdan yopish».
        QTimer::singleShot(300, [] {
            for (QWidget* top : QApplication::topLevelWidgets()) {
                if (auto* mb = qobject_cast<QMessageBox*>(top); mb && mb->isVisible()) {
                    for (QAbstractButton* b : mb->buttons()) {
                        if (b->text() == QStringLiteral("Saqlamasdan yopish")) {
                            b->click();
                        }
                    }
                }
            }
        });
        w.finishSiteEdit();
        QVERIFY(test::waitFor([&] { return !w.siteEditor(); }));
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("reklama"), QStringLiteral("display")) == QStringLiteral("block"); }));
        QVERIFY(SiteStyleStore::instance().rules(QStringLiteral("ensiklopediya.test")).isEmpty());

        // Saqlangan qoidalarni «Asliga qaytarish» bilan olib tashlash.
        SiteRule r;
        r.action = QStringLiteral("hide");
        r.selector = QStringLiteral("#reklama");
        SiteStyleStore::instance().setRules(QStringLiteral("ensiklopediya.test"), {r});
        t->view()->reload();
        QVERIFY(loaded(t, QStringLiteral("Moslash sinovi")));
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("reklama"), QStringLiteral("display")) == QStringLiteral("none"); }));
        ed = openEditor(w, t);
        QVERIFY(ed);
        QCOMPARE(ed->draft().size(), 1);
        ed->resetSite();
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("reklama"), QStringLiteral("display")) == QStringLiteral("block"); }));
        ed->save();
        QVERIFY(SiteStyleStore::instance().rules(QStringLiteral("ensiklopediya.test")).isEmpty());
        // Boshqa sahifaga o'tilsa — rejim yopiladi.
        t->load(page(QStringLiteral("page2.html")));
        QVERIFY(test::waitFor([&] { return !w.siteEditor(); }));
        QVERIFY(!w.siteEditBar()->isVisible());
    }

    // Xavfsizlik: maxfiy oyna, ichki va kirish sahifalari, parol formasi, rozilik, sayt oynasi,
    // sahifani to'sib turgan qatlam — o'zgartirilmaydi (import qilingan qoida bilan ham).
    void saytniMoslashXavfliJoylarRadEtiladi()
    {
        SiteStyleStore::instance().clearAll();
        BrowserWindow m(true);
        m.show();
        BrowserTab* pt = m.addTab(page(QStringLiteral("site.html")));
        QVERIFY(loaded(pt, QStringLiteral("Moslash sinovi")));
        m.startSiteEdit();
        QVERIFY(!m.siteEditor());
        QVERIFY(m.findChild<Toast*>()->text().contains(QStringLiteral("Maxfiy")));
        QVERIFY(SiteEditor::refusal(QUrl(QStringLiteral("file:///C:/a.html")), false).contains(QStringLiteral("internet")));
        QVERIFY(!SiteEditor::refusal(QUrl(QStringLiteral("https://bank.test/login")), false).isEmpty());
        QVERIFY(!SiteEditor::refusal(QUrl(QStringLiteral("https://shop.test/checkout/pay")), false).isEmpty());
        QVERIFY(SiteEditor::refusal(QUrl(QStringLiteral("https://shop.test/maqolalar")), false).isEmpty());

        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("site.html")));
        QVERIFY(loaded(t, QStringLiteral("Moslash sinovi")));
        SiteEditor* ed = openEditor(w, t);
        QVERIFY(ed);
        const QList<QPair<QString, QString>> xavfli = {
            {QStringLiteral("login"), QStringLiteral("forma")},
            {QStringLiteral("parol"), QStringLiteral("Parol")},
            {QStringLiteral("rozilik"), QStringLiteral("rozilik")},
            {QStringLiteral("oynaMatn"), QStringLiteral("oynalari")},
            {QStringLiteral("pardaMatn"), QStringLiteral("to'sib")},
        };
        for (const auto& [id, soz] : xavfli) {
            js(t, QStringLiteral("document.getElementById('%1').click()").arg(id));
            QVERIFY2(test::waitFor([&] { return ed->selectionReason().contains(soz); }), qPrintable(id + QStringLiteral(": ") + ed->selectionReason()));
            QVERIFY(!ed->hasSelection());
            ed->hideSelected();
            ed->addBlock(QStringLiteral("note"), QStringLiteral("x"), false);
            QVERIFY(ed->draft().isEmpty());
            QVERIFY(w.siteEditBar()->statusText().contains(soz));
        }
        // Sahifadagi tugma bosilmadi (tanlash rejimi bosishni to'xtatadi).
        js(t, QStringLiteral("window.__bosildi=0;document.querySelector('#rozilik button').addEventListener('click',function(){window.__bosildi=1})"));
        js(t, QStringLiteral("document.querySelector('#rozilik button').click()"));
        QVERIFY(test::waitFor([&] { return ed->selectionReason().contains(QStringLiteral("rozilik")); }));
        QCOMPARE(js(t, QStringLiteral("window.__bosildi")).toInt(), 0);
        ed->close();
        QVERIFY(test::waitFor([&] { return !w.siteEditor(); }));
        // Sahifadagi bosish yana ishlaydi.
        js(t, QStringLiteral("document.querySelector('#rozilik button').click()"));
        QCOMPARE(js(t, QStringLiteral("window.__bosildi")).toInt(), 1);

        // Bazaga to'g'ridan-to'g'ri yozilgan xavfli qoidalar ham qo'llanmaydi.
        QList<SiteRule> rules;
        for (const QString& sel : {QStringLiteral("#rozilik"), QStringLiteral("#oyna"), QStringLiteral("#kirishForma"),
                                   QStringLiteral("#parda"), QStringLiteral("body"), QStringLiteral("#reklama")}) {
            SiteRule r;
            r.action = QStringLiteral("hide");
            r.selector = sel;
            rules << r;
        }
        SiteStyleStore::instance().setRules(QStringLiteral("ensiklopediya.test"), rules);
        t->view()->reload();
        QVERIFY(loaded(t, QStringLiteral("Moslash sinovi")));
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("reklama"), QStringLiteral("display")) == QStringLiteral("none"); }));
        for (const QString& id : {QStringLiteral("rozilik"), QStringLiteral("oyna"), QStringLiteral("kirishForma"), QStringLiteral("parda")}) {
            QVERIFY2(style(t, id, QStringLiteral("display")) != QStringLiteral("none"), qPrintable(id));
        }
        QVERIFY(style(t, QStringLiteral("bosh"), QStringLiteral("display")) != QStringLiteral("none"));
        SiteStyleStore::instance().clearAll();
    }

    // Keyin paydo bo'lgan element ham moslanadi (sahifa o'zi qo'shganda).
    void saytniMoslashKechKelganElement()
    {
        SiteStyleStore::instance().clearAll();
        SiteRule r;
        r.action = QStringLiteral("hide");
        r.selector = QStringLiteral("#kech");
        SiteRule n;
        n.action = QStringLiteral("note");
        n.selector = QStringLiteral("#kech2");
        n.text = QStringLiteral("Keyin qo'shilgan eslatma");
        SiteStyleStore::instance().setRules(QStringLiteral("ensiklopediya.test"), {r, n});
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("site.html")));
        QVERIFY(loaded(t, QStringLiteral("Moslash sinovi")));
        QVERIFY(test::waitFor([&] { return js(t, QStringLiteral("!!document.getElementById('robin-site-style')")).toBool(); }));
        js(t, QStringLiteral("var p=document.createElement('p');p.id='kech';p.textContent='Kech keldi';"
                             "document.getElementById('dinamik').appendChild(p);"
                             "var q=document.createElement('p');q.id='kech2';q.textContent='Ikkinchi';"
                             "document.getElementById('dinamik').appendChild(q);"));
        QVERIFY(test::waitFor([&] { return style(t, QStringLiteral("kech"), QStringLiteral("display")) == QStringLiteral("none"); }));
        QVERIFY(test::waitFor([&] {
            return js(t, QStringLiteral("(document.getElementById('kech2').nextElementSibling||{}).textContent||''")).toString()
                == QStringLiteral("Keyin qo'shilgan eslatma");
        }));
        SiteStyleStore::instance().clearAll();
    }

    // Eksport → import: faqat qoidalar; noto'g'ri, katta yoki boshqa formatdagi fayl rad etiladi;
    // oldindan ko'rish oynasi; takrorlar qo'shilmaydi.
    void saytniMoslashEksportImport()
    {
        SiteStyleStore& st = SiteStyleStore::instance();
        st.clearAll();
        SiteRule h;
        h.action = QStringLiteral("hide");
        h.selector = QStringLiteral("#reklama");
        h.label = QStringLiteral("yon blok «Reklama»");
        SiteRule c;
        c.action = QStringLiteral("color");
        c.selector = QStringLiteral("main > p:nth-of-type(2)");
        c.color = QStringLiteral("#112233");
        st.setRules(QStringLiteral("misol.test"), {h, c});
        st.addTemplate(QStringLiteral("note"), QStringLiteral("Keyin o'qiyman"));
        const QByteArray pkg = st.exportPackage();
        QVERIFY(!pkg.contains("<script"));
        SiteImport imp = SiteStyleStore::parsePackage(pkg);
        QVERIFY(imp.fatal.isEmpty());
        QCOMPARE(imp.ruleCount(), 2);
        QCOMPARE(imp.templates.size(), 1);
        QVERIFY(imp.usable());
        // Oldindan ko'rish oynasi: tugma faqat yaroqli faylda yoqiladi.
        {
            SiteImportDialog dlg(imp, QStringLiteral("robin-moslamalar.json"));
            QVERIFY(dlg.findChild<QPushButton*>(QStringLiteral("Primary"))->isEnabled());
        }
        st.clearAll();
        QCOMPARE(st.applyImport(imp), 2);
        QCOMPARE(st.rules(QStringLiteral("misol.test")).size(), 2);
        QCOMPARE(st.templates().size(), 1);
        // Takror import — yangi qoida yo'q.
        QCOMPARE(st.applyImport(imp), 0);
        QCOMPARE(st.rules(QStringLiteral("misol.test")).size(), 2);

        // Boshqa format, versiya, katta fayl, buzuq JSON — butunlay rad etiladi.
        QVERIFY(!SiteStyleStore::parsePackage("salom").fatal.isEmpty());
        QVERIFY(!SiteStyleStore::parsePackage(R"({"format":"boshqa","version":1})").fatal.isEmpty());
        QVERIFY(!SiteStyleStore::parsePackage(R"({"format":"robin-site-style","version":99,"sites":{}})").fatal.isEmpty());
        QVERIFY(!SiteStyleStore::parsePackage(QByteArray(1024 * 1024 + 10, ' ')).fatal.isEmpty());
        QVERIFY(!SiteStyleStore::parsePackage("{\"format\":\"robin-site-style\",\"version\":1,\"sites\":{}}").fatal.isEmpty());
        {
            SiteImport bad = SiteStyleStore::parsePackage("salom");
            SiteImportDialog dlg(bad, QStringLiteral("x.json"));
            QVERIFY(!dlg.findChild<QPushButton*>(QStringLiteral("Primary"))->isEnabled());
        }
        // Noto'g'ri qoidalar alohida rad etiladi, yaroqlilari qoladi.
        const QByteArray aralash =
            "{\"format\":\"robin-site-style\",\"version\":1,\"sites\":["
            "{\"domain\":\"yaxshi.test\",\"rules\":["
            "{\"action\":\"hide\",\"selector\":\"#a\"},"
            "{\"action\":\"script\",\"selector\":\"#b\"},"
            "{\"action\":\"hide\",\"selector\":\"#a\\\" onload=\\\"x\"},"
            "{\"action\":\"color\",\"selector\":\"#c\",\"color\":\"red;background:url(http://x)\"},"
            "{\"action\":\"note\",\"selector\":\"#d\",\"text\":\"oddiy matn\"},"
            "{\"action\":\"hide\",\"selector\":\"#e\",\"onclick\":\"alert(1)\"}]},"
            "{\"domain\":\"javascript:alert(1)\",\"rules\":[{\"action\":\"hide\",\"selector\":\"#a\"}]},"
            "{\"domain\":\"http://yomon.test/yol\",\"rules\":[{\"action\":\"hide\",\"selector\":\"#a\"}]}]}";
        SiteImport mix = SiteStyleStore::parsePackage(aralash);
        QVERIFY(mix.fatal.isEmpty());
        QVERIFY2(mix.ruleCount() == 2, qPrintable(mix.errors.join(QStringLiteral(" | "))));
        QVERIFY(mix.errors.size() >= 5);
        QCOMPARE(mix.sites.value(0).first, QStringLiteral("yaxshi.test"));
        QCOMPARE(mix.sites.size(), 1);
        st.clearAll();
    }

    // Sozlamalar: moslangan saytlar ro'yxati va soni.
    // ---- Tildan mustaqil o'qish (lug'at) ----

    // Belgilangan so'z → qo'shish oynasi (kontekst, til, manba) → saqlash; takror qo'shilsa
    // tahrir oynasi ochiladi va yangi yozuv yaratilmaydi.
    void lugatgaQoshishVaTahrir()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("lugat.html?x=1#y")));
        QVERIFY(loaded(t, QStringLiteral("Lug'at sinovi")));
        // Hech narsa belgilanmagan.
        js(t, QStringLiteral("getSelection().removeAllRanges()"));
        w.addToDictionary();
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("belgilang")); }));
        selectText(t, QStringLiteral("ibora"));
        w.addToDictionary();
        DictDialog* d = waitDictDialog(w);
        QVERIFY(d);
        auto* word = d->findChild<QLineEdit*>(QStringLiteral("DictWord"));
        auto* ctx = d->findChild<QPlainTextEdit*>(QStringLiteral("DictContext"));
        QCOMPARE(word->text(), QStringLiteral("take for granted"));
        QVERIFY2(ctx->toPlainText().startsWith(QStringLiteral("She also liked the phrase take for granted")), qPrintable(ctx->toPlainText()));
        d->findChild<QPlainTextEdit*>(QStringLiteral("DictNote"))->setPlainText(QStringLiteral("biror narsani odatiy deb bilish"));
        d->findChild<QRadioButton*>(QStringLiteral("DictLevel1"))->setChecked(true);
        d->findChild<QPushButton*>(QStringLiteral("Primary"))->click();
        QVERIFY(test::waitFor([&] { return ds.count() == 1; }));
        const DictEntry e = *ds.find(QStringLiteral("Take for granted"));
        QCOMPARE(e.note, QStringLiteral("biror narsani odatiy deb bilish"));
        QCOMPARE(e.level, 1);
        QCOMPARE(e.lang, QStringLiteral("en"));
        QCOMPARE(e.source, QStringLiteral("http://ensiklopediya.test/lugat.html"));   // so'rov va # olib tashlangan
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("qo'shildi")); }));
        // Yana o'sha so'z — tahrir rejimi, takror yozuv yo'q.
        QVERIFY(test::waitFor([&] { return !w.findChild<DictDialog*>(); }));
        selectText(t, QStringLiteral("ibora"));
        w.addToDictionary();
        d = waitDictDialog(w);
        QVERIFY(d);
        QCOMPARE(d->findChild<QPlainTextEdit*>(QStringLiteral("DictNote"))->toPlainText(), QStringLiteral("biror narsani odatiy deb bilish"));
        d->findChild<QRadioButton*>(QStringLiteral("DictLevel2"))->setChecked(true);
        d->findChild<QPushButton*>(QStringLiteral("Primary"))->click();
        QVERIFY(test::waitFor([&] { return ds.find(QStringLiteral("take for granted"))->level == 2; }));
        QCOMPARE(ds.count(), 1);
        // Bo'sh so'z bilan saqlab bo'lmaydi — xato oynaning o'zida ko'rinadi.
        QVERIFY(test::waitFor([&] { return !w.findChild<DictDialog*>(); }));
        selectText(t, QStringLiteral("ibora"));
        w.addToDictionary();
        d = waitDictDialog(w);
        QVERIFY(d);
        d->findChild<QLineEdit*>(QStringLiteral("DictWord"))->setText(QStringLiteral("   "));
        QVERIFY(!d->findChild<QPushButton*>(QStringLiteral("Primary"))->isEnabled());
        d->reject();
        QCOMPARE(ds.count(), 1);
        ds.clearAll();
    }

    // Maxfiy oyna, kirish sahifasi, ichki sahifa va kiritish maydoni — so'z olinmaydi.
    // ---------------------------------------------------------------- B/6 Alt+C hududdan olish
    void yuklashChizigiSonadi()
    {
        BrowserWindow w(false);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("hudud.html")));
        QVERIFY(loaded(t, QStringLiteral("Hudud sinovi")));
        LoadingBar* bar = w.findChild<LoadingBar*>();
        QVERIFY(bar);
        // Sahifa yuklangach yuqoridagi yuklash chizig'i bir lahzada yo'qoladi, doim turib qolmaydi.
        QVERIFY(test::waitFor([&] { return !t->isLoading() && !bar->isShowing(); }, 3000));
    }

    void hududdanMatnVaKod()
    {
        BrowserWindow w(false);
        BrowserTab* t = openCapture(w);
        QVERIFY(t);
        CaptureOverlay* ov = w.captureController()->overlay();
        QVERIFY(ov && ov->isVisible());
        const QRect from = elRect(w, t, QStringLiteral("#matn"));
        const QRect to = elRect(w, t, QStringLiteral(".xira"));
        QVERIFY(from.isValid() && to.isValid());
        const QRect r(QPoint(from.left() - 6, from.top() - 4), QPoint(from.left() + 600, to.bottom() + 4));
        CaptureDialog* d = captureRegion(w, r);
        QVERIFY(d);
        QVERIFY(!w.captureController()->isActive());
        const QString txt = d->text();
        QVERIFY2(txt.contains(QStringLiteral("Robin brauzeri sahifadagi matnni o'qiydi.")), qPrintable(txt));
        QVERIFY2(txt.contains(QStringLiteral("Ikkinchi gap shu yerda.")), qPrintable(txt));
        QVERIFY2(txt.contains(QStringLiteral("int main() {\n    return 0;\n}")), qPrintable(txt));
        for (const char* yoq : {"MAXFIY_QIYMAT", "YASHIRIN_SOZ", "BEZAK_SOZ", "PULLI_MAQOLA", "XIRA_MATN"}) {
            QVERIFY2(!txt.contains(QLatin1String(yoq)), yoq);
        }
        QLabel* note = d->findChild<QLabel*>(QStringLiteral("CaptureSkipped"));
        QVERIFY(note && !note->text().isEmpty());
        // Matnni tahrirlab nusxalash: nusxa tahrir qilingan matndan olinadi.
        auto* edit = d->findChild<QPlainTextEdit*>(QStringLiteral("CaptureText"));
        QVERIFY(edit && !edit->isReadOnly());
        edit->setPlainText(txt + QStringLiteral("\nQo'shimcha"));
        d->copyCurrent();
        QVERIFY(QGuiApplication::clipboard()->text().endsWith(QStringLiteral("Qo'shimcha")));
        QCOMPARE(d->findChild<QPushButton*>(QStringLiteral("CaptureCancel"))->text(), QStringLiteral("Yopish"));
        d->close();
    }

    void hududdanJadval()
    {
        BrowserWindow w(false);
        BrowserTab* t = openCapture(w);
        QVERIFY(t);
        const QRect r = elRect(w, t, QStringLiteral("#jadval")).adjusted(-4, -4, 4, 4);
        CaptureDialog* d = captureRegion(w, r);
        QVERIFY(d);
        QCOMPARE(d->tableCount(), 1);
        const capture::Table tab = d->table();
        QCOMPARE(int(tab.size()), 3);
        QCOMPARE(QString::fromStdString(tab[1][0]), QStringLiteral("Toshkent"));
        QCOMPARE(QString::fromStdString(tab[2][1]), QStringLiteral("550000"));
        QTemporaryDir dir;
        QString err;
        QVERIFY(d->saveCsv(dir.filePath(QStringLiteral("j.csv")), &err));
        QFile csv(dir.filePath(QStringLiteral("j.csv")));
        QVERIFY(csv.open(QIODevice::ReadOnly));
        const QByteArray cb = csv.readAll();
        QVERIFY(cb.startsWith("\xEF\xBB\xBF"));
        QVERIFY2(cb.contains("Toshkent,3000000\r\n"), cb.constData());
        QVERIFY(d->saveXlsx(dir.filePath(QStringLiteral("j.xlsx")), &err));
        QFile x(dir.filePath(QStringLiteral("j.xlsx")));
        QVERIFY(x.open(QIODevice::ReadOnly));
        const QByteArray xb = x.readAll();
        QVERIFY(xb.startsWith("PK\x03\x04"));
        QVERIFY(xb.contains("xl/worksheets/sheet1.xml"));
        QVERIFY(xb.contains("<v>3000000</v>"));
        // Saqlab bo'lmaydigan joy — tushunarli xato, ilova yiqilmaydi.
        QVERIFY(!d->saveCsv(dir.filePath(QStringLiteral("yoq/papka/j.csv")), &err));
        QVERIFY(!err.isEmpty());
        d->close();
    }

    void hududdanFormula()
    {
        BrowserWindow w(false);
        BrowserTab* t = openCapture(w);
        QVERIFY(t);
        const QRect r = elRect(w, t, QStringLiteral("#formula")).adjusted(-4, -4, 4, 4);
        CaptureDialog* d = captureRegion(w, r);
        QVERIFY(d);
        const QString l = d->latex();
        QVERIFY2(l.contains(QStringLiteral("E=mc^{2}")), qPrintable(l));
        QVERIFY2(l.contains(QStringLiteral("\\frac{a}{b}+\\sqrt{x}")), qPrintable(l));
        d->close();
        QTest::qWait(100);
        // Enter — butun ko'rinadigan sahifa.
        w.startCapture();
        QVERIFY(w.captureController()->isActive());
        QTest::keyClick(w.captureController()->overlay(), Qt::Key_Return);
        CaptureDialog* all = nullptr;
        QVERIFY(test::waitFor([&] { return (all = w.findChild<CaptureDialog*>()) != nullptr; }));
        QVERIFY(all->text().contains(QStringLiteral("Robin brauzeri")));
        QCOMPARE(all->tableCount(), 1);
        QVERIFY(!all->text().contains(QStringLiteral("MAXFIY_QIYMAT")));
        all->close();
    }

    void hududdanRang()
    {
        BrowserWindow w(false);
        BrowserTab* t = openCapture(w);
        QVERIFY(t);
        // Bir marta bosish — shu nuqtaning rangi.
        const QPoint c = elRect(w, t, QStringLiteral("#rang")).center();
        CaptureOverlay* ov = w.captureController()->overlay();
        QCOMPARE(ov->colorAt(c).name(), QStringLiteral("#2b6cb0"));
        sendMouse(ov, QEvent::MouseButtonPress, c, Qt::LeftButton);
        sendMouse(ov, QEvent::MouseButtonRelease, c, Qt::NoButton);
        CaptureDialog* d = nullptr;
        QVERIFY(test::waitFor([&] { return (d = w.findChild<CaptureDialog*>()) != nullptr; }));
        QLabel* hex = d->findChild<QLabel*>(QStringLiteral("CaptureHex"));
        QVERIFY(hex);
        QCOMPARE(hex->text(), QStringLiteral("#2B6CB0"));
        d->copyCurrent();
        QVERIFY(QGuiApplication::clipboard()->text().contains(QStringLiteral("#2B6CB0")));
        d->close();
        QTest::qWait(100);
        // Hudud — asosiy ranglar ro'yxati (to'q sariq kvadrat).
        w.startCapture();
        QVERIFY(w.captureController()->isActive());
        CaptureDialog* d2 = captureRegion(w, elRect(w, t, QStringLiteral("#rang2")).adjusted(-3, -3, 3, 3));
        QVERIFY(d2);
        QStringList hexes;
        for (QLabel* l : d2->findChildren<QLabel*>(QStringLiteral("CaptureHex"))) {
            hexes << l->text();
        }
        QVERIFY2(hexes.contains(QStringLiteral("#DD6B20")), qPrintable(hexes.join(u' ')));
        d2->close();
    }

    void hududRadVaBekor()
    {
        BrowserWindow w(false);
        BrowserTab* t = openCapture(w);
        QVERIFY(t);
        // Esc — bekor.
        QTest::keyClick(w.captureController()->overlay(), Qt::Key_Escape);
        QVERIFY(test::waitFor([&] { return !w.captureController()->isActive(); }));
        // Alt+C ikki marta — yoqiladi va o'chadi.
        w.startCapture();
        QVERIFY(w.captureController()->isActive());
        w.startCapture();
        QVERIFY(!w.captureController()->isActive());
        // Varaq almashsa — bekor bo'ladi.
        w.startCapture();
        QVERIFY(w.captureController()->isActive());
        w.addTab(QUrl(), true);
        QVERIFY(!w.captureController()->isActive());
        // Yangi varaqda — rad.
        w.startCapture();
        QVERIFY(!w.captureController()->isActive());
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("avval sahifani")); }));
        // Kirish sahifasi — rad.
        BrowserTab* k = w.addTab(page(QStringLiteral("kirish.html")));
        QVERIFY(loaded(k, QStringLiteral("Kirish")));
        w.startCapture();
        QVERIFY(test::waitFor([&] { return !w.captureController()->isActive(); }));
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("Kirish, parol")); }));
        QVERIFY(!w.findChild<CaptureDialog*>());
        // Manzili kirish sahifasi — darhol rad (sahifa ochilmasa ham qoida bir xil).
        QCOMPARE(CaptureController::refusal(QUrl(QStringLiteral("https://accounts.example.com/")), false),
                 QStringLiteral("Kirish, parol yoki to'lov sahifasidan hech narsa olinmaydi."));
        QCOMPARE(CaptureController::refusal(QUrl(QStringLiteral("robin://settings")), false),
                 QStringLiteral("Bu sahifadan hudud olinmaydi."));
        QVERIFY(CaptureController::refusal(QUrl(QStringLiteral("https://example.com/maqola")), false).isEmpty());
        // Parol maydoni sahifaga keyin qo'shilsa ham — belgilangan hududdan hech narsa olinmaydi.
        BrowserTab* h = w.addTab(page(QStringLiteral("hudud.html")));
        QVERIFY(loaded(h, QStringLiteral("Hudud sinovi")));
        QTest::qWait(300);
        w.startCapture();
        QVERIFY(w.captureController()->isActive());
        QTest::qWait(300);
        QVERIFY(w.captureController()->isActive());
        js(h, QStringLiteral("var p=document.createElement('input');p.type='password';document.body.appendChild(p);"));
        w.showToast(QStringLiteral("-"));
        dragOverlay(w.captureController()->overlay(), elRect(w, h, QStringLiteral("#matn")).topLeft(),
                    elRect(w, h, QStringLiteral("#matn")).bottomRight());
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("Kirish, parol")); }));
        QTest::qWait(300);
        QVERIFY(!w.findChild<CaptureDialog*>());
    }

    void hududOcr()
    {
        if (!ocr::available()) {
            QSKIP("Rasmdan matn tanish faqat Windows'da");
        }
        QImage img(520, 90, QImage::Format_ARGB32);
        img.fill(Qt::white);
        {
            QPainter p(&img);
            QFont f(QStringLiteral("Arial"));
            f.setPixelSize(40);
            p.setFont(f);
            p.setPen(Qt::black);
            p.drawText(img.rect().adjusted(12, 0, 0, 0), Qt::AlignVCenter, QStringLiteral("Robin 2026 test"));
        }
        QString got, err;
        bool done = false;
        QObject recv;
        ocr::recognize(img, &recv, [&](const QString& text, const QString& e) {
            got = text;
            err = e;
            done = true;
        });
        QVERIFY(test::waitFor([&] { return done; }, 20000));
        if (got.isEmpty() && !err.isEmpty()) {
            QSKIP(qPrintable(QStringLiteral("OCR mavjud emas: ") + err));
        }
        QVERIFY2(got.contains(QStringLiteral("Robin")), qPrintable(got));
        QVERIFY2(got.contains(QStringLiteral("2026")), qPrintable(got));
    }

    void lugatRadEtiladi()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        BrowserWindow m(true);
        m.show();
        BrowserTab* pt = m.addTab(page(QStringLiteral("lugat.html")));
        QVERIFY(loaded(pt, QStringLiteral("Lug'at sinovi")));
        selectText(pt, QStringLiteral("ibora"));
        m.addToDictionary();
        QVERIFY(test::waitFor([&] { return m.findChild<Toast*>()->text().contains(QStringLiteral("Maxfiy")); }));
        QVERIFY(!m.findChild<DictDialog*>());

        BrowserWindow w(false);
        w.show();
        BrowserTab* k = w.addTab(page(QStringLiteral("kirish.html")));
        QVERIFY(loaded(k, QStringLiteral("Kirish")));
        w.addToDictionary(QStringLiteral("parol"));
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("Kirish")); }));
        BrowserTab* t = w.addTab(page(QStringLiteral("lugat.html")));
        QVERIFY(loaded(t, QStringLiteral("Lug'at sinovi")));
        // Matn maydonidagi belgilash.
        js(t, QStringLiteral("var f=document.getElementById('maydon');f.focus();f.select();"));
        w.addToDictionary(QStringLiteral("ubiquitous"));
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("maydon")); }));
        // Tahrirlanadigan blok.
        js(t, QStringLiteral("document.getElementById('maydon').blur();"));
        selectText(t, QStringLiteral("tahrir"));
        js(t, QStringLiteral("document.getElementById('tahrir').focus();"));
        w.addToDictionary();
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("maydon")); }));
        QVERIFY(!w.findChild<DictDialog*>());
        // Juda uzun belgilash.
        js(t, QStringLiteral("document.getElementById('tahrir').blur();"));
        selectText(t, QStringLiteral("birinchi"));
        w.addToDictionary();
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("so'z")); }));
        QVERIFY(!w.findChild<DictDialog*>());
        QCOMPARE(ds.count(), 0);
        // Yangi varaq.
        w.addTab();
        w.addToDictionary(QStringLiteral("salom"));
        QVERIFY(test::waitFor([&] { return w.findChild<Toast*>()->text().contains(QStringLiteral("sahifani oching")); }));
        QCOMPARE(ds.count(), 0);
    }

    // Lug'at paneli: sahifada uchragan so'zlar (maydon, yashirin va tahrirlanadigan matn hisobga
    // olinmaydi), bosilsa sahifadan qidiriladi; qidiruv/daraja filtri; o'chirish va qaytarish.
    void lugatPaneliSahifadagiSozlar()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        auto add = [&](const QString& word, int level) {
            DictEntry e;
            e.word = word;
            e.level = level;
            e.note = word + QStringLiteral(" izohi");
            QString err;
            QVERIFY2(ds.save(e, &err) > 0, qPrintable(err));
        };
        add(QStringLiteral("serendipity"), 0);
        add(QStringLiteral("take for granted"), 1);
        add(QStringLiteral("ubiquitous"), 2);    // faqat maydon ichida
        add(QStringLiteral("ephemeral"), 0);     // faqat yashirin blokda
        add(QStringLiteral("meticulous"), 0);    // faqat tahrirlanadigan blokda
        add(QStringLiteral("library"), 2);
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("lugat.html")));
        QVERIFY(loaded(t, QStringLiteral("Lug'at sinovi")));
        w.openPanel(QStringLiteral("dictionary"));
        DictionaryPage* dp = w.findChild<DictionaryPage*>();
        QVERIFY(dp && dp->isVisible());
        QVERIFY(test::waitFor([&] { return dp->chipCount() == 3; }));
        QStringList chips;
        for (QPushButton* b : dp->findChildren<QPushButton*>(QStringLiteral("DictChip"))) {
            chips << b->text();
        }
        QVERIFY2(chips.contains(QStringLiteral("serendipity ×3")), qPrintable(chips.join('|')));
        QVERIFY(chips.contains(QStringLiteral("take for granted ×2")));
        QVERIFY(chips.contains(QStringLiteral("library")));
        QVERIFY(dp->findChild<QLabel*>(QStringLiteral("DictPageText"))->text().contains(QStringLiteral("3 ta so'z")));
        QCOMPARE(dp->cardCount(), 6);
        // Bosilsa — sahifadan qidiriladi.
        for (QPushButton* b : dp->findChildren<QPushButton*>(QStringLiteral("DictChip"))) {
            if (b->text().startsWith(QStringLiteral("serendipity"))) {
                b->click();
            }
        }
        QVERIFY(test::waitFor([&] { return w.findChild<FindBar*>()->isVisible(); }));
        QLabel* found = nullptr;
        for (QLabel* lb : w.findChild<FindBar*>()->findChildren<QLabel*>()) {
            if (lb->text().contains(QLatin1Char('/'))) {
                found = lb;
            }
        }
        QVERIFY(test::waitFor([&] {
            for (QLabel* lb : w.findChild<FindBar*>()->findChildren<QLabel*>()) {
                if (lb->text().endsWith(QStringLiteral("/3"))) {
                    return true;
                }
            }
            return false;
        }));
        Q_UNUSED(found);
        // Qidiruv va daraja filtri.
        auto* search = dp->findChild<QLineEdit*>(QStringLiteral("DictSearch"));
        search->setText(QStringLiteral("granted"));
        QVERIFY(test::waitFor([&] { return dp->cardCount() == 1; }));
        search->clear();
        QVERIFY(test::waitFor([&] { return dp->cardCount() == 6; }));
        QPushButton* hammasi = nullptr;
        QPushButton* bilaman = nullptr;
        for (QPushButton* b : dp->findChildren<QPushButton*>(QStringLiteral("DictFilter"))) {
            if (b->property("level").toInt() == -1) {
                hammasi = b;
            } else if (b->property("level").toInt() == 2) {
                bilaman = b;
            }
        }
        QVERIFY(hammasi && bilaman);
        QCOMPARE(hammasi->text(), QStringLiteral("Hammasi  6"));
        QCOMPARE(bilaman->text(), QStringLiteral("Bilaman  2"));
        bilaman->click();
        QVERIFY(test::waitFor([&] { return dp->cardCount() == 2; }));
        hammasi->click();
        QVERIFY(test::waitFor([&] { return dp->cardCount() == 6; }));
        // O'chirish → «Qaytarish».
        const DictEntry lib = *ds.find(QStringLiteral("library"));
        QVERIFY(ds.remove(lib.id));
        emit w.findChild<SidePanel*>()->dictionaryRemoved(lib);
        QVERIFY(test::waitFor([&] { return dp->chipCount() == 2; }));
        Toast* toast = w.findChild<Toast*>();
        QVERIFY(toast->text().contains(QStringLiteral("library")));
        QPushButton* undo = nullptr;
        for (QPushButton* pb : toast->findChildren<QPushButton*>()) {
            if (pb->text() == QStringLiteral("Qaytarish")) {
                undo = pb;
            }
        }
        QVERIFY(undo);
        undo->click();
        QVERIFY(test::waitFor([&] { return ds.find(QStringLiteral("library")).has_value(); }));
        QVERIFY(test::waitFor([&] { return dp->chipCount() == 3; }));
        // Boshqa sahifaga o'tilsa — natija yangilanadi.
        t->load(page(QStringLiteral("page2.html")));
        QVERIFY(test::waitFor([&] { return dp->chipCount() == 0 && !t->isLoading(); }));
        // Tarjima: hozircha yo'q — aniq aytilgan.
        QVERIFY(dp->findChild<QLabel*>(QStringLiteral("DictNoTranslate"))->text().contains(QStringLiteral("yuborilmaydi")));
        ds.clearAll();
    }

    // CSV: eksport → import (formula himoyasi, takrorlar, xato qatorlar), Sozlamalardagi bo'lim.
    void lugatCsvVaSozlamalar()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        DictEntry a;
        a.word = QStringLiteral("SUM(A1)");
        a.note = QStringLiteral("=HYPERLINK(1), vergul va \"qo'shtirnoq\" bilan\nikkinchi qator");
        a.context = QStringLiteral("Birinchi qator\nikkinchi qator");
        a.level = 1;
        QVERIFY(ds.save(a) > 0);
        DictEntry b;
        b.word = QStringLiteral("o‘rganmoq");   // ‘ — boshqa apostrof
        QVERIFY(ds.save(b) > 0);
        const QByteArray csv = ds.exportCsv();
        QVERIFY(csv.startsWith("\xEF\xBB\xBF"));
        QVERIFY(csv.contains("'=HYPERLINK"));   // Excel formulasi sifatida ishga tushmaydi
        // Xuddi shu faylni qayta import — hammasi lug'atda bor.
        DictImport same = ds.parseCsv(csv);
        QVERIFY2(same.fatal.isEmpty(), qPrintable(same.fatal));
        QCOMPARE(same.entries.size(), 0);
        QCOMPARE(same.existing, 2);
        ds.clearAll();
        DictImport imp = ds.parseCsv(csv);
        QCOMPARE(imp.entries.size(), 2);
        QCOMPARE(ds.applyImport(imp), 2);
        const DictEntry back = *ds.find(QStringLiteral("sum(a1)"));
        QCOMPARE(back.note, a.note);
        QCOMPARE(back.context, QStringLiteral("Birinchi qator ikkinchi qator"));   // kontekst bir qatorga yig'iladi
        QCOMPARE(back.level, 1);
        QVERIFY(ds.find(QStringLiteral("o'rganmoq")).has_value());
        // Xato qatorlar va noto'g'ri fayl.
        const QByteArray bad = "soz,izoh,daraja\nyaxshi,ok,yangi\n,bo'sh so'z,yangi\nnoma'lum,x,zo'r\nyaxshi,takror,yangi\n";
        DictImport bi = ds.parseCsv(bad);
        QCOMPARE(bi.entries.size(), 1);
        QVERIFY2(bi.errors.size() == 3, qPrintable(bi.errors.join('|')));
        QVERIFY(!ds.parseCsv("salom dunyo").fatal.isEmpty());
        QVERIFY(!ds.parseCsv("soz,izoh,daraja\n\"yopilmagan,x,yangi\n").fatal.isEmpty());
        // Import oldidan ko'rish oynasi.
        {
            DictImportDialog dlg(bi, QStringLiteral("lugat.csv"));
            QVERIFY(dlg.findChild<QLabel*>(QStringLiteral("DictImportHead"))->text().contains(QStringLiteral("1 ta yangi")));
            QCOMPARE(dlg.findChild<QListWidget*>(QStringLiteral("DictImportErrors"))->count(), 3);
            QVERIFY(dlg.findChild<QPushButton*>(QStringLiteral("Primary"))->isEnabled());
            DictImportDialog bosh(ds.parseCsv("x"), QStringLiteral("x.csv"));
            QVERIFY(!bosh.findChild<QPushButton*>(QStringLiteral("Primary"))->isEnabled());
        }
        // Sozlamalar bo'limi.
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        w.openPanel(QStringLiteral("settings"));
        auto* count = w.findChild<QLabel*>(QStringLiteral("DictCount"));
        QVERIFY(count);
        QVERIFY2(count->text().contains(QStringLiteral("2 ta so'z")), qPrintable(count->text()));
        QVERIFY(w.findChild<QPushButton*>(QStringLiteral("DictExport"))->isEnabled());
        ds.clearAll();
        QVERIFY(test::waitFor([&] { return count->text().contains(QStringLiteral("bo'sh")); }));
        QVERIFY(!w.findChild<QPushButton*>(QStringLiteral("DictExport"))->isEnabled());
    }

    // Ochiq yon panel yangi varaqdan keyin ham sahifa ustida qoladi, faol varaq esa ro'yxatda to'liq ko'rinadi.
    void panelVaFaolVaraqKorinadi()
    {
        BrowserWindow w(false);
        w.resize(1100, 600);
        w.show();
        w.openPanel(QStringLiteral("history"));
        for (int i = 0; i < 14; ++i) {
            w.addTab(page(QStringLiteral("nav_a.html")));
        }
        QTest::qWait(300);
        SidePanel* p = w.sidePanel();
        QVERIFY(p->isVisible());
        QWidget* host = p->parentWidget();
        QWidget* at = host->childAt(p->geometry().center());
        QVERIFY2(at && (at == p || p->isAncestorOf(at)), "panel sahifa ostida qoldi");
        auto* scroll = w.findChild<QScrollArea*>(QStringLiteral("TabScroll"));
        auto* list = w.findChild<TabList*>();
        QVERIFY(scroll && list);
        const QRect row = list->rowRect(w.currentIndex());
        const QRect inView(list->mapTo(scroll->viewport(), row.topLeft()), row.size());
        QVERIFY2(scroll->viewport()->rect().contains(inView),
                 qPrintable(QStringLiteral("faol varaq qatori ko'rinmaydi: %1..%2, oyna %3")
                                .arg(inView.top()).arg(inView.bottom()).arg(scroll->viewport()->height())));
    }

    void saytniMoslashSozlamalarda()
    {
        SiteStyleStore& st = SiteStyleStore::instance();
        st.clearAll();
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        w.addTab(page(QStringLiteral("site.html")));
        w.openPanel(QStringLiteral("settings"));
        auto* list = w.findChild<QListWidget*>(QStringLiteral("SiteStyleList"));
        auto* count = w.findChild<QLabel*>(QStringLiteral("SiteStyleCount"));
        QVERIFY(list && count);
        QVERIFY(count->text().contains(QStringLiteral("Hali")));
        QVERIFY(!list->isVisible());
        SiteRule h;
        h.action = QStringLiteral("hide");
        h.selector = QStringLiteral("#reklama");
        st.setRules(QStringLiteral("misol.test"), {h});
        QVERIFY(test::waitFor([&] { return list->count() == 1; }));
        QVERIFY(list->isVisible());
        QVERIFY(list->item(0)->text().contains(QStringLiteral("misol.test")));
        QVERIFY(count->text().contains(QStringLiteral("1 ta sayt")));
        QVERIFY(w.findChild<QPushButton*>(QStringLiteral("SiteStyleExport"))->isEnabled());
        st.clearAll();
        QVERIFY(test::waitFor([&] { return list->count() == 0; }));
    }
    void robinFocusOynachasi()
    {
        FocusController* fc = ProfileManager::instance().focus(false);
        fc->resetAll();
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        BrowserTab* t = w.addTab(page(QString(), QStringLiteral("www.youtube.com")));
        QVERIFY(loaded(t, QStringLiteral("YouTube (mahalliy sinov nusxasi)")));

        // Sahifadagi bloklar soni (yashirilmagan holatda ham sanaladi).
        QHash<QString, int> soni;
        bool tayyor = false;
        fc->countBlocks(t->page(), QStringLiteral("youtube"), [&](const QHash<QString, int>& r) {
            soni = r;
            tayyor = true;
        });
        QVERIFY(test::waitFor([&] { return tayyor; }, 5000));
        QCOMPARE(soni.value(QStringLiteral("recommendations")), 1);
        QCOMPARE(soni.value(QStringLiteral("shorts")), 1);

        // Oynacha: sarlavha "Robin Focus", kalit yoqadi, variant kaliti faqat o'sha blokni qaytaradi.
        FocusPopup* p = w.showFocusPopup();
        QVERIFY(p);
        QVERIFY(test::waitFor([&] { return p->isVisible(); }, 3000));
        auto* sarlavha = p->findChild<QLabel*>(QStringLiteral("CardTitle"));
        QVERIFY(sarlavha && sarlavha->text() == QStringLiteral("Robin Focus"));
        auto* kalit = p->findChild<QCheckBox*>(QStringLiteral("FocusSiteSwitch"));
        QVERIFY(kalit && !kalit->isChecked());
        kalit->click();
        QVERIFY(fc->isEnabled(t->url()));
        const QString shorts = QStringLiteral(
            "getComputedStyle(document.querySelector('ytd-rich-shelf-renderer[is-shorts]')).display");
        QVERIFY(test::waitFor([&] { return js(t, shorts).toString() == QLatin1String("none"); }, 5000));
        auto* holat = p->findChild<QLabel*>(QStringLiteral("FocusStatus"));
        QVERIFY(holat);
        QVERIFY(test::waitFor([&] { return holat->text().contains(QStringLiteral("yashirildi")); }, 5000));
        auto* sh = p->findChild<QCheckBox*>(QStringLiteral("FocusOption_shorts"));
        QVERIFY(sh && sh->isChecked());
        sh->click();
        QVERIFY(!fc->option(QStringLiteral("youtube"), QStringLiteral("shorts")));
        QVERIFY(test::waitFor([&] { return js(t, shorts).toString() != QLatin1String("none"); }, 5000));

        // «Asliga qaytarish»: variantlar asliga, Focus o'chadi.
        auto* reset = p->findChild<QPushButton*>(QStringLiteral("FocusReset"));
        QVERIFY(reset);
        reset->click();
        QVERIFY(fc->option(QStringLiteral("youtube"), QStringLiteral("shorts")));
        QVERIFY(!fc->isEnabled(t->url()));
        QVERIFY(!kalit->isChecked());
        p->close();
        QCOMPARE(t->nav()->entries().size(), 1);   // sahifa qayta yuklanmagan
        fc->resetAll();
    }

    void robinFocusQoidalari()
    {
        QFile f(QStringLiteral(":/robin/focus/rules.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString matn = QString::fromUtf8(f.readAll());
        QVERIFY(!matn.contains(QStringLiteral("Faqat keraklisi")));
        FocusController* fc = ProfileManager::instance().focus(false);
        QStringList idlar;
        for (const FocusSite& s : fc->sites()) {
            idlar << s.id;
        }
        QVERIFY(idlar.contains(QStringLiteral("linkedin")));
        QVERIFY(idlar.contains(QStringLiteral("instagram")));
        QVERIFY(fc->siteFor(QUrl(QStringLiteral("https://www.linkedin.com/feed/"))));
        QVERIFY(fc->siteFor(QUrl(QStringLiteral("https://www.instagram.com/"))));
        const FocusSite* yt = fc->siteFor(QUrl(QStringLiteral("https://www.youtube.com/")));
        QVERIFY(yt);
        for (const auto& o : yt->options) {
            QVERIFY(o.key != QLatin1String("autoplay"));   // ishlamaydigan variant olib tashlangan
        }
    }

    void sozlamalarQidiruvVaBolimlar()
    {
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        w.addTab(page(QStringLiteral("article.html")));
        w.openPanel(QStringLiteral("settings/lugat"));
        auto* sp = w.findChild<SettingsPage*>();
        QVERIFY(sp);
        auto* qidiruv = sp->findChild<QLineEdit*>(QStringLiteral("SettingsSearch"));
        QVERIFY(qidiruv);
        // Qidiruv: faqat mos kartalar qoladi, yashirin xulosa yashirin qoladi.
        sp->setFilter(QStringLiteral("so'z"));
        QCOMPARE(qidiruv->text(), QStringLiteral("so'z"));
        auto* dictCount = sp->findChild<QLabel*>(QStringLiteral("DictCount"));
        QVERIFY(dictCount && dictCount->isHidden());
        sp->setFilter(QStringLiteral("hechqandaymosnarsayoq"));
        QVERIFY(!dictCount->isVisible());
        sp->setFilter(QString());
        QVERIFY(qidiruv->text().isEmpty());
        // Lug'at belgilash sozlamasi.
        auto* hl = sp->findChild<QCheckBox*>(QStringLiteral("DictHighlight"));
        QVERIFY(hl);
        const bool oldin = Settings::instance().dictHighlight();
        hl->click();
        QCOMPARE(Settings::instance().dictHighlight(), !oldin);
        hl->click();
        QCOMPARE(Settings::instance().dictHighlight(), oldin);
        // Robin Focus bo'limi to'liq nom bilan.
        bool topildi = false;
        for (QLabel* l : sp->findChildren<QLabel*>(QStringLiteral("CardTitle"))) {
            topildi = topildi || l->text() == QStringLiteral("Robin Focus");
        }
        QVERIFY(topildi);
    }
    // Sahifada lug'at so'zlarini belgilash: faqat «Yangi»/«O'rganyapman», maydon, yashirin va
    // tahrirlanadigan matnda emas; sahifa skriptlari belgilarni ko'rmaydi; sozlama o'chirsa — yo'qoladi.
    void lugatSahifadaBelgilash()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        Settings::instance().setDictHighlight(true);
        auto add = [&](const QString& word, int level) {
            DictEntry e;
            e.word = word;
            e.level = level;
            e.note = word + QStringLiteral(" izohi");
            QVERIFY(ds.save(e) > 0);
        };
        add(QStringLiteral("serendipity"), 0);
        add(QStringLiteral("take for granted"), 1);
        add(QStringLiteral("library"), 2);       // bilaman — belgilanmaydi
        add(QStringLiteral("ubiquitous"), 0);    // faqat maydon ichida
        add(QStringLiteral("ephemeral"), 0);     // faqat yashirin blokda
        add(QStringLiteral("meticulous"), 1);    // faqat tahrirlanadigan blokda
        BrowserWindow w(false);
        w.resize(1100, 760);
        w.show();
        BrowserTab* t = w.addTab(page(QStringLiteral("lugat.html")));
        QVERIFY(loaded(t, QStringLiteral("Lug'at sinovi")));
        const QString soni = dicthl::countScript();
        QVERIFY(test::waitFor([&] { return appJs(t, soni).toInt() == 5; }, 5000));
        // Sayt skriptlari ro'yxatni ko'rmaydi; belgilar yopiq qatlamda.
        QCOMPARE(js(t, QStringLiteral("typeof window.__robinLugat")).toString(), QStringLiteral("undefined"));
        QCOMPARE(js(t, QStringLiteral("document.querySelector('robin-lugat').shadowRoot === null")).toBool(), true);
        QCOMPARE(js(t, QStringLiteral("document.body.querySelectorAll('robin-lugat, mark').length")).toInt(), 0);
        // Daraja «Bilaman» bo'lsa — belgisi yo'qoladi.
        ds.setLevel(ds.find(QStringLiteral("serendipity"))->id, 2);
        QVERIFY(test::waitFor([&] { return appJs(t, soni).toInt() == 2; }, 5000));
        // Sozlama o'chirilsa — hammasi olib tashlanadi.
        Settings::instance().setDictHighlight(false);
        QVERIFY(test::waitFor([&] { return appJs(t, soni).toInt() == -1; }, 5000));
        QCOMPARE(js(t, QStringLiteral("document.querySelectorAll('robin-lugat').length")).toInt(), 0);
        Settings::instance().setDictHighlight(true);
        QVERIFY(test::waitFor([&] { return appJs(t, soni).toInt() == 2; }, 5000));
        // Sahifa qayta yuklanmagan.
        QCOMPARE(t->nav()->entries().size(), 1);
        ds.clearAll();
        QVERIFY(test::waitFor([&] { return appJs(t, soni).toInt() == -1; }, 5000));
    }
    // «Takrorlash»: navbat (eng eskisi birinchi), izoh ochiladi, «Esladim» darajani oshiradi,
    // «Hali eslay olmadim» o'zgartirmaydi; «Bilaman» so'zlar navbatga kirmaydi.
    void lugatTakrorlash()
    {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        auto add = [&](const QString& word, int level) {
            DictEntry e;
            e.word = word;
            e.level = level;
            e.note = word + QStringLiteral(" izohi");
            return ds.save(e);
        };
        const qint64 a = add(QStringLiteral("serendipity"), 0);
        const qint64 b = add(QStringLiteral("ubiquitous"), 1);
        add(QStringLiteral("library"), 2);
        QCOMPARE(ds.reviewQueue().size(), 2);

        DictReviewDialog d;
        d.show();
        QCOMPARE(d.total(), 2);
        QCOMPARE(d.position(), 0);
        auto* note = d.findChild<QLabel*>(QStringLiteral("ReviewNote"));
        QVERIFY(note && !note->isVisible());
        d.answer(true);                     // izoh ochilmaguncha javob qabul qilinmaydi
        QCOMPARE(d.position(), 0);
        QTest::keyClick(&d, Qt::Key_Space); // izohni ko'rsatish
        QVERIFY(d.revealed());
        QVERIFY(note->isVisible());
        QVERIFY(note->text().endsWith(QStringLiteral("izohi")));
        const QString first = d.findChild<QLabel*>(QStringLiteral("ReviewWord"))->text();
        QTest::keyClick(&d, Qt::Key_2);     // esladim
        QCOMPARE(d.position(), 1);
        const QString second = d.findChild<QLabel*>(QStringLiteral("ReviewWord"))->text();
        QVERIFY(first != second);
        d.reveal();
        d.answer(false);                    // hali eslay olmadim
        auto* summary = d.findChild<QLabel*>(QStringLiteral("ReviewSummary"));
        QVERIFY(summary && summary->isVisible());
        QVERIFY(summary->text().contains(QStringLiteral("2 ta so'zdan 1 tasini")));
        // Darajalar: eslangani bir pog'ona oshdi, eslanmagani o'zgarmadi.
        const int la = ds.entry(a)->level;
        const int lb = ds.entry(b)->level;
        QVERIFY((la == 1 && lb == 1) || (la == 0 && lb == 2));
        ds.clearAll();

        // Bo'sh navbat — tushuntirish.
        DictReviewDialog bosh;
        QCOMPARE(bosh.total(), 0);
        QVERIFY(bosh.findChild<QLabel*>(QStringLiteral("ReviewSummaryTitle"))->text().contains(QStringLiteral("yo'q")));
    }

    // Dizayn: standart Original, noma'lum qiymat Original'ga qaytadi, eski sozlamalar tegilmaydi.
    void dizaynStandartVaNomalum()
    {
        Settings& st = Settings::instance();
        st.raw().setValue(QStringLiteral("appearance/design"), QStringLiteral("yoq-bunday"));
        QCOMPARE(st.design(), QStringLiteral("original"));
        QCOMPARE(Theme::designInfo(QStringLiteral("yoq-bunday")).id, QStringLiteral("original"));
        QCOMPARE(Theme::designs().size(), 5);
        st.setTheme(QStringLiteral("light"));
        st.setNtpBackground(QStringLiteral("gradient"));
        st.setDesign(QStringLiteral("aurora"));
        QCOMPARE(st.design(), QStringLiteral("aurora"));
        QCOMPARE(Theme::instance().design(), QStringLiteral("aurora"));
        QVERIFY(Theme::instance().isDark());   // Aurora — qorong'i
        // Eski rejim va fon tanlovi o'zgarmadi; Original'ga qaytganda ular ishlaydi.
        QCOMPARE(st.theme(), QStringLiteral("light"));
        QCOMPARE(st.ntpBackground(), QStringLiteral("gradient"));
        st.setDesign(QStringLiteral("original"));
        QVERIFY(!Theme::instance().isDark());
        st.setDesign(QStringLiteral("pearl"));
        QVERIFY(!Theme::instance().isDark());
        st.setDesign(QStringLiteral("original"));
        st.setTheme(QStringLiteral("dark"));
        st.setNtpBackground(QStringLiteral("wallpaper"));
    }

    // Tanlagich: tanlash darrov ko'rsatadi, «Bekor qilish» qaytaradi, «Qo'llash» saqlaydi.
    void dizaynTanlagichBekorVaQollash()
    {
        Settings& st = Settings::instance();
        st.setDesign(QStringLiteral("original"));
        BrowserWindow w(false);
        w.resize(1200, 800);
        w.show();
        DesignPicker* p = DesignPicker::open(&w);
        QVERIFY(p);
        QCOMPARE(DesignPicker::open(&w), p);   // bitta nusxa
        p->select(QStringLiteral("eclipse"));
        QCOMPARE(Theme::instance().design(), QStringLiteral("eclipse"));   // ko'rib chiqish
        QCOMPARE(st.design(), QStringLiteral("original"));                 // hali saqlanmagan
        QTest::keyClick(p, Qt::Key_Escape);
        QVERIFY(test::waitFor([] { return DesignPicker::current() == nullptr; }, 2000));
        QCOMPARE(Theme::instance().design(), QStringLiteral("original"));
        QCOMPARE(st.design(), QStringLiteral("original"));

        p = DesignPicker::open(&w);
        QPushButton* qollash = p->applyButton();
        QVERIFY(qollash);
        QVERIFY(!qollash->isEnabled());   // hech narsa o'zgarmagan
        p->select(QStringLiteral("samarqand"));
        QVERIFY(qollash->isEnabled());
        qollash->click();
        QVERIFY(test::waitFor([] { return DesignPicker::current() == nullptr; }, 2000));
        QCOMPARE(st.design(), QStringLiteral("samarqand"));
        QCOMPARE(Theme::instance().design(), QStringLiteral("samarqand"));

        // «Original'ga qaytish» ham shu tartibda: tanlaydi, «Qo'llash» saqlaydi.
        p = DesignPicker::open(&w);
        QPushButton* orig = p->originalButton();
        QVERIFY(orig);
        orig->click();
        QCOMPARE(p->selected(), QStringLiteral("original"));
        QCOMPARE(st.design(), QStringLiteral("samarqand"));
        p->applyButton()->click();
        QVERIFY(test::waitFor([] { return DesignPicker::current() == nullptr; }, 2000));
        QCOMPARE(st.design(), QStringLiteral("original"));
    }

    // Bir xil rejimli dizaynlar orasida (Aurora → Eclipse) ham ko'rinish yangilanadi;
    // yangi varaq fonini, havola shaklini va joylashuvini o'zgartiradi.
    void dizaynAlmashtirishYangiVaraq()
    {
        Settings& st = Settings::instance();
        st.setDesign(QStringLiteral("aurora"));
        BrowserWindow w(false);
        w.resize(1440, 900);
        w.show();
        BrowserTab* t = w.addTab(QUrl());
        QVERIFY(t->newTabPage());
        NewTabPage* ntp = t->newTabPage();
        QVERIFY(test::waitFor([&] { return ntp->isVisible() && ntp->width() > 1000; }, 3000));
        QCOMPARE(ntp->wallpaperKey(), QStringLiteral(":/robin/themes/aurora.png"));

        QSignalSpy spy(&Theme::instance(), &Theme::changed);
        st.setDesign(QStringLiteral("eclipse"));
        QVERIFY(spy.count() >= 1);   // qorong'i → qorong'i ham signal beradi
        QCOMPARE(ntp->wallpaperKey(), QStringLiteral(":/robin/themes/eclipse.png"));
        QCoreApplication::processEvents();
        // Keng oynada Eclipse guruhi chapda; yon panel ochilsa — bo'sh joy markazida.
        QVERIFY(ntp->groupGeometry().left() < ntp->width() * 0.2);
        ntp->setReservedRight(420);
        QCoreApplication::processEvents();
        const QRect g = ntp->groupGeometry();
        QVERIFY(g.right() <= ntp->width() - 420);
        ntp->setReservedRight(0);

        // Pearl — tugmalar, Samarqand — doiralar: hammasi bir sahifada qayta quriladi.
        st.setDesign(QStringLiteral("pearl"));
        QCOMPARE(ntp->wallpaperKey(), QStringLiteral(":/robin/themes/pearl.png"));
        const QList<QWidget*> tugmalar = ntp->linkTiles();
        QVERIFY(!tugmalar.isEmpty());
        QVERIFY(tugmalar.first()->width() > tugmalar.first()->height() * 2);   // gorizontal tugma
        st.setDesign(QStringLiteral("samarqand"));
        const QList<QWidget*> doiralar = ntp->linkTiles();
        QVERIFY(!doiralar.isEmpty());
        QVERIFY(doiralar.first()->width() < doiralar.first()->height());

        // Havolalar nomi kesilmaydi: guruh balandligi havolalar maydonini to'liq sig'diradi.
        QList<QuickLink> l = Storage::instance().quickLinks();
        const QList<QuickLink> eski = l;
        for (int i = 0; i < 12; ++i) {
            l << QuickLink{QStringLiteral("Juda uzun nomli sinov havolasi %1").arg(i),
                           QStringLiteral("https://sinov%1.example/").arg(i)};
        }
        Storage::instance().setQuickLinks(l);
        QCoreApplication::processEvents();
        QVERIFY(ntp->linkRows() > 1);
        QVERIFY(test::waitFor([&] { return ntp->linksFit(); }, 2000));
        Storage::instance().setQuickLinks(eski);

        // Maxfiy oyna o'z ko'rinishini saqlaydi, shaxsiy havolalar ko'rinmaydi.
        BrowserWindow mw(true);
        mw.resize(1200, 800);
        mw.show();
        BrowserTab* mt = mw.addTab(QUrl());
        QVERIFY(mt->newTabPage());
        QCOMPARE(mt->newTabPage()->wallpaperKey(), QStringLiteral("maxfiy"));

        st.setDesign(QStringLiteral("original"));
        QCOMPARE(Theme::instance().design(), QStringLiteral("original"));
    }
};

int main(int argc, char* argv[])
{
    test::tempProfile();
    PageServer* server = nullptr;
    // Sinov sahifalari proksi orqali keladi (127.0.0.1 o'zi to'g'ridan-to'g'ri qoladi).
    prepareApplication();
    // Robin o'z bayroqlarini (video karta) qo'shgandan keyin o'qiymiz.
    QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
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
