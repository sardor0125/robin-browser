#include "SiteEditor.h"

#include "BrowserTab.h"
#include "MemoryText.h"
#include "SiteRules.h"
#include "SiteScript.h"
#include "SiteStyleController.h"
#include "WebPage.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QWebEngineScript>

namespace robin {

SiteEditor::SiteEditor(BrowserTab* tab, QObject* parent) : QObject(parent), tab_(tab)
{
    timer_ = new QTimer(this);
    timer_->setInterval(150);
    connect(timer_, &QTimer::timeout, this, &SiteEditor::poll);
}

SiteEditor::~SiteEditor()
{
    stop(true);
}

BrowserTab* SiteEditor::tab() const
{
    return tab_.data();
}

QString SiteEditor::refusal(const QUrl& url, bool privateWindow)
{
    if (privateWindow) {
        return tr("Maxfiy oynada saytni moslab bo'lmaydi — u yerda hech narsa saqlanmaydi.");
    }
    if (siteDomain(url).isEmpty()) {
        return tr("Faqat internet sahifalarini moslash mumkin.");
    }
    if (memtext::isSensitiveUrl(url)) {
        return tr("Kirish, to'lov va hisob sahifalarini moslab bo'lmaydi.");
    }
    return {};
}

void SiteEditor::start()
{
    if (!tab_ || !tab_->page()) {
        emit message(tr("Sahifa ochilmagan."), true);
        emit finished();
        return;
    }
    url_ = tab_->url();
    domain_ = siteDomain(url_);
    const QString why = refusal(url_, tab_->isPrivate());
    if (!why.isEmpty()) {
        emit message(why, true);
        emit finished();
        return;
    }
    saved_ = SiteStyleStore::instance().rules(domain_);
    draft_ = saved_;
    active_ = true;
    tab_->page()->runJavaScript(sitescript::pickerInstall(), QWebEngineScript::ApplicationWorld);
    // Boshqa sahifaga o'tilsa — tahrir tugaydi (saqlanmaganlari bekor bo'ladi).
    connect(tab_, &BrowserTab::changed, this, [this] {
        if (active_ && tab_ && tab_->url().adjusted(QUrl::RemoveFragment) != url_.adjusted(QUrl::RemoveFragment)) {
            stop(false);
            emit message(tr("Boshqa sahifaga o'tildi — moslash rejimi yopildi."), false);
            emit finished();
        }
    });
    connect(tab_, &QObject::destroyed, this, [this] {
        active_ = false;
        timer_->stop();
        emit finished();
    });
    timer_->start();
}

void SiteEditor::poll()
{
    if (!active_ || !tab_ || !tab_->page()) {
        return;
    }
    QPointer<SiteEditor> self(this);
    tab_->page()->runJavaScript(sitescript::pickerPoll(), QWebEngineScript::ApplicationWorld, [self](const QVariant& v) {
        if (!self || !self->active_) {
            return;
        }
        const QJsonArray q = QJsonDocument::fromJson(v.toString().toUtf8()).array();
        for (const QJsonValue& it : q) {
            const QJsonObject o = it.toObject();
            if (o.value(QStringLiteral("missing")).toBool()) {
                // Sahifa qayta yuklandi (manzil o'sha): tanlash rejimi va saqlanmagan ko'rinish qayta o'rnatiladi.
                if (!self->tab_->isLoading()) {
                    self->tab_->page()->runJavaScript(sitescript::pickerInstall(), QWebEngineScript::ApplicationWorld);
                    if (self->dirty()) {
                        SiteStyleController::applyRules(self->tab_->page(), self->draft_);
                    }
                    if (!self->selPath_.isEmpty() || !self->selReason_.isEmpty()) {
                        self->selPath_.clear();
                        self->selLabel_.clear();
                        self->selReason_.clear();
                        self->selSimilar_ = 0;
                        emit self->selectionChanged();
                    }
                }
                return;
            }
            if (o.value(QStringLiteral("cancel")).toBool()) {
                emit self->closeRequested();
                return;
            }
            if (o.value(QStringLiteral("lost")).toBool()) {
                // G05: sayt tanlangan blokni qayta chizdi yoki olib tashladi — eski tanlov endi hech narsani ko'rsatmaydi.
                if (!self->selPath_.isEmpty() || !self->selReason_.isEmpty()) {
                    self->selPath_.clear();
                    self->selLabel_.clear();
                    self->selReason_.clear();
                    self->selSimilar_ = 0;
                    emit self->selectionChanged();
                    emit self->message(tr("Tanlangan blok sahifadan yo'qoldi (sayt uni yangiladi) — uni qaytadan bosib tanlang."),
                                       true);
                }
                continue;
            }
            QString path = o.value(QStringLiteral("path")).toString();
            QString reason = o.value(QStringLiteral("reason")).toString();
            if (reason.isEmpty() && !site::validSelector(path.toStdString())) {
                reason = tr("Bu elementning manzilini aniqlab bo'lmadi — atrofidagi blokni tanlang.");
            }
            self->selPath_ = path;
            self->selLabel_ = o.value(QStringLiteral("label")).toString().simplified().left(80);
            self->selReason_ = reason;
            self->selSimilar_ = o.value(QStringLiteral("similar")).toInt();
            emit self->selectionChanged();
            if (!reason.isEmpty()) {
                emit self->message(reason, true);
            }
        }
    });
}

bool SiteEditor::requireSelection()
{
    if (!active_) {
        return false;
    }
    if (selPath_.isEmpty() && selReason_.isEmpty()) {
        emit message(tr("Avval sahifadan element tanlang."), true);
        return false;
    }
    if (!selReason_.isEmpty()) {
        emit message(selReason_, true);
        return false;
    }
    return true;
}

bool SiteEditor::commit(const QList<SiteRule>& next, const QString& done)
{
    if (next.size() > int(site::kMaxRulesPerSite)) {
        emit message(tr("Bitta saytga %1 tadan ortiq qoida qo'shib bo'lmaydi.").arg(site::kMaxRulesPerSite), true);
        return false;
    }
    for (const SiteRule& r : next) {
        const QString err = r.validate();
        if (!err.isEmpty()) {
            emit message(err, true);
            return false;
        }
    }
    undo_.append(draft_);
    if (undo_.size() > 50) {
        undo_.removeFirst();
    }
    draft_ = next;
    preview();
    emit draftChanged();
    if (!done.isEmpty()) {
        emit message(done, false);
    }
    return true;
}

void SiteEditor::preview()
{
    if (!tab_ || !tab_->page()) {
        return;
    }
    QPointer<SiteEditor> self(this);
    SiteStyleController::applyRules(tab_->page(), draft_, [self](const QString& res) {
        if (!self) {
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(res.toUtf8()).object();
        const QJsonArray reasons = o.value(QStringLiteral("reasons")).toArray();
        if (o.value(QStringLiteral("skipped")).toInt() > 0 && !reasons.isEmpty()) {
            emit self->message(reasons.first().toString(), true);
        }
    });
}

void SiteEditor::hideSelected()
{
    if (!requireSelection()) {
        return;
    }
    for (const SiteRule& r : draft_) {
        if (r.selector == selPath_ && r.action == QLatin1String("hide")) {
            emit message(tr("Bu element allaqachon yashirilgan."), false);
            return;
        }
    }
    SiteRule r;
    r.action = QStringLiteral("hide");
    r.selector = selPath_;
    r.label = selLabel_;
    QList<SiteRule> next = draft_;
    next.append(r);
    commit(next, tr("Yashirildi. «Ortga» bilan qaytarish mumkin."));
}

void SiteEditor::colorSelected(const QString& fg, const QString& bg)
{
    if (!requireSelection()) {
        return;
    }
    SiteRule r;
    r.action = QStringLiteral("color");
    r.selector = selPath_;
    r.label = selLabel_;
    r.color = fg.toLower();
    r.background = bg.toLower();
    QList<SiteRule> next;
    for (const SiteRule& o : draft_) {
        if (!(o.selector == selPath_ && o.action == QLatin1String("color"))) {
            next.append(o);
        }
    }
    next.append(r);
    commit(next, tr("Rang o'zgartirildi."));
}

void SiteEditor::highlightSelected()
{
    if (!requireSelection()) {
        return;
    }
    QList<SiteRule> next;
    bool had = false;
    for (const SiteRule& o : draft_) {
        if (o.selector == selPath_ && o.action == QLatin1String("highlight")) {
            had = true;
        } else {
            next.append(o);
        }
    }
    if (had) {
        commit(next, tr("Ajratish olib tashlandi."));
        return;
    }
    SiteRule r;
    r.action = QStringLiteral("highlight");
    r.selector = selPath_;
    r.label = selLabel_;
    next.append(r);
    commit(next, tr("Blok ajratildi."));
}

void SiteEditor::addBlock(const QString& kind, const QString& text, bool before)
{
    if (!requireSelection()) {
        return;
    }
    SiteRule r;
    r.action = kind;
    r.selector = selPath_;
    r.label = selLabel_;
    r.before = before;
    if (kind != QLatin1String("divider")) {
        r.text = QString::fromStdString(site::cleanText(text.toStdString(), site::kMaxTextChars));
        if (r.text.isEmpty()) {
            emit message(tr("Blok matni bo'sh bo'lmasin."), true);
            return;
        }
    }
    QList<SiteRule> next = draft_;
    next.append(r);
    commit(next, tr("Blok qo'shildi."));
}

void SiteEditor::selectParent()
{
    if (!active_ || !tab_ || !tab_->page()) {
        return;
    }
    if (selPath_.isEmpty() && selReason_.isEmpty()) {
        emit message(tr("Avval sahifadan element tanlang."), true);
        return;
    }
    QPointer<SiteEditor> self(this);
    tab_->page()->runJavaScript(sitescript::pickerParent(), QWebEngineScript::ApplicationWorld, [self](const QVariant& v) {
        if (!self) {
            return;
        }
        const QString s = v.toString();
        if (s == QLatin1String("top")) {
            emit self->message(tr("Bundan katta blok yo'q — bu sahifaning eng tashqi qismi."), true);
        } else if (s == QLatin1String("no")) {
            emit self->message(tr("Tanlangan element sahifadan yo'qolgan — qaytadan tanlang."), true);
        } else {
            self->poll();
        }
    });
}

void SiteEditor::removeRule(int index)
{
    if (index < 0 || index >= draft_.size()) {
        return;
    }
    QList<SiteRule> next = draft_;
    next.removeAt(index);
    commit(next, tr("Qoida olib tashlandi."));
}

void SiteEditor::undo()
{
    if (undo_.isEmpty()) {
        emit message(tr("Qaytaradigan o'zgarish yo'q."), false);
        return;
    }
    draft_ = undo_.takeLast();
    preview();
    emit draftChanged();
    emit message(tr("Oxirgi o'zgarish bekor qilindi."), false);
}

void SiteEditor::resetSite()
{
    if (draft_.isEmpty()) {
        emit message(tr("Bu saytda o'zgarish yo'q — sahifa asl holida."), false);
        return;
    }
    commit({}, tr("Sayt asl holiga qaytarildi. Saqlasangiz, barcha qoidalari o'chadi."));
}

void SiteEditor::save()
{
    if (!active_) {
        return;
    }
    if (!SiteStyleStore::instance().setRules(domain_, draft_)) {
        // Tahrir (qoralama) joyida qoladi — qayta urinish mumkin.
        emit message(tr("Saqlanmadi: %1. O'zgarishlar shu yerda turibdi — qayta urinib ko'ring.")
                         .arg(SiteStyleStore::instance().lastError()),
                     true);
        return;
    }
    saved_ = draft_;
    emit draftChanged();
    emit message(draft_.isEmpty() ? tr("%1 asl holida saqlandi.").arg(domain_)
                                  : tr("Saqlandi: %1 uchun %2 ta qoida.").arg(domain_).arg(draft_.size()),
                 false);
}

void SiteEditor::close()
{
    if (!active_) {
        return;
    }
    stop(true);
    emit finished();
}

void SiteEditor::stop(bool revert)
{
    timer_->stop();
    if (active_ && tab_ && tab_->page()) {
        tab_->page()->runJavaScript(sitescript::pickerCleanup(), QWebEngineScript::ApplicationWorld);
        if (revert && draft_ != saved_) {
            draft_ = saved_;
            SiteStyleController::applyRules(tab_->page(), saved_);
        }
    }
    active_ = false;
}

} // namespace robin
