// Tezlik o'lchovi uchun umumiy yordamchilar (faqat sinov dasturlari, Robin.exe'ga kirmaydi).
#pragma once

#include <QApplication>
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
        if (args[i] == QLatin1String("--out")) {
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

    bool notify(QObject* receiver, QEvent* event) override
    {
        if (!recording) {
            return QApplication::notify(receiver, event);
        }
        // Qabul qiluvchi hodisa ichida o'chirilishi mumkin: nomini oldindan olamiz.
        const int type = event->type();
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

} // namespace perf
