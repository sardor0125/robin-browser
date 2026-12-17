// Manzil satri va yangi varaq qidiruvining umumiy mantig'i (UrlInput) sinovlari.
#include "AppInit.h"
#include "TestSupport.h"
#include "UrlInput.h"

#include <QApplication>
#include <QTest>
#include <QUrlQuery>

using robin::UrlInput;
using robin::UrlInputResult;

namespace {
const QString kGoogle = QStringLiteral("https://www.google.com/search?q=%1");
}

class UrlInputTest : public QObject {
    Q_OBJECT
private slots:
    void bosh()
    {
        QCOMPARE(UrlInput::resolve(QStringLiteral("   "), kGoogle).kind, UrlInputResult::Kind::Bosh);
    }

    void manzillar_data()
    {
        QTest::addColumn<QString>("kirish");
        QTest::addColumn<QString>("kutilgan");
        QTest::newRow("domen -> https") << "example.com" << "https://example.com";
        QTest::newRow("yo'l bilan") << "uz.wikipedia.org/wiki/Robin" << "https://uz.wikipedia.org/wiki/Robin";
        QTest::newRow("to'liq https") << "https://github.com/qt" << "https://github.com/qt";
        QTest::newRow("http saqlanadi") << "http://neverssl.com" << "http://neverssl.com";
        QTest::newRow("localhost -> http") << "localhost" << "http://localhost";
        QTest::newRow("localhost port") << "localhost:8080/api" << "http://localhost:8080/api";
        QTest::newRow("127.0.0.1") << "127.0.0.1:3000" << "http://127.0.0.1:3000";
        QTest::newRow("192.168") << "192.168.1.10" << "http://192.168.1.10";
        QTest::newRow("10.x") << "10.0.0.5:8443" << "http://10.0.0.5:8443";
        QTest::newRow("nom.local") << "printer.local" << "http://printer.local";
        QTest::newRow("bir so'z + port") << "nas:5000" << "http://nas:5000";
        QTest::newRow("IPv6") << "[::1]:8000" << "http://[::1]:8000";
        QTest::newRow("kun.uz") << "kun.uz" << "https://kun.uz";
    }
    void manzillar()
    {
        QFETCH(QString, kirish);
        QFETCH(QString, kutilgan);
        const auto r = UrlInput::resolve(kirish, kGoogle);
        QCOMPARE(r.kind, UrlInputResult::Kind::Manzil);
        QCOMPARE(r.url, QUrl(kutilgan));
    }

    void tekshiruv_sahifalari()
    {
        // chrome://gpu qidiruvga yuborilmasligi kerak (video karta holatini ko'rish uchun).
        const auto gpu = UrlInput::resolve(QStringLiteral("chrome://gpu"), kGoogle);
        QCOMPARE(gpu.kind, UrlInputResult::Kind::Manzil);
        QCOMPARE(gpu.url, QUrl(QStringLiteral("chrome://gpu")));
        QCOMPARE(UrlInput::resolve(QStringLiteral("CHROME://version"), kGoogle).kind, UrlInputResult::Kind::Manzil);
        QVERIFY(UrlInput::isDiagnosticPage(QUrl(QStringLiteral("chrome://gpu"))));
        // Ro'yxatda yo'q ichki sahifalar va boshqa sxemalar ochilmaydi.
        QCOMPARE(UrlInput::resolve(QStringLiteral("chrome://settings"), kGoogle).kind, UrlInputResult::Kind::Qidiruv);
        QVERIFY(!UrlInput::isDiagnosticPage(QUrl(QStringLiteral("chrome://flags"))));
        QVERIFY(!UrlInput::isDiagnosticPage(QUrl(QStringLiteral("https://gpu"))));
    }

    void qidiruv_utf8()
    {
        // Talabdagi sinov: "C++ ro'yxat & iterator" to'g'ri kodlanishi kerak.
        const auto r = UrlInput::resolve(QStringLiteral("C++ ro'yxat & iterator"), kGoogle);
        QCOMPARE(r.kind, UrlInputResult::Kind::Qidiruv);
        QCOMPARE(r.url.host(), QStringLiteral("www.google.com"));
        const QString q = QUrlQuery(r.url).queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded);
        QCOMPARE(q, QStringLiteral("C++ ro'yxat & iterator"));
        // "&" va "+" so'rovni buzmasligi kerak
        QVERIFY(r.url.toString(QUrl::FullyEncoded).contains(QStringLiteral("C%2B%2B")));
        QVERIFY(r.url.toString(QUrl::FullyEncoded).contains(QStringLiteral("%26")));
    }

    void qidiruv_kirill_va_tutuq()
    {
        const auto r = UrlInput::resolve(QStringLiteral("Тошкент об-ҳаво ‘bugun’"), kGoogle);
        QCOMPARE(r.kind, UrlInputResult::Kind::Qidiruv);
        QCOMPARE(QUrlQuery(r.url).queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded),
                 QStringLiteral("Тошкент об-ҳаво ‘bugun’"));
    }

    void qidiruvga_ketadiganlar_data()
    {
        QTest::addColumn<QString>("kirish");
        QTest::newRow("oddiy so'z") << "robin";
        QTest::newRow("gap") << "qt webengine nima";
        QTest::newRow("raqam") << "3";
        QTest::newRow("noma'lum nuqtali so'z") << "main.cpp";
        QTest::newRow("javascript sxema") << "javascript:alert(1)";
        QTest::newRow("data sxema") << "data:text/html,salom";
    }
    void qidiruvga_ketadiganlar()
    {
        QFETCH(QString, kirish);
        QCOMPARE(UrlInput::resolve(kirish, kGoogle).kind, UrlInputResult::Kind::Qidiruv);
    }

    // B04: noaniq "nom.zona" — qidiruv, lekin manzil tanlovi ham beriladi.
    void noaniq_manzil()
    {
        const auto r = UrlInput::resolve(QStringLiteral("example.design"), kGoogle);
        QCOMPARE(r.kind, UrlInputResult::Kind::Qidiruv);
        QCOMPARE(UrlInput::addressAlternative(QStringLiteral("example.design")),
                 QUrl(QStringLiteral("https://example.design")));
        // Yo'l bor — aniq manzil, tanlov kerak emas.
        QCOMPARE(UrlInput::resolve(QStringLiteral("example.design/docs"), kGoogle).kind, UrlInputResult::Kind::Manzil);
        QVERIFY(UrlInput::addressAlternative(QStringLiteral("example.design/docs")).isEmpty());
        // Ma'lum zona — manzil.
        QCOMPARE(UrlInput::resolve(QStringLiteral("example.uz"), kGoogle).kind, UrlInputResult::Kind::Manzil);
        QVERIFY(UrlInput::addressAlternative(QStringLiteral("example.uz")).isEmpty());
        // Son va ikki so'z — faqat qidiruv.
        QCOMPARE(UrlInput::resolve(QStringLiteral("3.14"), kGoogle).kind, UrlInputResult::Kind::Qidiruv);
        QVERIFY(UrlInput::addressAlternative(QStringLiteral("3.14")).isEmpty());
        QCOMPARE(UrlInput::resolve(QStringLiteral("toshkent ob-havo"), kGoogle).kind, UrlInputResult::Kind::Qidiruv);
        QVERIFY(UrlInput::addressAlternative(QStringLiteral("toshkent ob-havo")).isEmpty());
        QVERIFY(UrlInput::addressAlternative(QStringLiteral("salom.")).isEmpty());
    }

    void ichki_hostlar_qidiruvga_ketmaydi()
    {
        for (const char* h : {"localhost", "127.0.0.1", "192.168.0.1", "10.1.2.3", "172.20.0.1", "router.lan",
                              "nas.local", "[::1]", "fd00::1"}) {
            QVERIFY2(UrlInput::isPrivateHost(QString::fromLatin1(h)), h);
        }
        QVERIFY(!UrlInput::isPrivateHost(QStringLiteral("github.com")));
        QVERIFY(!UrlInput::isPrivateHost(QStringLiteral("8.8.8.8")));
        QVERIFY(!UrlInput::isPrivateHost(QStringLiteral("172.32.0.1")));
    }

    void sxemalar()
    {
        QVERIFY(UrlInput::isAllowedScheme(QStringLiteral("HTTPS")));
        QVERIFY(UrlInput::isAllowedScheme(QStringLiteral("file")));
        QVERIFY(!UrlInput::isAllowedScheme(QStringLiteral("javascript")));
        QVERIFY(!UrlInput::isAllowedScheme(QStringLiteral("data")));
        QVERIFY(!UrlInput::isAllowedScheme(QStringLiteral("chrome")));
    }
};

ROBIN_TEST_MAIN(UrlInputTest)
#include "test_urlinput.moc"
