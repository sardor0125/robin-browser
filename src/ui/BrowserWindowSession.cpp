// BrowserWindow: varaqlarni yopish va seansni saqlash/tiklash (J06).
// Oyna kodidan ajratilgan: yozilgan matn bor varaqni yopishdan oldin so'rash,
// yopilgan varaqni qaytarish, seans holatini olish va tiklash, oxirgi oynada saqlash.
#include "BrowserWindow.h"

#include "SessionKeeper.h"
#include "SessionStore.h"
#include "Settings.h"

#include <algorithm>
#include <memory>

#include <QEventLoop>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QTimer>

namespace robin {

namespace {

std::function<bool(const QString&, const QString&)>& confirmHook()
{
    static std::function<bool(const QString&, const QString&)> h;
    return h;
}

} // namespace

void BrowserWindow::setConfirmHook(std::function<bool(const QString&, const QString&)> hook)
{
    confirmHook() = std::move(hook);
}

bool BrowserWindow::hookedConfirm(const QString& title, const QString& text, bool* answer)
{
    if (!confirmHook()) {
        return false;
    }
    *answer = confirmHook()(title, text);
    return true;
}

bool BrowserWindow::confirm(const QString& title, const QString& text, const QString& yes)
{
    if (confirmHook()) {
        return confirmHook()(title, text);
    }
    QMessageBox mb(QMessageBox::Question, title, text, QMessageBox::NoButton, this);
    QPushButton* ok = mb.addButton(yes, QMessageBox::AcceptRole);
    QPushButton* no = mb.addButton(tr("Bekor qilish"), QMessageBox::RejectRole);
    mb.setDefaultButton(no);
    mb.exec();
    return mb.clickedButton() == ok;
}

int BrowserWindow::unsavedTabCount(const QList<BrowserTab*>& tabs, int timeoutMs) const
{
    // Har varaqdan asinxron javob olinadi va qisqa kutiladi. Javob kelmagan varaq — ehtiyotdan «bor».
    struct Holat {
        int kutilmoqda = 0;
        int bor = 0;
    };
    auto h = std::make_shared<Holat>();
    QEventLoop loop;
    QPointer<QEventLoop> lp(&loop);
    for (BrowserTab* t : tabs) {
        if (!t || t->isDormant() || t->isNewTab() || !t->page()) {
            continue;
        }
        ++h->kutilmoqda;
        t->hasUnsavedInput([h, lp](bool u) {
            h->bor += u ? 1 : 0;
            if (--h->kutilmoqda == 0 && lp) {
                lp->quit();
            }
        });
    }
    if (h->kutilmoqda > 0) {
        QTimer::singleShot(timeoutMs, &loop, &QEventLoop::quit);
        loop.exec(QEventLoop::ExcludeUserInputEvents);
    }
    return h->bor + std::max(0, h->kutilmoqda);
}

bool BrowserWindow::requestCloseTabs(const QList<BrowserTab*>& tabs)
{
    QList<QPointer<BrowserTab>> list;
    for (BrowserTab* t : tabs) {
        if (t && tabs_.contains(t)) {
            list.append(t);
        }
    }
    if (list.isEmpty()) {
        return false;
    }
    const int n = unsavedTabCount(tabs);
    if (n > 0) {
        const QString text = tabs.size() == 1
            ? tr("Bu varaqda yozilgan, hali yuborilmagan matn bor. Varaq yopilsa, u yo'qoladi.")
            : tr("%1 ta varaqda yozilgan, hali yuborilmagan matn bor. Varaqlar yopilsa, u yo'qoladi.").arg(n);
        if (!confirm(tr("Yozilgan matn yo'qoladi"), text, tabs.size() == 1 ? tr("Varaqni yopish") : tr("Varaqlarni yopish"))) {
            return false;
        }
    }
    for (const QPointer<BrowserTab>& p : list) {
        if (p && tabs_.contains(p.data())) {
            closeTab(tabs_.indexOf(p.data()));
        }
    }
    return true;
}

void BrowserWindow::reopenClosedTab()
{
    if (closed_.isEmpty()) {
        showToast(tr("Yaqinda yopilgan varaq yo'q"));
        return;
    }
    const TabState st = closed_.takeLast();
    const int edi = closedAt_.isEmpty() ? int(tabs_.size()) : closedAt_.takeLast();
    BrowserTab* t = addTab({}, false, false);
    t->restore(st, true);
    // Avvalgi o'rniga qaytadi (mahkamlanganlar boshida qolishi sharti bilan).
    moveTab(tabs_.indexOf(t), std::min(edi, int(tabs_.size()) - 1));
    setCurrent(tabs_.indexOf(t));
}

void BrowserWindow::restoreSession(const WindowState& st)
{
    if (st.tabs.isEmpty()) {
        return;
    }
    // Joriy oynada faqat bitta bo'sh yangi varaq bo'lsa — uning o'rniga tiklanadi.
    BrowserTab* blank = (tabs_.size() == 1 && tabs_[0]->isNewTab()) ? tabs_[0] : nullptr;
    QList<BrowserTab*> created;
    for (const TabState& ts : st.tabs) {
        BrowserTab* t = addTab({}, false, false);
        t->restore(ts, true);   // hammasi «uxlab» turadi
        created.append(t);
    }
    // Eski sessiyada mahkamlanganlar tarqalgan bo'lsa ham — ular boshga yig'iladi (tartib saqlanadi).
    std::stable_partition(tabs_.begin(), tabs_.end(), [](const BrowserTab* x) { return x->isPinned(); });
    refreshTabs();
    const int active = std::clamp(st.current, 0, int(created.size()) - 1);
    // Avval faol varaq uyg'otiladi (setCurrent ichida).
    setCurrent(tabs_.indexOf(created[active]));
    if (blank) {
        closeTab(tabs_.indexOf(blank));
    }
}

WindowState BrowserWindow::sessionState() const
{
    WindowState w;
    for (const BrowserTab* t : tabs_) {
        w.tabs.append(t->state());
    }
    w.current = std::max(0, current_);
    w.geometry = saveGeometry();
    return w;
}

void BrowserWindow::saveSessionIfLast()
{
    SessionKeeper& k = SessionKeeper::instance();
    if (maxfiy_ || k.quitting() || !Settings::instance().saveSession()) {
        // Butun ilova yopilayotganda hamma oynalar birga, oldinroq saqlangan.
        return;
    }
    for (BrowserWindow* w : windows()) {
        if (w != this && !w->isPrivate() && !w->closing_) {
            // Boshqa oddiy oynalar qoladi: ular (bu oynasiz) birozdan keyin saqlanadi.
            k.schedule();
            return;
        }
    }
    // Oxirgi oddiy oyna: aynan uning holati saqlanadi.
    const WindowState st = sessionState();
    if (SessionStore::realTabCount({st}) == 0 && k.hasPending()) {
        return;   // faqat bo'sh varaqlar — «Davom etish»ni kutayotgan eski seans o'chirilmaydi
    }
    if (!SessionStore::save({st})) {
        qWarning("Robin: sessiyani saqlab bo'lmadi: %s", qPrintable(SessionStore::path()));
    }
}

} // namespace robin
