// Robin tezligini o'lchaydi: ishga tushish bosqichlari, saytlar yuklanishi, varaq almashtirish,
// interfeys oqimining qotishi. Natija JSON. Faqat sinov uchun (paketga kirmaydi).
//
//   robin_perf --out natija.json https://example.com https://en.wikipedia.org/wiki/Tashkent
//   robin_perf --tabs 10 --out natija.json file:///.../sahifa.html   (D06: N varaq birga ochiladi)
//
// Vaqtinchalik profil: ROBIN_PROFILE_DIR muhit o'zgaruvchisi bilan beriladi.

#include "PerfCommon.h"

#include "AppInit.h"
#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "ProcessStats.h"

#include <QApplication>
#include "WebPage.h"
#include "WebView.h"

#include <QWebEnginePage>

#include <functional>

using namespace robin;

static const double kStart = perf::nowMs();   // statik boshlanish nuqtasi

int main(int argc, char* argv[])
{
    QJsonObject out;
    out.insert(QStringLiteral("dastur"), QStringLiteral("robin"));
    const double tMain = perf::nowMs();
    prepareApplication();
    perf::TimingApplication app(argc, argv);
    const double tApp = perf::nowMs();
    initApplication(app);
    const double tInit = perf::nowMs();

    auto* w = new BrowserWindow(false);
    w->addTab();
    const double tWindow = perf::nowMs();
    w->show();
    const double tShow = perf::nowMs();

    const QStringList args = app.arguments();
    const QStringList urls = perf::urlsFromArgs(args);
    const QString outFile = perf::outPath(args);
    if (const QString gpu = perf::gpuPath(args); !gpu.isEmpty()) {
        // Faqat video karta holatini yozib chiqish rejimi.
        perf::dumpGpu(gpu, [&app] { app.quit(); });
        return app.exec();
    }

    if (const int nTabs = perf::tabsCount(args); nTabs > 0 && !urls.isEmpty()) {
        // D06: bir xil sahifa N ta varaqda birga ochiladi; hammasi yuklanguncha vaqt va keyingi xotira.
        QTimer::singleShot(0, &app, [&, w, nTabs, tMain] {
            const double firstFrame = perf::nowMs() - tMain;
            const double t0 = perf::nowMs();
            auto left = std::make_shared<int>(nTabs);
            auto okCount = std::make_shared<int>(0);
            auto finished = std::make_shared<bool>(false);
            auto report = [&, w, nTabs, t0, firstFrame, okCount, finished] {
                if (*finished) {
                    return;
                }
                *finished = true;
                const double all = perf::nowMs() - t0;
                QTimer::singleShot(2000, w, [&, nTabs, all, firstFrame, okCount] {
                    const MemoryUsage mu = ProcessStats::memory();
                    QJsonObject o;
                    o.insert(QStringLiteral("dastur"), QStringLiteral("robin"));
                    o.insert(QStringLiteral("varaqlar"), nTabs);
                    o.insert(QStringLiteral("yuklangan"), *okCount);
                    o.insert(QStringLiteral("birinchi_kadr_ms"), firstFrame);
                    o.insert(QStringLiteral("hammasi_yuklandi_ms"), all);
                    o.insert(QStringLiteral("xotira_mb"), mu.ok ? double(mu.bytes) / (1024.0 * 1024.0) : -1.0);
                    o.insert(QStringLiteral("xotira_turi"), ProcessStats::memoryKind());
                    o.insert(QStringLiteral("jarayonlar"), mu.processes);
                    perf::write(outFile, o);
                    QApplication::quit();
                });
            };
            const QUrl u = QUrl::fromUserInput(urls.first());
            for (int i = 0; i < nTabs; ++i) {
                BrowserTab* tab = w->addTab(u, i == 0, false);
                auto once = std::make_shared<bool>(false);
                if (QWebEnginePage* p = tab ? tab->page() : nullptr) {
                    QObject::connect(p, &QWebEnginePage::loadFinished, w, [left, okCount, once, report](bool ok) {
                        if (*once) {
                            return;
                        }
                        *once = true;
                        *okCount += ok ? 1 : 0;
                        if (--*left == 0) {
                            report();
                        }
                    });
                } else {
                    --*left;
                }
            }
            if (*left == 0) {
                report();
            }
            QTimer::singleShot(120000, w, report);
        });
        const int rc = app.exec();
        shutdownApplication();
        return rc;
    }

    QJsonObject start;
    start.insert(QStringLiteral("main_ms"), tMain - kStart);
    start.insert(QStringLiteral("qapplication_ms"), tApp - tMain);
    start.insert(QStringLiteral("init_ms"), tInit - tApp);
    start.insert(QStringLiteral("oyna_qurish_ms"), tWindow - tInit);
    start.insert(QStringLiteral("show_ms"), tShow - tWindow);

    auto* stall = new perf::StallMeter(&app);
    QJsonArray loads;
    QJsonArray scrolls;
    QList<double> switches;
    QList<double> switchesPaint;

    // Birinchi chizish: oyna ko'rsatilgach hodisalar navbati bo'shagan payt.
    QTimer::singleShot(0, &app, [&, w] {
        start.insert(QStringLiteral("birinchi_kadr_ms"), perf::nowMs() - tMain);
        stall->start();
        app.recording = true;

        auto idx = std::make_shared<int>(0);
        auto loadNext = std::make_shared<std::function<void()>>();
        auto doSwitches = std::make_shared<std::function<void(int)>>();

        *doSwitches = [&, w, doSwitches](int i) {
            const int n = w->tabCount();
            if (i >= 30 || n < 2) {
                stall->stop();
                QJsonObject sw;
                sw.insert(QStringLiteral("soni"), switches.size());
                sw.insert(QStringLiteral("sinxron_median_ms"), perf::median(switches));
                sw.insert(QStringLiteral("sinxron_max_ms"),
                          switches.isEmpty() ? 0 : *std::max_element(switches.begin(), switches.end()));
                sw.insert(QStringLiteral("navbat_bilan_median_ms"), perf::median(switchesPaint));
                out.insert(QStringLiteral("varaq_almashtirish"), sw);
                out.insert(QStringLiteral("ishga_tushish"), start);
                out.insert(QStringLiteral("yuklanishlar"), loads);
                out.insert(QStringLiteral("aylantirish"), scrolls);
                QJsonObject st;
                st.insert(QStringLiteral("eng_katta_qotish_ms"), stall->maxLag());
                st.insert(QStringLiteral("50ms_dan_oshgan_qotishlar"), stall->over50());
                out.insert(QStringLiteral("interfeys_oqimi"), st);
                out.insert(QStringLiteral("sekin_hodisalar"), app.report());
                perf::write(outFile, out);
                QApplication::quit();
                return;
            }
            const double t0 = perf::nowMs();
            w->setCurrent((i + 1) % n);
            const double t1 = perf::nowMs();
            switches << (t1 - t0);
            QTimer::singleShot(0, w, [&, t0, i, doSwitches] {
                switchesPaint << (perf::nowMs() - t0);
                QTimer::singleShot(120, w, [i, doSwitches] { (*doSwitches)(i + 1); });
            });
        };

        *loadNext = [&, w, idx, loadNext, doSwitches] {
            if (*idx >= urls.size()) {
                QTimer::singleShot(500, w, [doSwitches] { (*doSwitches)(0); });
                return;
            }
            const QUrl u = QUrl::fromUserInput(urls[*idx]);
            ++*idx;
            const double t0 = perf::nowMs();
            BrowserTab* tab = w->addTab(u, true, false);
            auto done = std::make_shared<bool>(false);
            auto finish = [&, t0, u, done, loadNext, w](bool ok) {
                if (*done) {
                    return;
                }
                *done = true;
                QJsonObject l;
                l.insert(QStringLiteral("url"), u.toString());
                l.insert(QStringLiteral("ok"), ok);
                l.insert(QStringLiteral("ms"), perf::nowMs() - t0);
                loads.append(l);
                // Sahifa joylashib olgach — aylantirish o'lchovi, keyin keyingi sayt.
                QTimer::singleShot(800, w, [&, u, loadNext, ok] {
                    QWebEngineView* sv = w->currentTab() ? w->currentTab()->view() : nullptr;
                    if (!ok || !sv) {
                        (*loadNext)();
                        return;
                    }
                    perf::scrollProbe(app, sv, [&, u, loadNext](QJsonObject sc) {
                        sc.insert(QStringLiteral("url"), u.toString());
                        scrolls.append(sc);
                        QTimer::singleShot(200, qApp, [loadNext] { (*loadNext)(); });
                    });
                });
            };
            if (QWebEnginePage* p = tab->page()) {
                QObject::connect(p, &QWebEnginePage::loadFinished, w, finish);
            }
            QTimer::singleShot(45000, w, [finish] { finish(false); });
        };
        (*loadNext)();
    });

    const int rc = app.exec();
    shutdownApplication();
    return rc;
}
