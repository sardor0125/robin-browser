#include "LiveChecker.h"

#include "LivePicker.h"
#include "LiveRules.h"
#include "LiveScript.h"
#include "ProfileManager.h"
#include "Settings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRandomGenerator>
#include <QTimer>
#include <QWebEngineLoadingInfo>
#include <QWebEnginePage>
#include <QWebEngineScript>

namespace robin {

namespace {

constexpr int kLoadTimeoutMs = 45000;
constexpr int kGapMs = 3000;   // ketma-ket ikki tekshiruv orasida

// Ko'rinmas tekshiruv sahifasi: dialoglar, yangi oynalar va ruxsat so'rovlari yo'q.
class ProbePage : public QWebEnginePage {
public:
    using QWebEnginePage::QWebEnginePage;

protected:
    void javaScriptAlert(const QUrl&, const QString&) override {}
    bool javaScriptConfirm(const QUrl&, const QString&) override { return false; }
    bool javaScriptPrompt(const QUrl&, const QString&, const QString&, QString*) override { return false; }
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString&, int, const QString&) override {}
    QWebEnginePage* createWindow(WebWindowType) override { return nullptr; }
    bool acceptNavigationRequest(const QUrl& url, NavigationType, bool) override
    {
        const QString s = url.scheme().toLower();
        return s == QLatin1String("http") || s == QLatin1String("https") || s == QLatin1String("about")
               || s == QLatin1String("data") || s == QLatin1String("blob");
    }
};

QString formatNumber(double v)
{
    QLocale l(QLocale::Uzbek, QLocale::Uzbekistan);
    return l.toString(v, 'f', std::abs(v - std::round(v)) < 1e-9 ? 0 : 2);
}

} // namespace

LiveChecker& LiveChecker::instance()
{
    static LiveChecker c;
    return c;
}

void LiveChecker::start()
{
    if (timer_) {
        return;
    }
    timer_ = new QTimer(this);
    timer_->setInterval(60 * 1000);
    connect(timer_, &QTimer::timeout, this, &LiveChecker::tick);
    timer_->start();
    // Dastur ochilishini sekinlashtirmaslik uchun birinchi tekshiruv biroz keyin.
    QTimer::singleShot(45 * 1000, this, &LiveChecker::tick);
}

void LiveChecker::shutdown()
{
    if (timer_) {
        timer_->stop();
    }
    queue_.clear();
    batch_.clear();
    manual_.clear();
    delete page_;
}

void LiveChecker::tick()
{
    if (!timer_ || !timer_->isActive() || Settings::instance().livePaused()) {
        return;
    }
    for (qint64 id : LiveStore::instance().due(QDateTime::currentDateTime())) {
        enqueue(id, false);
    }
    runNext();
}

void LiveChecker::checkNow(qint64 id)
{
    if (batch_.contains(id)) {
        return;
    }
    // Shu sahifa hozir yuklanayotgan bo'lsa — qiymat o'sha yuklashning o'zidan olinadi.
    const auto it = LiveStore::instance().item(id);
    if (it && page_ && !loadDone_ && !batch_.isEmpty()) {
        const auto cur = LiveStore::instance().item(batch_.first());
        if (cur && cur->url == it->url) {
            queue_.removeAll(id);
            batch_ << id;
            return;
        }
    }
    manual_.insert(id);
    enqueue(id, true);
    // Ketma-ket bosilgan bir nechta «Hozir yangilash» bitta yuklashga yig'ilishi uchun keyingi aylanishda.
    QTimer::singleShot(0, this, &LiveChecker::runNext);
}

void LiveChecker::enqueueAutoForTest(const QList<qint64>& ids)
{
    for (qint64 id : ids) {
        enqueue(id, false);
    }
    runNext();
}

void LiveChecker::enqueue(qint64 id, bool front)
{
    if (batch_.contains(id)) {
        return;
    }
    queue_.removeAll(id);
    if (front) {
        queue_.prepend(id);
    } else {
        queue_.append(id);
    }
}

void LiveChecker::runNext()
{
    if (!batch_.isEmpty()) {
        return;
    }
    // E02: pauzada navbatdagi avtomatik ishlar boshlanmaydi (vaqti kelganda qayta navbatga tushadi);
    // foydalanuvchi o'zi «Hozir yangilash» bosganlari bajariladi.
    if (Settings::instance().livePaused()) {
        for (int i = queue_.size() - 1; i >= 0; --i) {
            if (!manual_.contains(queue_[i])) {
                queue_.removeAt(i);
            }
        }
    }
    if (queue_.isEmpty()) {
        return;
    }
    const qint64 first = queue_.takeFirst();
    const auto it = LiveStore::instance().item(first);
    if (!it) {
        QTimer::singleShot(0, this, &LiveChecker::runNext);
        return;
    }
    batch_ << first;
    // Shu sahifadagi boshqa navbatdagi qiymatlar ham shu yuklashda olinadi.
    for (int i = queue_.size() - 1; i >= 0; --i) {
        const auto o = LiveStore::instance().item(queue_[i]);
        if (o && o->url == it->url && (!Settings::instance().livePaused() || manual_.contains(queue_[i]))) {
            batch_ << queue_.takeAt(i);
        }
    }
    const QUrl url(it->url);
    const QString why = LivePicker::refusal(url, false);
    if (!why.isEmpty()) {
        failBatch(why);
        return;
    }
    QWebEngineProfile* prof = profile_ ? profile_ : ProfileManager::instance().profile(false);
    page_ = new ProbePage(prof, this);
    page_->setAudioMuted(true);
    loadDone_ = false;
    connect(page_, &QWebEnginePage::loadingChanged, this, &LiveChecker::onLoading);
    if (!timeout_) {
        timeout_ = new QTimer(this);
        timeout_->setSingleShot(true);
        connect(timeout_, &QTimer::timeout, this, [this] {
            if (!batch_.isEmpty() && !loadDone_) {
                failBatch(tr("Sahifa %1 soniyada ochilmadi.").arg(kLoadTimeoutMs / 1000));
            }
        });
    }
    timeout_->start(kLoadTimeoutMs);
    page_->load(url);
}

void LiveChecker::onLoading(const QWebEngineLoadingInfo& info)
{
    if (batch_.isEmpty() || loadDone_ || info.status() == QWebEngineLoadingInfo::LoadStartedStatus) {
        return;
    }
    if (info.status() == QWebEngineLoadingInfo::LoadStoppedStatus) {
        return;   // keyingi yo'naltirish davom etadi yoki vaqt tugaydi
    }
    // Yo'naltirish natijasida kirish/hisob sahifasiga tushib qolsak — qiymat olinmaydi.
    if (!LivePicker::refusal(info.url(), false).isEmpty()) {
        loadDone_ = true;
        failBatch(tr("Sayt boshqa sahifaga (kirish yoki hisob) yo'naltirdi — qiymat olinmadi."));
        return;
    }
    if (info.status() == QWebEngineLoadingInfo::LoadFailedStatus) {
        loadDone_ = true;
        if (info.errorDomain() == QWebEngineLoadingInfo::HttpStatusCodeDomain) {
            const int code = info.errorCode();
            if (code == 429 || code == 503) {
                failBatch(tr("Sayt so'rovlarni vaqtincha cheklayapti (HTTP %1) — keyinroq tekshiriladi.").arg(code), 3600);
            } else {
                failBatch(tr("Sayt xato qaytardi (HTTP %1).").arg(code));
            }
        } else {
            failBatch(tr("Sahifa ochilmadi (internet yoki sayt ishlamayapti)."));
        }
        return;
    }
    loadDone_ = true;
    timeout_->stop();
    QTimer::singleShot(settleMs_, this, [this] { extractAll(0); });
}

void LiveChecker::extractAll(int attempt)
{
    if (batch_.isEmpty() || !page_) {
        return;
    }
    // Har bir yozuv uchun alohida skript; natijalar yig'ilib, oxirida birga yoziladi.
    auto results = std::make_shared<QHash<qint64, LiveResult>>();
    auto left = std::make_shared<int>(int(batch_.size()));
    const QList<qint64> ids = batch_;
    for (qint64 id : ids) {
        const auto it = LiveStore::instance().item(id);
        if (!it) {
            LiveResult r;
            r.error = tr("Yozuv o'chirilgan.");
            results->insert(id, r);
            if (--*left == 0) {
                finishBatch(*results);
            }
            continue;
        }
        const bool table = it->kind == LiveKind::Jadval;
        QPointer<LiveChecker> self(this);
        page_->runJavaScript(livescript::extract(it->selector, table), QWebEngineScript::ApplicationWorld,
            [self, id, table, results, left, attempt](const QVariant& v) {
                if (!self) {
                    return;
                }
                const QJsonObject o = QJsonDocument::fromJson(v.toString().toUtf8()).object();
                LiveResult r;
                if (o.value(QStringLiteral("ok")).toBool()) {
                    r.ok = true;
                    r.value = table ? QString::fromUtf8(QJsonDocument(o.value(QStringLiteral("rows")).toArray())
                                                            .toJson(QJsonDocument::Compact))
                                    : o.value(QStringLiteral("text")).toString();
                } else {
                    const QString why = o.value(QStringLiteral("why")).toString();
                    if (why == QLatin1String("unsafe")) {
                        r.error = tr("Sahifada endi parol yoki forma maydoni bor — qiymat olinmadi.");
                    } else if (why == QLatin1String("empty")) {
                        r.error = tr("Tanlangan joy bo'sh chiqdi.");
                    } else if (why == QLatin1String("moved")) {
                        r.error = tr("Qiymat yonidagi yozuv sahifada topilmadi, shuning uchun boshqa qiymat olinmadi. "
                                     "Eski qiymat saqlandi: saytni ochib, qiymatni qayta tanlang.");
                    } else if (why == QLatin1String("unit")) {
                        r.error = tr("Qiymatning birligi o'zgardi (masalan, so'm o'rniga boshqa belgi), shuning uchun u "
                                     "qabul qilinmadi. Eski qiymat saqlandi: saytni ochib, qiymatni qayta tanlang.");
                    } else {
                        r.error = tr("Tanlangan joy sahifada topilmadi — sayt tuzilishi o'zgargan bo'lishi mumkin.");
                    }
                }
                results->insert(id, r);
                if (--*left > 0) {
                    return;
                }
                // Dinamik sahifalarda qiymat kechroq chiqadi: bir marta yana kutib ko'ramiz.
                bool missing = false;
                for (const LiveResult& x : *results) {
                    missing = missing || !x.ok;
                }
                if (missing && attempt == 0) {
                    QTimer::singleShot(3000, self, [self] {
                        if (self) {
                            self->extractAll(1);
                        }
                    });
                    return;
                }
                self->finishBatch(*results);
            });
    }
}

void LiveChecker::failBatch(const QString& error, qint64 retryAfter)
{
    QHash<qint64, LiveResult> res;
    for (qint64 id : batch_) {
        LiveResult r;
        r.error = error;
        r.retryAfterSec = retryAfter;
        res.insert(id, r);
    }
    finishBatch(res);
}

void LiveChecker::finishBatch(const QHash<qint64, LiveResult>& results)
{
    if (timeout_) {
        timeout_->stop();
    }
    const QDateTime now = QDateTime::currentDateTime();
    const QList<qint64> ids = batch_;
    batch_.clear();
    if (page_) {
        page_->deleteLater();
        page_ = nullptr;
    }
    for (qint64 id : ids) {
        auto it = LiveStore::instance().item(id);
        if (!it) {
            continue;
        }
        manual_.remove(id);
        const LiveResult r = results.value(id);
        const QString msg = apply(*it, r, now);
        // E03: bazaga yozilmagan natija uchun «yangilandi» belgisi va xabar chiqmaydi —
        // karta va bildirishnoma bir xil holatni ko'rsatsin. Keyingi urinishda qaytadan tekshiriladi.
        if (!LiveStore::instance().update(*it)) {
            qWarning("Robin: jonli qiymat saqlanmadi: %s", qPrintable(LiveStore::instance().lastError()));
            emit checked(id, false);
            continue;
        }
        emit checked(id, r.ok);
        if (!msg.isEmpty()) {
            emit alert(id, it->title, msg);
        }
    }
    QTimer::singleShot(kGapMs, this, &LiveChecker::runNext);
}

QString LiveChecker::apply(LiveItem& item, const LiveResult& r, const QDateTime& now)
{
    item.checkedAt = now;
    if (!r.ok) {
        // Eski qiymat va uning vaqti tegilmaydi: kartada «eski» deb ko'rsatiladi.
        item.status = LiveStatus::Xato;
        item.error = r.error.isEmpty() ? tr("Qiymatni olib bo'lmadi.") : r.error;
        item.failCount = std::min(item.failCount + 1, 20);
        item.nextAt = now.addSecs(live::nextDelaySec(item.intervalMin, item.failCount, r.retryAfterSec));
        return {};
    }
    const QString before = item.value;
    const bool changed = !before.isEmpty() && before != r.value;
    if (changed || before.isEmpty()) {
        if (changed) {
            item.prevValue = before;
            item.changedAt = now;
        }
        item.value = r.value;
    }
    item.valueAt = now;
    item.status = LiveStatus::Ok;
    item.error.clear();
    item.failCount = 0;
    // Bir vaqtda ko'p qiymat bitta saytga tushmasligi uchun 0–60 soniya tasodifiy siljish.
    item.nextAt = now.addSecs(live::nextDelaySec(item.intervalMin, 0) + QRandomGenerator::global()->bounded(60));

    QStringList parts;
    if (item.kind == LiveKind::Son && item.thresholdOn) {
        const auto nowNum = liveNumber(item, r.value);
        const auto oldNum = before.isEmpty() ? std::optional<double>() : liveNumber(item, before);
        // E01: «1,299» kabi noaniq son kasr belgisi tanlanmaguncha chegara xabarini bermaydi —
        // noto'g'ri o'qilgan son yolg'on xabarga olib kelmasin.
        const bool unsure = liveDecimalMark(item) == live::DecimalMark::Auto
            && (live::ambiguousNumber(r.value.toStdString()) || (!before.isEmpty() && live::ambiguousNumber(before.toStdString())));
        if (nowNum && !unsure && live::thresholdCrossed(oldNum, *nowNum, {true, item.threshold, item.thresholdBelow})) {
            parts << (item.thresholdBelow ? tr("%1 — siz belgilagan %2 dan past yoki teng.")
                                          : tr("%1 — siz belgilagan %2 dan yuqori yoki teng."))
                         .arg(r.value, formatNumber(item.threshold));
        }
    }
    if (changed && item.notifyChange && parts.isEmpty()) {
        if (item.kind == LiveKind::Jadval) {
            const auto toTable = [](const QString& json) {
                live::Table t;
                for (const auto& row : QJsonDocument::fromJson(json.toUtf8()).array()) {
                    std::vector<std::string> cells;
                    for (const auto& c : row.toArray()) {
                        cells.push_back(c.toString().toStdString());
                    }
                    t.push_back(cells);
                }
                return t;
            };
            parts << tr("Jadvalda %1 ta katak o'zgardi.").arg(live::changedCells(toTable(before), toTable(r.value)));
        } else {
            parts << tr("Oldin: %1 → hozir: %2").arg(before, r.value);
        }
    }
    return parts.join(QLatin1Char(' '));
}

} // namespace robin
