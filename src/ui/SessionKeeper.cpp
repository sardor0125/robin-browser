#include "SessionKeeper.h"

#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "NewTabPage.h"
#include "Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QPointer>
#include <QTimer>

namespace robin {

SessionKeeper& SessionKeeper::instance()
{
    static SessionKeeper* k = new SessionKeeper();   // ilova bilan birga yashaydi
    return *k;
}

SessionKeeper::SessionKeeper()
    : QObject(QCoreApplication::instance())
{
    timer_ = new QTimer(this);
    timer_->setSingleShot(true);
    timer_->setInterval(2000);
    connect(timer_, &QTimer::timeout, this, [this] { saveNow(); });
    connect(&Settings::instance(), &Settings::changed, this, [this](const QString& key) {
        if (key != QLatin1String("general/saveSession")) {
            return;
        }
        if (!Settings::instance().saveSession()) {
            // Saqlash o'chirildi: eski seans ham, «Davom etish» taklifi ham qolmaydi.
            timer_->stop();
            SessionStore::clear();
            clearPending();
        } else {
            schedule();
        }
    });
    // Windows seansi tugayotganda (kompyuter o'chirilmoqda) — hamma oynalar birga saqlanadi.
    if (auto* g = qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        connect(g, &QGuiApplication::commitDataRequest, this, [this] { saveNow(); });
    }
}

void SessionKeeper::setDelayMs(int ms)
{
    timer_->setInterval(ms);
}

void SessionKeeper::schedule()
{
    if (quitting_ || !Settings::instance().saveSession()) {
        return;
    }
    if (!timer_->isActive()) {
        timer_->start();   // birinchi o'zgarishdan ko'pi bilan ~2 soniya keyin
    }
}

QList<WindowState> SessionKeeper::collect() const
{
    QList<WindowState> out;
    for (BrowserWindow* w : BrowserWindow::windows()) {
        if (!w->isPrivate() && !w->isClosing()) {
            out.append(w->sessionState());
        }
    }
    return out;
}

bool SessionKeeper::saveNow()
{
    timer_->stop();
    if (!Settings::instance().saveSession()) {
        return true;
    }
    const QList<WindowState> s = collect();
    if (s.isEmpty()) {
        // Oddiy oyna qolmadi (oxirgisi o'zi saqlaydi) — faylga tegilmaydi.
        return true;
    }
    if (SessionStore::realTabCount(s) == 0 && hasPending()) {
        // Hozir faqat bo'sh varaqlar, oldingi seans esa hali «Davom etish»ni kutmoqda:
        // eski faylni bo'sh holat bilan o'chirib yubormaymiz.
        return true;
    }
    const bool ok = SessionStore::save(s);
    ++saves_;
    if (!ok && !failReported_) {
        failReported_ = true;
        emit saveFailed();
    } else if (ok) {
        failReported_ = false;
    }
    return ok;
}

void SessionKeeper::quitAll()
{
    saveNow();
    quitting_ = true;
    const QList<BrowserWindow*> ws = BrowserWindow::windows();
    for (BrowserWindow* w : ws) {
        QPointer<BrowserWindow> p(w);
        if (p && !p->isClosing() && !p->close()) {
            // Foydalanuvchi yopishni bekor qildi (masalan, yozilgan matn yoki yuklama tufayli).
            if (p->isHidden()) {
                p->show();
            }
            quitting_ = false;
            schedule();
            return;
        }
    }
    // Hamma oynalar yopilish yo'lida (o'chirilishi navbatda). Ilova odatda shu yerda tugaydi;
    // tugamasa (masalan, sinovda) — keyingi oynalar odatdagidek saqlanadi.
    quitting_ = false;
}

void SessionKeeper::setPending(const QList<WindowState>& s)
{
    pending_ = s;
    if (hasPending()) {
        NewTabPage::setResumeInfo(SessionStore::label(s), SessionStore::realTabCount(s));
    } else {
        NewTabPage::clearResumeInfo();
    }
}

void SessionKeeper::clearPending()
{
    pending_.clear();
    NewTabPage::clearResumeInfo();
}

void SessionKeeper::resumeInto(BrowserWindow* into)
{
    const QList<WindowState> s = pending_;
    clearPending();
    if (s.isEmpty() || !into) {
        return;
    }
    into->restoreSession(s.first());
    for (int i = 1; i < s.size(); ++i) {
        auto* w = new BrowserWindow(false);
        if (!s[i].geometry.isEmpty()) {
            w->restoreGeometry(s[i].geometry);
        }
        w->addTab();
        w->restoreSession(s[i]);
        w->show();
    }
    schedule();
}

BrowserWindow* SessionKeeper::openStartup(const QStringList& args)
{
    Settings& st = Settings::instance();
    QList<WindowState> session;
    if (st.saveSession()) {
        session = SessionStore::load();
    } else {
        // Saqlash o'chiq: eski fayl qolib ketgan bo'lsa — o'chiriladi, taklif qilinmaydi.
        SessionStore::clear();
    }
    const int realTabs = SessionStore::realTabCount(session);
    const bool restore = st.startup() == QLatin1String("restore") && realTabs > 0;

    auto* first = new BrowserWindow(false);
    if (restore) {
        if (!session.first().geometry.isEmpty()) {
            first->restoreGeometry(session.first().geometry);
        }
        first->addTab();
        first->restoreSession(session.first());   // faol varaq birinchi yuklanadi
        for (int i = 1; i < session.size(); ++i) {
            auto* w = new BrowserWindow(false);
            if (!session[i].geometry.isEmpty()) {
                w->restoreGeometry(session[i].geometry);
            }
            w->addTab();
            w->restoreSession(session[i]);
            w->show();
        }
    } else {
        if (realTabs > 0) {
            instance().setPending(session);
        }
        first->addTab();
    }
    // Buyruq qatoridagi manzillar (masalan: Robin.exe https://example.com) — har ikkala holatda.
    // Ular birinchi oynaga qo'shiladi, oxirgisi faol bo'ladi.
    BrowserTab* last = nullptr;
    for (const QString& a : args) {
        if (a.isEmpty() || a.startsWith(QLatin1Char('-'))) {
            continue;
        }
        const QUrl u = QUrl::fromUserInput(a, QDir::currentPath());
        if (u.isValid() && !u.isEmpty()) {
            last = first->addTab(u, false, false);
        }
    }
    if (last) {
        first->setCurrent(first->indexOfTab(last));
        if (!restore && first->tabCount() > 1 && first->tabAt(0)->isNewTab()) {
            first->closeTab(0);
        }
    }
    instance().schedule();
    return first;
}

} // namespace robin
