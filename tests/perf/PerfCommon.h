// Tezlik o'lchovi uchun umumiy yordamchilar (faqat sinov dasturlari, Robin.exe'ga kirmaydi).
#pragma once

#include <QApplication>
#include <QCursor>
#include <QPointer>
#include <QWebEnginePage>
#include <QWebEngineScript>
#include <QWebEngineView>
#include <QWheelEvent>
#include <QElapsedTimer>
#include <QEvent>
#include <QHash>
#include <QMetaEnum>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <functional>
#include <memory>

namespace perf {

// Jarayon boshlanganidan beri o'tgan vaqt (taxminan: statik ishga tushirishdan).
inline QElapsedTimer& clock()
{
    static QElapsedTimer t = [] {
        QElapsedTimer e;
        e.start();
        return e;
    }();
    return t;
}

inline double nowMs() { return clock().nsecsElapsed() / 1e6; }

// Interfeys oqimi qancha qotib qolganini o'lchaydi: har 5 ms da taymer,
// kechikish = haqiqiy oraliq - 5 ms. Eng kattasi va 50 ms dan oshganlar soni.
class StallMeter : public QObject {
public:
    explicit StallMeter(QObject* parent = nullptr) : QObject(parent)
    {
        timer_.setInterval(5);
        timer_.setTimerType(Qt::PreciseTimer);
        QObject::connect(&timer_, &QTimer::timeout, this, [this] {
            const double t = nowMs();
            if (last_ > 0) {
                const double lag = t - last_ - 5.0;
                max_ = std::max(max_, lag);
                if (lag > 50) {
                    ++over50_;
                }
            }
            last_ = t;
        });
    }
    void start() { last_ = 0; max_ = 0; over50_ = 0; timer_.start(); }
    void stop() { timer_.stop(); }
    double maxLag() const { return max_; }
    int over50() const { return over50_; }

private:
    QTimer timer_;
    double last_ = 0;
    double max_ = 0;
    int over50_ = 0;
};

inline QStringList urlsFromArgs(const QStringList& args)
{
    QStringList out;
    for (int i = 1; i < args.size(); ++i) {
        if (args[i] == QLatin1String("--out") || args[i] == QLatin1String("--gpu") || args[i] == QLatin1String("--tabs")) {
            ++i;   // keyingi so'z — natija fayli
            continue;
        }
        if (!args[i].startsWith(QLatin1Char('-'))) {
            out << args[i];
        }
    }
    return out;
}

inline QString outPath(const QStringList& args)
{
    const int i = args.indexOf(QStringLiteral("--out"));
    return (i >= 0 && i + 1 < args.size()) ? args[i + 1] : QString();
}

// D06: --tabs N — N ta varaqni bir vaqtda ochish o'lchovi (0 — bu rejim yo'q).
inline int tabsCount(const QStringList& args)
{
    const int i = args.indexOf(QStringLiteral("--tabs"));
    return (i >= 0 && i + 1 < args.size()) ? args[i + 1].toInt() : 0;
}

inline QString gpuPath(const QStringList& args)
{
    const int i = args.indexOf(QStringLiteral("--gpu"));
    return (i >= 0 && i + 1 < args.size()) ? args[i + 1] : QString();
}

// chrome://gpu sahifasi matnini faylga yozadi: video karta ishlatilyaptimi yoki yo'qmi
// (Compositing, Rasterization, ANGLE, adapter) — shu jarayonning o'zi uchun.
inline void dumpGpu(const QString& path, std::function<void()> done)
{
    auto* v = new QWebEngineView;
    v->resize(1000, 800);
    v->show();
    auto finished = std::make_shared<bool>(false);
    QObject::connect(v, &QWebEngineView::loadFinished, v, [v, path, done, finished](bool) {
        if (*finished) {
            return;
        }
        *finished = true;
        QTimer::singleShot(5000, v, [v, path, done] {
            // Yangi Chromium'da chrome://gpu matni shadow DOM ichida: toPlainText uni ko'rmaydi,
            // shuning uchun matn barcha shadowRoot'lar bo'ylab yig'iladi.
            static const char* kWalk = R"JS(
(function walk(n) {
  let s = '';
  if (n.shadowRoot) s += walk(n.shadowRoot);
  for (const c of n.childNodes) {
    if (c.nodeType === 3) s += c.textContent;
    else if (c.nodeType === 1 || c.nodeType === 11) {
      if (c.nodeType === 1 && /^(STYLE|SCRIPT|TEMPLATE)$/.test(c.tagName)) continue;
      s += walk(c);
    }
  }
  if (n.nodeType === 1 && /^(DIV|P|LI|TR|H[1-6]|TABLE|UL|DT|DD|SPAN)$/.test(n.tagName)) s += '\n';
  return s;
})(document.documentElement).replace(/[ \t]+/g, ' ').replace(/\n\s*\n+/g, '\n')
)JS";
            v->page()->runJavaScript(QString::fromUtf8(kWalk), [v, path, done](const QVariant& r) {
                QFile f(path);
                if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    f.write(r.toString().toUtf8());
                }
                v->deleteLater();
                done();
            });
        });
    });
    v->load(QUrl(QStringLiteral("chrome://gpu")));
}

inline void write(const QString& path, const QJsonObject& o)
{
    const QByteArray data = QJsonDocument(o).toJson(QJsonDocument::Indented);
    if (path.isEmpty()) {
        fwrite(data.constData(), 1, size_t(data.size()), stdout);
        return;
    }
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(data);
    }
}

inline double median(QList<double> v)
{
    if (v.isEmpty()) {
        return 0;
    }
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

// Qaysi hodisa interfeys oqimini uzoq band qilganini aniqlash uchun: har bir hodisa
// yetkazilishi vaqtini o'lchaydi va 16 ms dan uzoqlarini (qabul qiluvchi sinf + hodisa turi) bo'yicha yig'adi.
class TimingApplication : public QApplication {
public:
    TimingApplication(int& argc, char** argv) : QApplication(argc, argv) {}

    bool recording = false;
    int windowUpdates = 0;        // oyna (yuqori daraja) necha marta qayta yig'ildi
    double windowUpdateMs = 0;    // shunga ketgan jami vaqt

    bool notify(QObject* receiver, QEvent* event) override
    {
        if (!recording) {
            return QApplication::notify(receiver, event);
        }
        // Qabul qiluvchi hodisa ichida o'chirilishi mumkin: nomini oldindan olamiz.
        const int type = event->type();
        if (type == QEvent::UpdateRequest && receiver->isWidgetType()
            && static_cast<QWidget*>(receiver)->isWindow()) {
            const double u0 = nowMs();
            const bool rr = QApplication::notify(receiver, event);
            ++windowUpdates;
            windowUpdateMs += nowMs() - u0;
            return rr;
        }
        const char* cls = receiver->metaObject()->className();
        const QString objName = receiver->objectName();
        ++depth_;
        const double t0 = nowMs();
        const bool r = QApplication::notify(receiver, event);
        const double dt = nowMs() - t0;
        --depth_;
        if (dt >= 16.0) {
            QString name = QString::fromLatin1(cls);
            if (!objName.isEmpty()) {
                name += QLatin1Char('#') + objName;
            }
            const char* tn = QMetaEnum::fromType<QEvent::Type>().valueToKey(type);
            const QString key = QStringLiteral("d%1 %2 / %3").arg(depth_).arg(name, tn ? QString::fromLatin1(tn) : QString::number(type));
            Agg& a = agg_[key];
            ++a.count;
            a.total += dt;
            a.max = std::max(a.max, dt);
        }
        return r;
    }

    QJsonArray report(int top = 30) const
    {
        QList<QPair<QString, Agg>> v;
        for (auto it = agg_.cbegin(); it != agg_.cend(); ++it) {
            v.append({it.key(), it.value()});
        }
        std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second.total > b.second.total; });
        QJsonArray out;
        for (int i = 0; i < v.size() && i < top; ++i) {
            QJsonObject o;
            o.insert(QStringLiteral("hodisa"), v[i].first);
            o.insert(QStringLiteral("soni"), v[i].second.count);
            o.insert(QStringLiteral("jami_ms"), qRound(v[i].second.total));
            o.insert(QStringLiteral("max_ms"), qRound(v[i].second.max));
            out.append(o);
        }
        return out;
    }

private:
    struct Agg {
        int count = 0;
        double total = 0;
        double max = 0;
    };
    QHash<QString, Agg> agg_;
    int depth_ = 0;
};

// Aylantirish o'lchovi: sahifaga g'ildirak hodisalarini 60 marta/sek yuboradi (3 s) va sahifa ichida
// requestAnimationFrame kadrlari oralig'ini yozadi. Natija: kadrlar soni, oraliqlar, siljigan piksel.
inline void scrollProbe(TimingApplication& app, QWebEngineView* view, const std::function<void(QJsonObject)>& done)
{
    QPointer<QWebEngineView> v(view);
    QWebEnginePage* page = view->page();
    page->runJavaScript(QStringLiteral(
        "(function(){window.__rf=[];window.__rs=window.scrollY;"
        "function t(x){if(window.__rf.length<20000){window.__rf.push(x);requestAnimationFrame(t);}}"
        "requestAnimationFrame(t);return 1;})()"), QWebEngineScript::ApplicationWorld);
    const int u0 = app.windowUpdates;
    const double um0 = app.windowUpdateMs;
    auto ticks = std::make_shared<int>(0);
    auto timer = std::make_shared<QTimer>();
    timer->setInterval(16);
    timer->setTimerType(Qt::PreciseTimer);
    const double t0 = nowMs();
    QObject::connect(timer.get(), &QTimer::timeout, view, [v, ticks, timer, &app, u0, um0, t0, done] {
        if (!v) {
            timer->stop();
            return;
        }
        QWidget* target = v->focusProxy() ? v->focusProxy() : v.data();
        if (++*ticks <= 180) {
            const QPointF pos(target->width() / 2.0, target->height() / 2.0);
            // Yarmida pastga, yarmida yuqoriga — sahifa oxiriga tez yetib qolmasin.
            const int dy = (*ticks <= 90) ? -120 : 120;
            QWheelEvent we(pos, target->mapToGlobal(pos), QPoint(), QPoint(0, dy), Qt::NoButton, Qt::NoModifier,
                           Qt::NoScrollPhase, false);
            QApplication::sendEvent(target, &we);
            return;
        }
        timer->stop();
        const double elapsed = nowMs() - t0;
        const int updates = app.windowUpdates - u0;
        const double updMs = app.windowUpdateMs - um0;
        QTimer::singleShot(400, v, [v, updates, updMs, elapsed, done] {
            if (!v) {
                return;
            }
            v->page()->runJavaScript(QStringLiteral(
                "(function(){var f=window.__rf||[];var d=[];for(var i=1;i<f.length;i++)d.push(f[i]-f[i-1]);"
                "return JSON.stringify({n:f.length,d:d,y:window.scrollY,ys:window.__rs});})()"),
                QWebEngineScript::ApplicationWorld, [updates, updMs, elapsed, done](const QVariant& r) {
                    const QJsonObject j = QJsonDocument::fromJson(r.toString().toUtf8()).object();
                    QList<double> d;
                    int over33 = 0;
                    int over50 = 0;
                    for (const QJsonValue& x : j.value(QStringLiteral("d")).toArray()) {
                        d << x.toDouble();
                        over33 += x.toDouble() > 33.4 ? 1 : 0;
                        over50 += x.toDouble() > 50 ? 1 : 0;
                    }
                    QList<double> s = d;
                    std::sort(s.begin(), s.end());
                    QJsonObject o;
                    const double secs = elapsed / 1000.0;
                    o.insert(QStringLiteral("sahifa_kadrlari"), j.value(QStringLiteral("n")).toInt());
                    o.insert(QStringLiteral("kadr_sekundiga"), qRound(j.value(QStringLiteral("n")).toInt() / (secs + 0.4)));
                    o.insert(QStringLiteral("oraliq_median_ms"), s.isEmpty() ? 0 : s[s.size() / 2]);
                    o.insert(QStringLiteral("oraliq_p95_ms"), s.isEmpty() ? 0 : s[int(s.size() * 0.95)]);
                    o.insert(QStringLiteral("oraliq_max_ms"), s.isEmpty() ? 0 : s.last());
                    o.insert(QStringLiteral("33ms_dan_uzun"), over33);
                    o.insert(QStringLiteral("50ms_dan_uzun"), over50);
                    o.insert(QStringLiteral("oyna_yangilanishlari"), updates);
                    o.insert(QStringLiteral("oyna_yangilanish_ms"), qRound(updMs));
                    o.insert(QStringLiteral("oyna_yangilanish_ortacha_ms"), updates ? updMs / updates : 0.0);
                    o.insert(QStringLiteral("davomiylik_ms"), qRound(elapsed));
                    done(o);
                });
        });
    });
    timer->start();
}

} // namespace perf
