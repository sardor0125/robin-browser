#include "LivePicker.h"

#include "BrowserTab.h"
#include "LiveRules.h"
#include "LiveScript.h"
#include "MemoryText.h"
#include "WebPage.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QWebEngineScript>

namespace robin {

LivePicker::LivePicker(BrowserTab* tab, QObject* parent) : QObject(parent), tab_(tab)
{
    timer_ = new QTimer(this);
    timer_->setInterval(150);
    connect(timer_, &QTimer::timeout, this, &LivePicker::poll);
}

BrowserTab* LivePicker::tab() const
{
    return tab_.data();
}

LivePicker::~LivePicker()
{
    stop();
}

QString LivePicker::refusal(const QUrl& url, bool privateWindow)
{
    if (privateWindow) {
        return tr("Maxfiy oynadagi sahifani bosh sahifaga qo'shib bo'lmaydi.");
    }
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        return tr("Faqat internet sahifalaridagi qiymatlarni kuzatish mumkin.");
    }
    if (memtext::isSensitiveUrl(url)) {
        return tr("Kirish, to'lov va hisob sahifalarini kuzatib bo'lmaydi.");
    }
    return {};
}

void LivePicker::start()
{
    if (!tab_ || !tab_->page()) {
        emit refused(tr("Sahifa ochilmagan."));
        emit finished();
        return;
    }
    url_ = tab_->url();
    active_ = true;
    tab_->page()->runJavaScript(livescript::pickerInstall(), QWebEngineScript::ApplicationWorld);
    // Boshqa sahifaga o'tilsa — rejim o'z-o'zidan tugaydi (skript yangi sahifada yo'q).
    connect(tab_, &BrowserTab::changed, this, [this] {
        if (active_ && tab_ && tab_->url() != url_) {
            cancel();
        }
    });
    connect(tab_, &QObject::destroyed, this, [this] {
        active_ = false;
        timer_->stop();
        emit finished();
    });
    timer_->start();
}

void LivePicker::cancel()
{
    if (!active_) {
        return;
    }
    stop();
    emit finished();
}

void LivePicker::stop()
{
    timer_->stop();
    if (active_ && tab_ && tab_->page()) {
        tab_->page()->runJavaScript(livescript::pickerCleanup(), QWebEngineScript::ApplicationWorld);
    }
    active_ = false;
}

void LivePicker::poll()
{
    if (!active_ || !tab_ || !tab_->page()) {
        cancel();
        return;
    }
    QPointer<LivePicker> self(this);
    tab_->page()->runJavaScript(livescript::pickerPoll(), QWebEngineScript::ApplicationWorld, [self](const QVariant& v) {
        if (!self || !self->active_) {
            return;
        }
        const QString s = v.toString();
        if (s.isEmpty()) {
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(s.toUtf8()).object();
        if (o.value(QStringLiteral("cancel")).toBool()) {
            self->cancel();
            return;
        }
        if (o.contains(QStringLiteral("error"))) {
            emit self->refused(o.value(QStringLiteral("error")).toString());
            return;
        }
        LivePick p;
        p.url = self->url_;
        p.pageTitle = o.value(QStringLiteral("title")).toString();
        p.text = o.value(QStringLiteral("text")).toString();
        p.inTable = o.contains(QStringLiteral("tablePath"));
        p.wholeTable = o.value(QStringLiteral("wholeTable")).toBool();
        p.rows = o.value(QStringLiteral("rows")).toArray();
        QJsonObject sel;
        for (const char* k : {"path", "tag", "label", "tablePath", "unit"}) {
            if (o.contains(QLatin1String(k))) {
                sel.insert(QLatin1String(k), o.value(QLatin1String(k)));
            }
        }
        p.selector = QString::fromUtf8(QJsonDocument(sel).toJson(QJsonDocument::Compact));
        if (p.text.isEmpty() && p.rows.isEmpty()) {
            emit self->refused(tr("Bu joyda matn yo'q — raqam, matn yoki jadval ustiga bosing."));
            return;
        }
        self->stop();
        emit self->picked(p);
        emit self->finished();
    });
}

LiveItem liveItemFromPick(const LivePick& pick, bool table)
{
    LiveItem it;
    it.url = pick.url.toString();
    it.selector = pick.selector;
    if (table) {
        it.kind = LiveKind::Jadval;
        it.value = QString::fromUtf8(QJsonDocument(pick.rows).toJson(QJsonDocument::Compact));
    } else {
        it.kind = live::looksNumeric(pick.text.toStdString()) ? LiveKind::Son : LiveKind::Matn;
        it.value = pick.text;
    }
    QString t = pick.pageTitle.simplified();
    if (t.size() > 60) {
        t = t.left(57) + QStringLiteral("…");
    }
    it.title = t.isEmpty() ? pick.url.host() : t;
    const QDateTime now = QDateTime::currentDateTime();
    it.valueAt = now;
    it.checkedAt = now;
    it.status = LiveStatus::Ok;
    return it;
}

} // namespace robin
