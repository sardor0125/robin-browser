// Taqqoslash uchun eng oddiy Qt WebEngine oynasi: faqat QWebEngineView'lar, hech qanday Robin kodi yo'q.
// Robin bilan bir xil saytlar va bir xil o'lchovlar. Farq = Robin'ning o'z qo'shimchasi.

#include "PerfCommon.h"

#include <QApplication>
#include <QDir>
#include <QStackedWidget>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include <functional>

static const double kStart = perf::nowMs();

int main(int argc, char* argv[])
{
    QJsonObject out;
    out.insert(QStringLiteral("dastur"), QStringLiteral("bare"));
    const double tMain = perf::nowMs();
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    perf::TimingApplication app(argc, argv);
    const double tApp = perf::nowMs();

    auto* profile = new QWebEngineProfile(QStringLiteral("bare"), &app);
    const QString dir = qEnvironmentVariable("ROBIN_PROFILE_DIR", QDir::tempPath());
    profile->setPersistentStoragePath(QDir(dir).filePath(QStringLiteral("bare-web")));
    profile->setCachePath(QDir(dir).filePath(QStringLiteral("bare-web/cache")));

    auto* stack = new QStackedWidget;
    stack->resize(1440, 900);
    const double tWindow = perf::nowMs();
    stack->show();
    const double tShow = perf::nowMs();

    const QStringList args = app.arguments();
    const QStringList urls = perf::urlsFromArgs(args);
    const QString outFile = perf::outPath(args);
    if (const QString gpu = perf::gpuPath(args); !gpu.isEmpty()) {
        // Faqat video karta holatini yozib chiqish rejimi.
        perf::dumpGpu(gpu, [&app] { app.quit(); });
        return app.exec();
    }

    QJsonObject start;
    start.insert(QStringLiteral("main_ms"), tMain - kStart);
    start.insert(QStringLiteral("qapplication_ms"), tApp - tMain);
    start.insert(QStringLiteral("oyna_qurish_ms"), tWindow - tApp);
    start.insert(QStringLiteral("show_ms"), tShow - tWindow);

    auto* stall = new perf::StallMeter(&app);
    QJsonArray loads;
    QJsonArray scrolls;
    QList<double> switches;
    QList<double> switchesPaint;

    QTimer::singleShot(0, &app, [&] {
        start.insert(QStringLiteral("birinchi_kadr_ms"), perf::nowMs() - tMain);
        stall->start();
        app.recording = true;
        auto idx = std::make_shared<int>(0);
        auto loadNext = std::make_shared<std::function<void()>>();
        auto doSwitches = std::make_shared<std::function<void(int)>>();

        *doSwitches = [&, doSwitches](int i) {
            const int n = stack->count();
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
            stack->setCurrentIndex((i + 1) % n);
            switches << (perf::nowMs() - t0);
            QTimer::singleShot(0, stack, [&, t0, i, doSwitches] {
                switchesPaint << (perf::nowMs() - t0);
                QTimer::singleShot(120, stack, [i, doSwitches] { (*doSwitches)(i + 1); });
            });
        };

        *loadNext = [&, idx, loadNext, doSwitches] {
            if (*idx >= urls.size()) {
                QTimer::singleShot(500, stack, [doSwitches] { (*doSwitches)(0); });
                return;
            }
            const QUrl u = QUrl::fromUserInput(urls[*idx]);
            ++*idx;
            const double t0 = perf::nowMs();
            auto* view = new QWebEngineView;
            auto* page = new QWebEnginePage(profile, view);
            view->setPage(page);
            stack->addWidget(view);
            stack->setCurrentWidget(view);
            auto done = std::make_shared<bool>(false);
            auto finish = [&, t0, u, done, loadNext](bool ok) {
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
                QTimer::singleShot(800, stack, [&, u, loadNext, ok] {
                    QWebEngineView* sv = qobject_cast<QWebEngineView*>(stack->currentWidget());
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
            QObject::connect(page, &QWebEnginePage::loadFinished, stack, finish);
            QTimer::singleShot(45000, stack, [finish] { finish(false); });
            view->load(u);
        };
        (*loadNext)();
    });

    const int rc = app.exec();
    delete stack;   // sahifalar profildan oldin o'chadi
    return rc;
}
