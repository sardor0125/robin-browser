// Tezlik o'lchovi uchun umumiy yordamchilar (faqat sinov dasturlari, Robin.exe'ga kirmaydi).
#pragma once

#include <QElapsedTimer>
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

} // namespace perf
