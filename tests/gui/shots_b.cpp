// robin_shots_b — B bosqichi modullarining skrinshotlari (faqat sinov uchun, vaqtinchalik profilda).
// Ishlatish: tools/make_screenshots.sh <build> <papka> robin_shots_b

#include "AppInit.h"
#include "CaptureController.h"
#include "CaptureDialog.h"
#include "CaptureOverlay.h"
#include "WebPage.h"
#include <QWebEnginePage>
#include <QWebEngineScript>
#include "WebView.h"
#include "BrowserTab.h"
#include "LivePicker.h"
#include "BrowserWindow.h"
#include "DictDialog.h"
#include "DictionaryStore.h"
#include "LiveDialog.h"
#include "LiveStore.h"
#include "MemoryStore.h"
#include "Panels.h"
#include "Settings.h"
#include "SiteDialogs.h"
#include "SiteEditBar.h"
#include "SiteEditor.h"
#include "SiteStyleStore.h"
#include "Storage.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QLabel>
#include <QMouseEvent>
#include <QPointer>
#include <QTabWidget>
#include <QLayout>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>

#include <functional>

using namespace robin;

namespace {

struct Step {
    int delayMs;
    std::function<void()> run;
};

QString g_outDir;

void shot(QWidget* w, const QString& name)
{
    QScreen* s = w->screen();
    const QRect r = w->frameGeometry();
    const QPixmap p = s->grabWindow(0, r.x(), r.y(), r.width(), r.height());
    const QString path = QDir(g_outDir).filePath(name + QStringLiteral(".png"));
    p.save(path);
    qInfo("SHOT %s (%dx%d)", qPrintable(path), p.width(), p.height());
}

QUrl page(const QString& file)
{
    return QUrl(QStringLiteral("http://ensiklopediya.test/%1").arg(file));
}

void scrollSettingsTo(BrowserWindow* win, const QString& heading)
{
    for (QLabel* l : win->sidePanel()->findChildren<QLabel*>()) {
        if (l->text() == heading) {
            for (QWidget* p = l->parentWidget(); p; p = p->parentWidget()) {
                if (auto* sa = qobject_cast<QScrollArea*>(p)) {
                    // Sarlavha yuqoriga chiqsin
                    const QPoint pos = l->mapTo(sa->widget(), QPoint(0, 0));
                    sa->verticalScrollBar()->setValue(pos.y() - 8);
                    sa->horizontalScrollBar()->setValue(0);
                    if (qEnvironmentVariableIsSet("ROBIN_SHOTS_DEBUG")) {
                        qInfo("viewport %d holder %d min %d", sa->viewport()->width(), sa->widget()->width(),
                              sa->widget()->minimumSizeHint().width());
                        QLayout* lay = sa->widget()->layout();
                        for (int k = 0; k < lay->count(); ++k) {
                            QLayoutItem* li = lay->itemAt(k);
                            if (li->layout() && li->minimumSize().width() > 280) {
                                QStringList names;
                                for (int m = 0; m < li->layout()->count(); ++m) {
                                    if (QWidget* w = li->layout()->itemAt(m)->widget()) {
                                        names << QStringLiteral("%1:%2").arg(QString::fromLatin1(w->metaObject()->className())).arg(w->minimumSizeHint().width());
                                    }
                                }
                                qInfo("  layout %d min %d [%s]", k, li->minimumSize().width(), qPrintable(names.join(QLatin1Char(' '))));
                            }
                        }
                        for (QWidget* c : sa->widget()->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
                            if (c->minimumSizeHint().width() > 300) {
                                qInfo("  %s %s min %d", c->metaObject()->className(), qPrintable(c->objectName()),
                                      c->minimumSizeHint().width());
                            }
                        }
                    }
                    return;
                }
            }
        }
    }
}

LiveItem liveItem(const QString& title, const QString& value, const QString& prev, LiveKind kind, int minutesAgo)
{
    const QDateTime now = QDateTime::currentDateTime();
    LiveItem it;
    it.title = title;
    it.url = page(QStringLiteral("article.html")).toString();
    it.selector = QStringLiteral("{\"path\":\"#x\"}");
    it.kind = kind;
    it.value = value;
    it.prevValue = prev;
    it.valueAt = now.addSecs(-60 * minutesAgo);
    it.checkedAt = it.valueAt;
    it.changedAt = prev.isEmpty() ? QDateTime() : now.addSecs(-60 * (minutesAgo + 40));
    it.status = LiveStatus::Ok;
    it.intervalMin = 60;
    it.nextAt = now.addSecs(3600);
    return it;
}

} // namespace

#include <QScrollBar>

int main(int argc, char* argv[])
{
    prepareApplication();
    QApplication app(argc, argv);
    initApplication(app);
    g_outDir = qEnvironmentVariable("ROBIN_SHOTS_DIR", QStringLiteral("shots"));
    QDir().mkpath(g_outDir);

    // Xotira: yoqilgan, sinov sayti ruxsat etilgan.
    Settings::instance().setMemoryEnabled(true);
    MemoryStore& ms = MemoryStore::instance();
    if (!ms.isOpen()) {
        ms.open();
    }
    ms.allowSite(QStringLiteral("ensiklopediya.test"));

    // Jonli bosh sahifa: namunaviy qiymatlar (biri — sayt javob bermagan holat).
    LiveStore::instance().add(liveItem(QStringLiteral("Dollar kursi"), QStringLiteral("12 845,30"),
                                       QStringLiteral("12 790,10"), LiveKind::Son, 12));
    LiveStore::instance().add(liveItem(QStringLiteral("Kutubxona: kitobim"), QStringLiteral("Tayyor — olib ketishingiz mumkin"),
                                       QStringLiteral("Navbatda"), LiveKind::Matn, 25));
    LiveStore::instance().add(liveItem(QStringLiteral("Dars jadvali"),
                                       QStringLiteral("[[\"Dushanba\",\"Diskret\",\"9:00\"],[\"Seshanba\",\"Falsafa\",\"11:00\"]]"),
                                       QString(), LiveKind::Jadval, 5));
    {
        LiveItem bad = liveItem(QStringLiteral("Avia chipta narxi"), QStringLiteral("1 450 000"), QString(), LiveKind::Son, 190);
        bad.status = LiveStatus::Xato;
        bad.error = QStringLiteral("Sayt so'rovlarni vaqtincha cheklayapti (HTTP 429) — keyinroq tekshiriladi.");
        bad.checkedAt = QDateTime::currentDateTime().addSecs(-300);
        LiveStore::instance().add(bad);
    }

    auto* win = new BrowserWindow(false);
    win->setMemoryCaptureDelay(0);
    win->addTab();
    win->setGeometry(0, 0, 1440, 900);
    win->show();

    QList<Step> steps;
    // 1) Tejamkorlik sozlamalari
    steps << Step{1500, [&] {
        win->openPanel(QStringLiteral("settings"));
    }};
    steps << Step{600, [&] { scrollSettingsTo(win, QStringLiteral("TEJAMKORLIK")); }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B1_tejamkorlik_sozlamalari")); }};
    // 2) Uxlatilgan varaqlar
    steps << Step{0, [&] {
        win->sidePanel()->hide();
        win->addTab(page(QStringLiteral("page2.html")), false, false);
        win->addTab(page(QStringLiteral("nav_a.html")), false, false);
        win->addTab(page(QStringLiteral("nav_b.html")), false, false);
        win->addTab(page(QStringLiteral("memory_article.html")), true, false);
    }};
    steps << Step{4000, [&] { win->sleepIdleTabs(QDateTime::currentMSecsSinceEpoch() + 3 * 3600 * 1000, true); }};
    steps << Step{200, [&] { win->sleepIdleTabs(QDateTime::currentMSecsSinceEpoch() + 6 * 3600 * 1000, true); }};
    steps << Step{2500, [&] { shot(win, QStringLiteral("B1_uxlagan_varaqlar")); }};
    // 3) Brauzer xotirasi
    steps << Step{0, [&] {
        if (BrowserTab* t = win->currentTab()) {
            win->memoryCapture()->capture(t, true);
        }
    }};
    steps << Step{2000, [&] { win->openPanel(QStringLiteral("memory")); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("B2_xotira_paneli")); }};
    steps << Step{0, [&] {
        if (auto* e = win->sidePanel()->findChild<QLineEdit*>(QStringLiteral("MemorySearch"))) {
            e->setText(QStringLiteral("ranglar"));
        }
    }};
    steps << Step{1200, [&] { shot(win, QStringLiteral("B2_xotirada_qidiruv")); }};
    steps << Step{0, [&] {
        win->openPanel(QStringLiteral("settings"));
    }};
    steps << Step{600, [&] { scrollSettingsTo(win, QStringLiteral("BRAUZER XOTIRASI")); }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B2_xotira_sozlamalari")); }};
    // 4) Jonli bosh sahifa
    steps << Step{0, [&] {
        win->sidePanel()->hide();
        win->addTab();
    }};
    steps << Step{1500, [&] { shot(win, QStringLiteral("B3_jonli_bosh_sahifa")); }};
    steps << Step{0, [&] {
        LivePick p;
        p.url = page(QStringLiteral("article.html"));
        p.pageTitle = QStringLiteral("Valyuta kurslari — Markaziy bank");
        p.selector = QStringLiteral("{\"path\":\"#usd\"}");
        p.text = QStringLiteral("12 845,30");
        auto* d = new LiveDialog(p, win);
        d->open();
    }};
    steps << Step{900, [&] {
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (w->objectName() == QLatin1String("LiveDialog") && w->isVisible()) {
                w->move(win->geometry().center() - QPoint(w->width() / 2, w->height() / 2));
            }
        }
    }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B3_qoshish_oynasi")); }};
    steps << Step{0, [&] {
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (w->objectName() == QLatin1String("LiveDialog")) {
                w->close();
            }
        }
        win->addTab(page(QStringLiteral("live.html")));
    }};
    steps << Step{2500, [&] { win->startLivePick(); }};
    steps << Step{800, [&] {
        if (BrowserTab* t = win->currentTab(); t && t->view()) {
            t->view()->page()->runJavaScript(QStringLiteral(
                "document.getElementById('kurs').dispatchEvent(new MouseEvent('mouseover', {bubbles: true}))"),
                QWebEngineScript::ApplicationWorld);
        }
    }};
    steps << Step{900, [&] { shot(win, QStringLiteral("B3_tanlash_rejimi")); }};
    steps << Step{0, [&] {
        if (win->livePicker()) {
            win->livePicker()->cancel();
        }
        win->openPanel(QStringLiteral("settings"));
    }};
    steps << Step{600, [&] { scrollSettingsTo(win, QStringLiteral("JONLI BOSH SAHIFA")); }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B3_jonli_sozlamalari")); }};
    // 5) Saytni moslash
    auto clickIn = [win](const QString& sel) {
        if (BrowserTab* t = win->currentTab(); t && t->view()) {
            t->view()->page()->runJavaScript(QStringLiteral("document.querySelector(\"%1\").click()").arg(sel));
        }
    };
    auto centerDialog = [win](const QString& cls) {
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (QString::fromLatin1(w->metaObject()->className()).endsWith(cls) && w->isVisible()) {
                w->move(win->geometry().center() - QPoint(w->width() / 2, w->height() / 2));
            }
        }
    };
    auto closeDialogs = [](const QString& cls) {
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (QString::fromLatin1(w->metaObject()->className()).endsWith(cls)) {
                w->close();
                w->deleteLater();
            }
        }
    };
    steps << Step{0, [&] {
        win->sidePanel()->hide();
        win->addTab(page(QStringLiteral("article.html")));
    }};
    steps << Step{2500, [&] { win->startSiteEdit(); }};
    steps << Step{900, [&] { clickIn(QStringLiteral("aside")); }};
    steps << Step{500, [&] { if (auto* e = win->siteEditor()) e->hideSelected(); }};
    steps << Step{500, [&] { clickIn(QStringLiteral("main > div > p:nth-of-type(3)")); }};
    steps << Step{500, [&] { if (auto* e = win->siteEditor()) e->highlightSelected(); }};
    steps << Step{500, [&] { clickIn(QStringLiteral("main > div > p:nth-of-type(1)")); }};
    steps << Step{500, [&] {
        if (auto* e = win->siteEditor()) {
            e->addBlock(QStringLiteral("note"), QStringLiteral("Imtihon uchun: lotincha nomini yodlab olish kerak."), false);
        }
    }};
    steps << Step{500, [&] { clickIn(QStringLiteral("#tarqalishi")); }};
    steps << Step{500, [&] { if (auto* e = win->siteEditor()) e->colorSelected(QStringLiteral("#ffffff"), QStringLiteral("#2b6cb0")); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("B4_moslash_paneli")); }};
    steps << Step{0, [&] {
        auto* d = new BlockDialog(win->siteEditor() ? win->siteEditor()->selectionLabel() : QString(), win);
        if (auto* te = d->findChild<QPlainTextEdit*>()) {
            te->setPlainText(QStringLiteral("Shu bo'limni ertaga qayta o'qish"));
        }
        d->open();
    }};
    steps << Step{700, [&] { centerDialog(QStringLiteral("BlockDialog")); }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B4_blok_qoshish")); }};
    steps << Step{0, [&] {
        closeDialogs(QStringLiteral("BlockDialog"));
        if (auto* e = win->siteEditor()) {
            e->save();
        }
        win->finishSiteEdit();
    }};
    steps << Step{1200, [&] { shot(win, QStringLiteral("B4_natija")); }};
    steps << Step{0, [&] { win->addTab(page(QStringLiteral("site.html"))); }};
    steps << Step{2500, [&] { win->startSiteEdit(); }};
    steps << Step{900, [&] { clickIn(QStringLiteral("#rozilik")); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("B4_xavfli_joy")); }};
    steps << Step{0, [&] {
        if (auto* e = win->siteEditor()) {
            e->close();
        }
        const QByteArray pkg =
            "{\"format\":\"robin-site-style\",\"version\":1,\"sites\":["
            "{\"domain\":\"yangiliklar.uz\",\"rules\":["
            "{\"action\":\"hide\",\"selector\":\"#banner\",\"label\":\"yon blok «Reklama»\"},"
            "{\"action\":\"color\",\"selector\":\"main > p:nth-of-type(1)\",\"color\":\"#1f2328\",\"background\":\"#fff6d6\",\"label\":\"matn «Kirish so'zi»\"},"
            "{\"action\":\"note\",\"selector\":\"#maqola\",\"text\":\"Keyin o'qiyman\",\"label\":\"maqola\"},"
            "{\"action\":\"script\",\"selector\":\"#x\"}]},"
            "{\"domain\":\"javascript:alert(1)\",\"rules\":[{\"action\":\"hide\",\"selector\":\"#a\"}]}],"
            "\"templates\":[{\"kind\":\"note\",\"text\":\"Muhim!\"}]}";
        auto* d = new SiteImportDialog(SiteStyleStore::parsePackage(pkg), QStringLiteral("robin-moslamalar.json"), win);
        d->open();
    }};
    steps << Step{700, [&] { centerDialog(QStringLiteral("SiteImportDialog")); }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B4_import_korish")); }};
    steps << Step{0, [&] {
        closeDialogs(QStringLiteral("SiteImportDialog"));
        win->openPanel(QStringLiteral("settings"));
    }};
    steps << Step{600, [&] { scrollSettingsTo(win, QStringLiteral("SAYTNI MOSLASH")); }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B4_sozlamalar")); }};
    // B/5 — Tildan mustaqil o'qish (shaxsiy lug'at, tarjimasiz).
    steps << Step{0, [&] {
        DictionaryStore& ds = DictionaryStore::instance();
        ds.clearAll();
        auto put = [&ds](const QString& w, const QString& note, const QString& ctx, int level, const QString& src) {
            DictEntry e;
            e.word = w;
            e.note = note;
            e.context = ctx;
            e.lang = QStringLiteral("en");
            e.level = level;
            e.source = src;
            ds.save(e);
        };
        put(QStringLiteral("serendipity"), QStringLiteral("tasodifan yoqimli narsa topib olish"),
            QStringLiteral("Some call it serendipity, the happy accident of finding what you were not looking for."), 0,
            page(QStringLiteral("lugat.html")).toString());
        put(QStringLiteral("library"), QStringLiteral("kutubxona"), QStringLiteral("I spent the morning in the library."), 2,
            page(QStringLiteral("lugat.html")).toString());
        put(QStringLiteral("ubiquitous"), QStringLiteral("hamma joyda uchraydigan"),
            QStringLiteral("Smartphones are ubiquitous today."), 1, QStringLiteral("https://maqolalar.test/texnologiya"));
        put(QStringLiteral("meticulous"), QStringLiteral("o'ta sinchkov, har bir mayda narsaga e'tiborli"), QString(), 1, QString());
        win->addTab(page(QStringLiteral("lugat.html")));
    }};
    steps << Step{2500, [&] { win->openPanel(QStringLiteral("dictionary")); }};
    steps << Step{1500, [&] { shot(win, QStringLiteral("B5_lugat_paneli")); }};
    steps << Step{0, [&] {
        if (BrowserTab* t = win->currentTab(); t && t->view()) {
            t->view()->page()->runJavaScript(QStringLiteral(
                "(function(){var e=document.getElementById('ibora');var r=document.createRange();"
                "r.selectNodeContents(e);var s=getSelection();s.removeAllRanges();s.addRange(r);})()"));
        }
    }};
    steps << Step{500, [&] { win->addToDictionary(); }};
    steps << Step{900, [&] {
        for (DictDialog* d : win->findChildren<DictDialog*>()) {
            if (auto* n = d->findChild<QPlainTextEdit*>(QStringLiteral("DictNote"))) {
                n->setPlainText(QStringLiteral("biror narsani odatiy deb bilib, qadriga yetmaslik"));
            }
        }
        centerDialog(QStringLiteral("DictDialog"));
    }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B5_qoshish_oynasi")); }};
    steps << Step{0, [&] {
        for (DictDialog* d : win->findChildren<DictDialog*>()) {
            if (d->isVisible()) {
                if (auto* b = d->findChild<QPushButton*>(QStringLiteral("Primary"))) {
                    b->click();
                }
            }
        }
    }};
    steps << Step{1200, [&] { shot(win, QStringLiteral("B5_saqlangandan_keyin")); }};
    steps << Step{0, [&] { win->addTab(page(QStringLiteral("kirish.html"))); }};
    steps << Step{2500, [&] {
        if (BrowserTab* t = win->currentTab(); t && t->view()) {
            t->view()->page()->runJavaScript(QStringLiteral(
                "(function(){var e=document.querySelector('h1');var r=document.createRange();"
                "r.selectNodeContents(e);var s=getSelection();s.removeAllRanges();s.addRange(r);})()"));
        }
    }};
    steps << Step{500, [&] { win->addToDictionary(); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("B5_rad_etish")); }};
    steps << Step{0, [&] {
        const QByteArray csv =
            "soz,izoh,daraja,kontekst,til,manba\n"
            "resilient,chidamli,yangi,She is resilient.,en,https://maqolalar.test/a\n"
            "take for granted,odatiy deb bilmoq,organyapman,,en,\n"
            ",bo'sh so'z,yangi,,,\n"
            "candid,ochiq,zo'r,,en,\n"
            "serendipity,takror,yangi,,en,\n";
        auto* d = new DictImportDialog(DictionaryStore::instance().parseCsv(csv), QStringLiteral("mening-lugatim.csv"), win);
        d->open();
    }};
    steps << Step{700, [&] { centerDialog(QStringLiteral("DictImportDialog")); }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B5_import_korish")); }};
    steps << Step{0, [&] {
        closeDialogs(QStringLiteral("DictImportDialog"));
        win->openPanel(QStringLiteral("settings"));
    }};
    steps << Step{600, [&] { scrollSettingsTo(win, QStringLiteral("TILDAN MUSTAQIL O'QISH")); }};
    steps << Step{500, [&] { shot(win, QStringLiteral("B5_sozlamalar")); }};
    // 6) Alt+C — hududdan matn, kod, formula, jadval va rang olish
    const int b6Start = steps.size();
    static QRect g_rect;
    auto rectOf = [win](const QString& sel) {
        BrowserTab* t = win->currentTab();
        if (!t || !t->view()) {
            return;
        }
        QPointer<BrowserWindow> w(win);
        t->view()->page()->runJavaScript(
            QStringLiteral("(function(){var r=document.querySelector('%1').getBoundingClientRect();"
                           "return [r.left,r.top,r.width,r.height].join(',');})()").arg(sel),
            [w, t](const QVariant& v) {
                const QStringList p = v.toString().split(QLatin1Char(','));
                if (!w || p.size() != 4 || !w->captureController()->overlay()) {
                    return;
                }
                const QPoint o = t->view()->mapTo(w->captureController()->overlay()->parentWidget(), QPoint(0, 0));
                g_rect = QRectF(o.x() + p[0].toDouble(), o.y() + p[1].toDouble(), p[2].toDouble(), p[3].toDouble()).toAlignedRect();
            });
    };
    auto mouse = [win](QEvent::Type type, const QPoint& pos, Qt::MouseButtons b) {
        if (CaptureOverlay* ov = win->captureController()->overlay()) {
            QMouseEvent e(type, QPointF(pos), ov->mapToGlobal(QPointF(pos)), Qt::LeftButton, b, Qt::NoModifier);
            QApplication::sendEvent(ov, &e);
        }
    };
    auto drag = [mouse](const QRect& r) {
        mouse(QEvent::MouseButtonPress, r.topLeft(), Qt::LeftButton);
        mouse(QEvent::MouseMove, r.center(), Qt::LeftButton);
        mouse(QEvent::MouseMove, r.bottomRight(), Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease, r.bottomRight(), Qt::NoButton);
    };
    auto showTab = [](const QString& prefix) {
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (auto* d = qobject_cast<CaptureDialog*>(w); d && d->isVisible()) {
                if (auto* tw = d->findChild<QTabWidget*>(QStringLiteral("CaptureTabs"))) {
                    for (int i = 0; i < tw->count(); ++i) {
                        if (tw->tabText(i).startsWith(prefix)) {
                            tw->setCurrentIndex(i);
                        }
                    }
                }
            }
        }
    };
    steps << Step{0, [&] {
        closeDialogs(QStringLiteral("DictImportDialog"));
        win->sidePanel()->hide();
        win->addTab(page(QStringLiteral("hudud.html")));
    }};
    steps << Step{2500, [&] { win->startCapture(); rectOf(QStringLiteral("#ichi")); }};
    steps << Step{400, [&] {
        // Belgilash jarayoni: tugma hali qo'yib yuborilmagan.
        const QRect r = g_rect;
        mouse(QEvent::MouseButtonPress, QPoint(r.left() - 6, r.top() + 2), Qt::LeftButton);
        mouse(QEvent::MouseMove, QPoint(r.left() + 420, r.top() + 150), Qt::LeftButton);
        mouse(QEvent::MouseMove, QPoint(r.left() + 600, r.top() + 196), Qt::LeftButton);
    }};
    steps << Step{400, [&] { shot(win, QStringLiteral("B6_hudud_belgilash")); }};
    steps << Step{0, [&] { mouse(QEvent::MouseButtonRelease, QPoint(g_rect.left() + 600, g_rect.top() + 196), Qt::NoButton); }};
    steps << Step{900, [&] { centerDialog(QStringLiteral("CaptureDialog")); }};
    steps << Step{400, [&] { shot(win, QStringLiteral("B6_matn_va_kod")); }};
    steps << Step{0, [&] {
        closeDialogs(QStringLiteral("CaptureDialog"));
        win->startCapture();
        rectOf(QStringLiteral("#jadval"));
    }};
    steps << Step{400, [&] { drag(g_rect.adjusted(-4, -4, 4, 4)); }};
    steps << Step{900, [&] {
        centerDialog(QStringLiteral("CaptureDialog"));
        showTab(QStringLiteral("Jadval"));
    }};
    steps << Step{400, [&] { shot(win, QStringLiteral("B6_jadval")); }};
    steps << Step{0, [&] {
        closeDialogs(QStringLiteral("CaptureDialog"));
        win->startCapture();
        rectOf(QStringLiteral("#formula"));
    }};
    steps << Step{400, [&] { drag(g_rect.adjusted(-4, -4, 4, 4)); }};
    steps << Step{900, [&] {
        centerDialog(QStringLiteral("CaptureDialog"));
        showTab(QStringLiteral("Formula"));
    }};
    steps << Step{400, [&] { shot(win, QStringLiteral("B6_formula")); }};
    steps << Step{0, [&] {
        closeDialogs(QStringLiteral("CaptureDialog"));
        win->startCapture();
        rectOf(QStringLiteral("#rang"));
    }};
    steps << Step{400, [&] {
        // Ikkala rangli kvadratni o'z ichiga olgan hudud — asosiy ranglar ro'yxati.
        drag(QRect(g_rect.topLeft() - QPoint(6, 6), g_rect.bottomRight() + QPoint(6, 150)));
    }};
    steps << Step{900, [&] {
        centerDialog(QStringLiteral("CaptureDialog"));
        showTab(QStringLiteral("Ranglar"));
    }};
    steps << Step{400, [&] { shot(win, QStringLiteral("B6_ranglar")); }};
    steps << Step{0, [&] {
        closeDialogs(QStringLiteral("CaptureDialog"));
        win->addTab(page(QStringLiteral("kirish.html")));
    }};
    steps << Step{2500, [&] { win->startCapture(); }};
    steps << Step{900, [&] { shot(win, QStringLiteral("B6_rad_etish")); }};
    steps << Step{300, [&] { app.quit(); }};
    const int startAt = qEnvironmentVariable("ROBIN_SHOTS_ONLY") == QLatin1String("B6") ? b6Start : 0;

    auto runner = std::make_shared<std::function<void(int)>>();
    *runner = [&steps, runner](int i) {
        if (i >= steps.size()) {
            return;
        }
        QTimer::singleShot(steps[i].delayMs, [&steps, runner, i] {
            steps[i].run();
            (*runner)(i + 1);
        });
    };
    (*runner)(startAt);
    const int rc = app.exec();
    shutdownApplication();
    return rc;
}
