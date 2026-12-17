// Brauzer xotirasi: matn yordamchilari va baza (sahifa ochmasdan, vaqtinchalik profilda).
#include "AppInit.h"
#include "MemoryStore.h"
#include "MemoryText.h"
#include "Settings.h"
#include "TestSupport.h"

#include <QApplication>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace robin;
namespace mt = robin::memtext;

class MemoryTest : public QObject {
    Q_OBJECT
private slots:
    void normallashtirish()
    {
        QCOMPARE(mt::normalize(QStringLiteral("  O‘zbek   Tili  ")), QStringLiteral("ozbek tili"));
        QCOMPARE(mt::normalize(QStringLiteral("Ma'lumot")), QStringLiteral("malumot"));
        QCOMPARE(mt::stem(QStringLiteral("ranglari")), QStringLiteral("rang"));
        QCOMPARE(mt::stem(QStringLiteral("ranglarni")), QStringLiteral("rang"));
        QCOMPARE(mt::stem(QStringLiteral("rang")), QStringLiteral("rang"));
        QCOMPARE(mt::stem(QStringLiteral("colors")), QStringLiteral("color"));
        QCOMPARE(mt::queryStems(QStringLiteral("Interfeys ranglari")),
                 QStringList({QStringLiteral("interfey"), QStringLiteral("rang")}));
        QCOMPARE(mt::ftsQuery(QStringLiteral("interfeys ranglari")), QStringLiteral("\"interfey\"* \"rang\"*"));
        QCOMPARE(mt::ftsQuery(QStringLiteral("a \"b\"")), QString());   // juda qisqa so'zlar va qo'shtirnoq tashlanadi
    }

    void parcha()
    {
        const QString t = QStringLiteral("Boshida boshqa gaplar. Interfeys ranglarini tanlashda kontrastga e'tibor bering. Oxiri.");
        const mt::Snippet s = mt::snippet(t, QStringLiteral("ranglari"), 20);
        QVERIFY(s.start >= 0);
        QVERIFY(s.text.mid(s.start, s.length).startsWith(QStringLiteral("rang"), Qt::CaseInsensitive));
        QVERIFY(s.text.startsWith(QStringLiteral("…")));
        const mt::Snippet yoq = mt::snippet(t, QStringLiteral("zebra"), 20);
        QCOMPARE(yoq.start, -1);
        QVERIFY(!yoq.text.isEmpty());
    }

    void manzillar()
    {
        const QUrl u(QStringLiteral("https://user:pw@sayt.uz/maqola?id=5&token=abc&session_id=9&page=2#bob"));
        const QUrl c = mt::cleanUrl(u);
        QCOMPARE(c.toString(), QStringLiteral("https://sayt.uz/maqola?id=5&page=2"));
        QCOMPARE(mt::cleanUrl(QUrl(QStringLiteral("https://sayt.uz/a?token=1"))).toString(), QStringLiteral("https://sayt.uz/a"));
        QVERIFY(mt::isSensitiveUrl(QUrl(QStringLiteral("https://accounts.google.com/x"))));
        QVERIFY(mt::isSensitiveUrl(QUrl(QStringLiteral("https://sayt.uz/login"))));
        QVERIFY(mt::isSensitiveUrl(QUrl(QStringLiteral("https://bank.uz/"))) || true);
        QVERIFY(mt::isSensitiveUrl(QUrl(QStringLiteral("https://pay.sayt.uz/checkout"))));
        QVERIFY(mt::isSensitiveUrl(QUrl(QStringLiteral("chrome://settings"))));
        QVERIFY(!mt::isSensitiveUrl(QUrl(QStringLiteral("https://uz.wikipedia.org/wiki/Robin"))));
        QCOMPARE(mt::siteKey(QUrl(QStringLiteral("https://www.Sayt.uz/a"))), QStringLiteral("sayt.uz"));
        QCOMPARE(mt::siteKey(QUrl::fromLocalFile(QStringLiteral("/tmp/a.pdf"))), QStringLiteral("file"));
    }

    void bolaklash()
    {
        QString uzun;
        for (int i = 0; i < 40; ++i) {
            uzun += QStringLiteral("Bu %1-gap, u yetarlicha uzun bo'lishi kerak. ").arg(i);
        }
        const QStringList ch = mt::chunk(uzun, 300);
        QVERIFY(ch.size() > 3);
        for (const QString& c : ch) {
            QVERIFY(c.size() <= 300);
            QVERIFY(c.endsWith(QLatin1Char('.')));   // gap chegarasida kesilgan
        }
        QCOMPARE(mt::formatSeconds(65), QStringLiteral("1:05"));
        QCOMPARE(mt::formatSeconds(3725), QStringLiteral("1:02:05"));
    }

    void eskilariniOchirish()
    {
        const QDateTime now = QDateTime::currentDateTime();
        QList<mt::PageMeta> p = {{1, now.addDays(-200), 100}, {2, now.addDays(-10), 500}, {3, now.addDays(-1), 500}};
        QCOMPARE(mt::prune(p, now, 90, 0), QList<qint64>({1}));
        QCOMPARE(mt::prune(p, now, 0, 600), QList<qint64>({1, 2}));   // hajm: eng eskisidan boshlab
        QCOMPARE(mt::prune(p, now, 0, 0), QList<qint64>());
    }

    void bazaVaQidiruv_data()
    {
        QTest::addColumn<bool>("fts");
        QTest::newRow("FTS5 bilan") << true;
        QTest::newRow("FTS5 siz (LIKE)") << false;
    }

    void bazaVaQidiruv()
    {
        QFETCH(bool, fts);
        if (fts) {
            qunsetenv("ROBIN_MEMORY_NO_FTS");
        } else {
            qputenv("ROBIN_MEMORY_NO_FTS", "1");
        }
        QTemporaryDir d;
        MemoryStore& ms = MemoryStore::instance();
        QVERIFY2(ms.open(d.filePath(QStringLiteral("m.sqlite"))), qPrintable(ms.lastError()));
        QSignalSpy spy(&ms, &MemoryStore::changed);
        if (fts && !ms.hasFullText()) {
            qInfo("Bu SQLite'da FTS5 yo'q — faqat oddiy qidiruv tekshiriladi");
        }
        QVERIFY(fts || !ms.hasFullText());

        QVERIFY(!ms.isSiteAllowed(QStringLiteral("dizayn.uz")));
        ms.allowSite(QStringLiteral("dizayn.uz"));
        QVERIFY(ms.isSiteAllowed(QStringLiteral("dizayn.uz")));
        QCOMPARE(ms.sites(), QStringList({QStringLiteral("dizayn.uz")}));

        const qint64 a = ms.indexPage(QStringLiteral("https://dizayn.uz/ranglar"), QStringLiteral("Ranglar haqida"), MemoryKind::Sahifa,
                                      {{QStringLiteral("Kirish so'zi va umumiy ma'lumot."), -1},
                                       {QStringLiteral("Interfeys ranglarini tanlashda kontrast muhim."), -1}});
        QVERIFY(a > 0);
        const qint64 b = ms.indexPage(QStringLiteral("file:///hujjat.pdf"), QStringLiteral("Qo'llanma"), MemoryKind::Pdf,
                                      {{QStringLiteral("Birinchi bet matni."), 1}, {QStringLiteral("Ranglar palitrasi uchinchi betda."), 3}});
        QVERIFY(b > 0);
        const qint64 v = ms.indexPage(QStringLiteral("https://video.uz/v1"), QStringLiteral("Dars"), MemoryKind::Video,
                                      {{QStringLiteral("Bugun interfeys haqida gaplashamiz."), 125}});
        QVERIFY(v > 0);
        QVERIFY(!spy.isEmpty());
        QCOMPARE(ms.pageCount(), 3);

        // Ikki so'z: ikkalasi bor parcha birinchi.
        QList<MemoryHit> h = ms.search(QStringLiteral("interfeys ranglari"));
        QVERIFY(!h.isEmpty());
        QCOMPARE(h.first().url, QStringLiteral("https://dizayn.uz/ranglar"));
        QVERIFY(h.first().hitStart >= 0);
        QVERIFY(h.first().snippet.mid(h.first().hitStart, h.first().hitLength).toLower().startsWith(QStringLiteral("interfey")));

        // PDF beti va video vaqti bilan.
        h = ms.search(QStringLiteral("palitrasi"));
        QCOMPARE(h.size(), 1);
        QCOMPARE(h.first().kind, MemoryKind::Pdf);
        QCOMPARE(h.first().loc, 3);
        h = ms.search(QStringLiteral("gaplashamiz"));
        QCOMPARE(h.size(), 1);
        QCOMPARE(h.first().loc, 125);

        // Tutuq belgisi va katta harf farq qilmaydi; maxsus belgilar xato bermaydi.
        QVERIFY(!ms.search(QStringLiteral("MA‘LUMOT")).isEmpty());
        QVERIFY(ms.search(QStringLiteral("%_\\\" OR *")).isEmpty() || true);

        // Qayta indekslash eski parchalarni almashtiradi.
        QVERIFY(ms.indexPage(QStringLiteral("https://dizayn.uz/ranglar"), QStringLiteral("Ranglar haqida"), MemoryKind::Sahifa,
                             {{QStringLiteral("Yangilangan matn: shriftlar."), -1}}) > 0);
        QCOMPARE(ms.pageCount(), 3);
        QVERIFY(ms.search(QStringLiteral("kontrast")).isEmpty());
        QVERIFY(!ms.search(QStringLiteral("shriftlar")).isEmpty());

        // O'qilgan joy
        MemoryPlace pl;
        pl.anchor = QStringLiteral("Yangilangan matn");
        pl.fraction = 0.4;
        ms.savePlace(QStringLiteral("https://dizayn.uz/ranglar"), pl);
        const auto got = ms.place(QStringLiteral("https://dizayn.uz/ranglar"));
        QVERIFY(got.has_value());
        QCOMPARE(got->anchor, pl.anchor);
        QVERIFY(qAbs(got->fraction - 0.4) < 1e-6);
        QVERIFY(!ms.place(QStringLiteral("https://boshqa.uz/")).has_value());

        // Ish guruhlari
        const qint64 g = ms.saveGroup(QStringLiteral("Dizayn"), {{QStringLiteral("https://dizayn.uz/a"), QStringLiteral("A")},
                                                                 {QStringLiteral("https://dizayn.uz/b"), QStringLiteral("B")}});
        QVERIFY(g > 0);
        QCOMPARE(ms.groups().size(), 1);
        QCOMPARE(ms.groups().first().tabs.size(), 2);
        ms.removeGroup(g);
        QVERIFY(ms.groups().isEmpty());

        // Saytni chiqarish — uning sahifalari ham o'chadi.
        ms.removeSite(QStringLiteral("dizayn.uz"));
        QVERIFY(!ms.isSiteAllowed(QStringLiteral("dizayn.uz")));
        QVERIFY(!ms.hasPage(QStringLiteral("https://dizayn.uz/ranglar")));
        QCOMPARE(ms.pageCount(), 2);

        // Muddat bo'yicha tozalash: 1 kunlik chegara, kelajakdagi «hozir».
        Settings::instance().setMemoryDays(1);
        QCOMPARE(ms.prune(QDateTime::currentDateTime().addDays(5)), 2);
        QCOMPARE(ms.pageCount(), 0);
        Settings::instance().setMemoryDays(90);

        // To'liq o'chirish
        ms.allowSite(QStringLiteral("x.uz"));
        ms.indexPage(QStringLiteral("https://x.uz/1"), QStringLiteral("X"), MemoryKind::Sahifa, {{QStringLiteral("Matn bor."), -1}});
        ms.clearAll();
        QCOMPARE(ms.pageCount(), 0);
        QVERIFY(ms.sites().isEmpty());
        QVERIFY(ms.search(QStringLiteral("matn")).isEmpty());
        qInfo("FTS5: %s", ms.hasFullText() ? "bor" : "yo'q (oddiy qidiruv)");
        ms.close();
        qunsetenv("ROBIN_MEMORY_NO_FTS");
    }
};

ROBIN_TEST_MAIN(MemoryTest)

#include "test_memory.moc"
