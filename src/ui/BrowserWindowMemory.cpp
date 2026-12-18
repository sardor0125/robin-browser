// BrowserWindow: brauzer xotirasi bilan bog'liq amallar (J06).
// Oyna kodidan ajratilgan: sahifani eslab qolish, eslab qolingan joyga qaytish,
// guruhlarni saqlash va qayta ochish. Qoidalarning o'zi memtext:: da (sinovlanadi).
#include "BrowserWindow.h"

#include "MemoryPanel.h"
#include "MemoryStore.h"
#include "MemoryText.h"
#include "Overlays.h"
#include "Panels.h"
#include "Settings.h"

#include <QPointer>
#include <QTimer>

#include <memory>

namespace robin {

void BrowserWindow::onMemoryLoad(BrowserTab* t, const QUrl& url)
{
    if (!t) {
        return;
    }
    // F04: kutilgan sahifa emas, boshqasi yuklandi — eski vazifa unga tegishli emas.
    if (pendingRestore_.contains(t) && !memtext::samePage(url, pendingRestore_.value(t).url)) {
        pendingRestore_.remove(t);
    }
    // 1) Xotiradan ochilgan sahifa: eslab qolingan joyga qaytamiz.
    if (pendingRestore_.contains(t)) {
        const MemoryTarget tg = pendingRestore_.take(t);
        QPointer<BrowserWindow> self(this);
        QPointer<BrowserTab> tab(t);
        memory_->restore(t, tg, [self, tab](bool found) {
            if (!self || !tab) {
                return;
            }
            if (!found) {
                self->showToast(tr("Matn o'zgargan: eski joy topilmadi, taxminiy joy ochildi."));
            }
            emit self->memoryRestored(tab, found);
        });
    } else if (!maxfiy_ && Settings::instance().memoryEnabled()) {
        // 2) Oddiy ochilish: bu sahifada oldin to'xtagan bo'lsangiz — taklif qilamiz.
        MemoryStore& ms = MemoryStore::instance();
        if (ms.isOpen() || ms.open()) {
            const QString clean = memtext::cleanUrl(url).toString();
            if (const auto pl = ms.place(clean); pl && (pl->loc > 0 || pl->fraction > 0.05) && t == currentTab()) {
                MemoryTarget tg;
                tg.url = clean;
                tg.anchor = pl->anchor;
                tg.loc = pl->loc;
                tg.fraction = pl->fraction;
                tg.kind = MemoryCapture::isPdfUrl(url) ? MemoryKind::Pdf : (pl->loc >= 0 ? MemoryKind::Video : MemoryKind::Sahifa);
                QPointer<BrowserTab> tab(t);
                toast_->show(tr("Oldin shu sahifada to'xtagan edingiz."), tr("Davom etish"), [this, tab, tg] {
                    if (tab) {
                        memory_->restore(tab, tg);
                    }
                }, 7000);
            }
        }
    }
    // 3) Ruxsat berilgan saytdagi sahifani biroz kutib eslab qolamiz (sahifa o'zini chizib olsin).
    if (MemoryCapture::allowed(url, maxfiy_, false)) {
        QPointer<BrowserTab> tab(t);
        QTimer::singleShot(memoryDelayMs_, this, [this, tab, url] {
            if (tab && tab->url() == url) {
                captureForMemory(tab, false, false);
            }
        });
    }
}

void BrowserWindow::captureForMemory(BrowserTab* t, bool force, bool announce)
{
    if (!t) {
        return;
    }
    QPointer<BrowserWindow> self(this);
    QPointer<BrowserTab> tab(t);
    // F05: foydalanuvchi o'zi so'ragan katta PDF — jarayon foizi va «Bekor qilish».
    QMetaObject::Connection progress;
    if (announce && MemoryCapture::isPdfUrl(t->url())) {
        const QString key = memtext::cleanUrl(t->url()).toString();
        auto last = std::make_shared<int>(-1);
        progress = connect(memory_, &MemoryCapture::pdfProgress, this, [this, key, last](const QString& u, int page, int total) {
            if (u != key) {
                return;
            }
            const int pct = total > 0 ? page * 100 / total : -1;
            if (pct == *last) {
                return;
            }
            *last = pct;
            const QString text = total > 0 ? tr("PDF o'qilmoqda: %1 / %2 bet (%3%)").arg(page).arg(total).arg(pct)
                                           : tr("PDF yuklab olinmoqda…");
            toast_->show(text, tr("Bekor qilish"), [this, key] { memory_->cancelPdf(key); }, 60000);
        });
    }
    memory_->capture(t, force, [self, tab, announce, progress](int chunks, const QString& error) {
        QObject::disconnect(progress);
        if (!self) {
            return;
        }
        if (announce) {
            const QString ok = tr("Sahifa xotirada eslab qolindi (%1 ta parcha).").arg(chunks);
            self->showToast(chunks > 0 ? (error.isEmpty() ? ok : ok + QLatin1Char(' ') + error) : error);
        }
        if (tab) {
            emit self->memoryCaptured(tab, chunks, error);
        }
    });
}

void BrowserWindow::saveMemoryPlace(BrowserTab* t)
{
    if (maxfiy_ || !t || t->isNewTab() || t->isDormant() || !Settings::instance().memoryEnabled()) {
        return;
    }
    memory_->savePlace(t);
}

void BrowserWindow::memoryAction(const QString& action)
{
    BrowserTab* t = currentTab();
    if (maxfiy_) {
        showToast(tr("Maxfiy oynadagi sahifalar eslab qolinmaydi."));
        return;
    }
    if (!Settings::instance().memoryEnabled()) {
        showToast(tr("Avval Brauzer xotirasini yoqing: «Xotira» paneli yoki Sozlamalar."));
        return;
    }
    MemoryStore& ms = MemoryStore::instance();
    if (!ms.isOpen() && !ms.open()) {
        showToast(tr("Xotira bazasini ochib bo'lmadi: %1").arg(ms.lastError()));
        return;
    }
    const QUrl u = t && !t->isNewTab() ? t->url() : QUrl();
    const QString site = memtext::siteKey(u);
    if (action == QLatin1String("forgetSite")) {
        if (!site.isEmpty()) {
            if (ms.removeSite(site)) {
                showToast(tr("%1 xotiradan chiqarildi").arg(site));
            } else {
                showToast(tr("%1 xotiradan chiqarilmadi: %2").arg(site, ms.lastError()));
            }
        }
    } else if (action == QLatin1String("rememberSite")) {
        if (!u.isValid() || memtext::isSensitiveUrl(u)) {
            showToast(tr("Bu sahifani eslab qolib bo'lmaydi."));
            return;
        }
        ms.allowSite(site);
        captureForMemory(t, false, true);
    } else if (action == QLatin1String("rememberPage")) {
        if (!u.isValid()) {
            showToast(tr("Avval sahifani oching."));
            return;
        }
        captureForMemory(t, true, true);
    }
    if (panel_->isVisible() && panel_->current() == QLatin1String("memory")) {
        panel_->memoryPage()->setCurrentUrl(u);
    }
}

BrowserTab* BrowserWindow::openMemoryTarget(const MemoryTarget& target, bool newTab)
{
    QUrl u(target.url);
    if (!u.isValid()) {
        return nullptr;
    }
    BrowserTab* t = currentTab();
    // Ochiq turgan sahifaning o'zi bo'lsa — qayta yuklamasdan joyga qaytamiz.
    if (!newTab && t && !t->isNewTab() && memtext::cleanUrl(t->url()).toString() == target.url && !t->isLoading()) {
        QPointer<BrowserWindow> self(this);
        QPointer<BrowserTab> tab(t);
        memory_->restore(t, target, [self, tab](bool found) {
            if (!self || !tab) {
                return;
            }
            if (!found) {
                self->showToast(tr("Matn o'zgargan: eski joy topilmadi, taxminiy joy ochildi."));
            }
            emit self->memoryRestored(tab, found);
        });
        return t;
    }
    if (newTab || !t || !t->isNewTab()) {
        if (!newTab && t) {
            pendingRestore_.insert(t, target);
            t->load(u);
            return t;
        }
        t = addTab({}, true, true);
    }
    pendingRestore_.insert(t, target);
    t->load(u);
    return t;
}

void BrowserWindow::restoreMemoryGroup(const MemoryGroup& group)
{
    BrowserTab* first = nullptr;
    int opened = 0;
    for (const MemoryGroupTab& gt : group.tabs) {
        const QUrl u(gt.url);
        if (!memtext::canReopen(u)) {
            continue;   // F07: buzuq yoki xavfli manzil ochilmaydi, soni pastda aytiladi
        }
        ++opened;
        BrowserTab* t = addTab(u, false, false);
        t->setGroup(group.name);
        if (!first) {
            first = t;
        }
    }
    const int skipped = int(group.tabs.size()) - opened;
    if (first) {
        setCurrent(tabs_.indexOf(first));
        showToast(skipped > 0 ? tr("«%1» guruhi ochildi: %2 ta varaq, %3 tasi ochilmadi (manzili yaroqsiz).")
                                    .arg(group.name).arg(opened).arg(skipped)
                              : tr("«%1» guruhi ochildi: %2 ta varaq").arg(group.name).arg(opened));
    } else {
        showToast(tr("«%1» guruhida ochiladigan varaq yo'q: %2 ta manzil yaroqsiz.").arg(group.name).arg(skipped));
    }
}

int BrowserWindow::saveGroupToMemory(const QString& group)
{
    if (maxfiy_ || group.isEmpty()) {
        return 0;
    }
    if (!Settings::instance().memoryEnabled()) {
        showToast(tr("Avval Brauzer xotirasini yoqing: «Xotira» paneli yoki Sozlamalar."));
        return 0;
    }
    MemoryStore& ms = MemoryStore::instance();
    if (!ms.isOpen() && !ms.open()) {
        showToast(tr("Guruh saqlanmadi: xotira bazasini ochib bo'lmadi (%1).").arg(ms.lastError()));
        return 0;
    }
    QList<MemoryGroupTab> list;
    int skipped = 0;
    for (BrowserTab* t : std::as_const(tabs_)) {
        if (t->group() != group || t->isNewTab()) {
            continue;
        }
        const QUrl u = t->url();
        // Kirish/to'lov sahifalari va maxfiy parametrlar guruhga yozilmaydi.
        if (!u.isValid() || memtext::isSensitiveUrl(u)) {
            ++skipped;
            continue;
        }
        list.append({memtext::cleanUrl(u).toString(), t->title()});
    }
    lastGroupSkipped_ = skipped;
    if (list.isEmpty()) {
        showToast(skipped > 0 ? tr("Guruhda saqlanadigan sahifa yo'q: %1 tasi kirish yoki to'lov sahifasi.").arg(skipped)
                              : tr("Guruhda saqlanadigan sahifa yo'q."));
        return 0;
    }
    if (ms.saveGroup(group, list) <= 0) {
        showToast(tr("Guruh saqlanmadi: %1").arg(ms.lastError().isEmpty() ? tr("xotira bazasiga yozib bo'lmadi.") : ms.lastError()));
        return 0;
    }
    return int(list.size());
}

} // namespace robin
