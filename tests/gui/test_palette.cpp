// Ctrl+K buyruqlar paneli: tartib (varaqlar → xatcho'plar → amallar) va qidiruv.
#include "AppInit.h"
#include "CommandPalette.h"
#include "TestSupport.h"

#include <QApplication>
#include <QLineEdit>
#include <QTest>

using namespace robin;

namespace {
PaletteItem item(PaletteItem::Kind k, const QString& t, const QString& sub = {})
{
    PaletteItem i;
    i.kind = k;
    i.title = t;
    i.subtitle = sub;
    return i;
}
} // namespace

class PaletteTest : public QObject {
    Q_OBJECT
private slots:
    void tartib()
    {
        // Ataylab aralash berilgan — natija baribir varaq, xatcho'p, amal tartibida.
        const QList<PaletteItem> all = {
            item(PaletteItem::Kind::Amal, QStringLiteral("Robin haqida")),
            item(PaletteItem::Kind::Xatchop, QStringLiteral("Robin qushi"), QStringLiteral("https://uz.wikipedia.org/wiki/Robin")),
            item(PaletteItem::Kind::Varaq, QStringLiteral("Robin — GitHub"), QStringLiteral("https://github.com/robin")),
            item(PaletteItem::Kind::Amal, QStringLiteral("Yangi varaq"), QStringLiteral("Ctrl+T")),
        };
        const auto r = CommandPalette::filter(all, QStringLiteral("robin"));
        QCOMPARE(r.size(), 3);
        QCOMPARE(r[0].kind, PaletteItem::Kind::Varaq);
        QCOMPARE(r[1].kind, PaletteItem::Kind::Xatchop);
        QCOMPARE(r[2].kind, PaletteItem::Kind::Amal);
    }

    void manzilBoyichaQidiruv()
    {
        const QList<PaletteItem> all = {
            item(PaletteItem::Kind::Varaq, QStringLiteral("Bosh sahifa"), QStringLiteral("https://kun.uz/")),
            item(PaletteItem::Kind::Varaq, QStringLiteral("Boshqa"), QStringLiteral("https://github.com/")),
        };
        const auto r = CommandPalette::filter(all, QStringLiteral("kun"));
        QCOMPARE(r.size(), 1);
        QCOMPARE(r[0].title, QStringLiteral("Bosh sahifa"));
    }

    void birNechaSoz()
    {
        const QList<PaletteItem> all = {
            item(PaletteItem::Kind::Amal, QStringLiteral("Mavzu: yorug'")),
            item(PaletteItem::Kind::Amal, QStringLiteral("Mavzu: qorong'i")),
        };
        const auto r = CommandPalette::filter(all, QStringLiteral("mavzu yorug"));
        QCOMPARE(r.size(), 1);
    }

    void boshSorovdaXatchoplarCheklanadi()
    {
        QList<PaletteItem> all;
        for (int i = 0; i < 12; ++i) {
            all << item(PaletteItem::Kind::Xatchop, QStringLiteral("X%1").arg(i));
        }
        all << item(PaletteItem::Kind::Amal, QStringLiteral("Sozlamalar"));
        const auto r = CommandPalette::filter(all, QString());
        QCOMPARE(r.size(), 6);   // 5 ta xatcho'p + amal
        QCOMPARE(r.last().title, QStringLiteral("Sozlamalar"));
    }

    // C12: tutuq belgisining turi va harf registri xalal bermaydi.
    void tutuqTurlari()
    {
        const QList<PaletteItem> all = {
            item(PaletteItem::Kind::Xatchop, QStringLiteral("O\u2018qish ro\u2018yxati"), QStringLiteral("https://kitob.example/")),
            item(PaletteItem::Kind::Xatchop, QStringLiteral("Boshqa"), QStringLiteral("https://boshqa.example/")),
        };
        for (const QString& q : {QStringLiteral("O'qish"), QStringLiteral("o\u2018qish"), QStringLiteral("O\u02BBQISH"),
                                 QStringLiteral("oqish royxati")}) {
            const auto r = CommandPalette::filter(all, q);
            QCOMPARE(r.size(), 1);
            QCOMPARE(r[0].subtitle, QStringLiteral("https://kitob.example/"));
        }
    }

    // C12: 50 varaq ochiq — aynan nomi yozilgan amal birinchi turadi; bo'sh so'rovda varaqlar cheklanadi.
    void koPVaraqdaAmalYuqorida()
    {
        QList<PaletteItem> all;
        for (int i = 0; i < 50; ++i) {
            all << item(PaletteItem::Kind::Varaq, QStringLiteral("Sozlamalar bo'yicha maqola %1").arg(i),
                        QStringLiteral("https://m.example/%1").arg(i));
        }
        all << item(PaletteItem::Kind::Amal, QStringLiteral("Yangi varaq"), QStringLiteral("Ctrl+T"));
        all << item(PaletteItem::Kind::Amal, QStringLiteral("Sozlamalar"), QStringLiteral("Ctrl+,"));
        const auto r = CommandPalette::filter(all, QStringLiteral("sozlamalar"));
        QCOMPARE(r.size(), 51);
        QCOMPARE(r[0].kind, PaletteItem::Kind::Amal);
        QCOMPARE(r[0].title, QStringLiteral("Sozlamalar"));
        int hidden = 0;
        const auto e = CommandPalette::filter(all, QString(), &hidden);
        QCOMPARE(e.size(), CommandPalette::kEmptyTabLimit + 2);
        QCOMPARE(hidden, 50 - CommandPalette::kEmptyTabLimit);
        QCOMPARE(e.last().title, QStringLiteral("Sozlamalar"));
    }

    // C12: faqat klaviatura — Ctrl+K oynasi ochiladi, nom yoziladi, Enter amalni bajaradi.
    void klaviaturadanIshgaTushirish()
    {
        QWidget host;
        host.resize(900, 700);
        auto* p = new CommandPalette(&host);
        int ran = 0;
        p->setSource([&] {
            QList<PaletteItem> all;
            for (int i = 0; i < 50; ++i) {
                all << item(PaletteItem::Kind::Varaq, QStringLiteral("Sozlamalar maqola %1").arg(i));
            }
            PaletteItem a = item(PaletteItem::Kind::Amal, QStringLiteral("Sozlamalar"));
            a.run = [&] { ++ran; };
            all << a;
            return all;
        });
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        p->open();
        auto* edit = p->findChild<QLineEdit*>(QStringLiteral("PaletteEdit"));
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("sozlamalar"));
        QTest::keyClick(edit, Qt::Key_Return);
        QCOMPARE(ran, 1);
        QVERIFY(!p->isVisible());
    }

    void hechNarsaTopilmadi()
    {
        const QList<PaletteItem> all = {item(PaletteItem::Kind::Amal, QStringLiteral("Tarix"))};
        QVERIFY(CommandPalette::filter(all, QStringLiteral("zzzz")).isEmpty());
    }
};

ROBIN_TEST_MAIN(PaletteTest)
#include "test_palette.moc"
