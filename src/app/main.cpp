// Robin — dastur kirish nuqtasi.
// Bu yerda faqat ishga tushirish tartibi: sozlamalar, mavzu, saqlash, birinchi oyna.

#include "AppInit.h"
#include "BrowserWindow.h"
#include "KidsMode.h"
#include "KidsWindow.h"
#include "NewTabPage.h"
#include "ProcessStats.h"
#include "SessionStore.h"
#include "Settings.h"

#include <QApplication>
#include <QDir>

using namespace robin;

int main(int argc, char* argv[])
{
    ProcessStats::markStart();
    prepareApplication();
    QApplication app(argc, argv);
    initApplication(app);

    // Oldingi seans: «tiklash» tanlangan bo'lsa — darhol, aks holda yangi varaqda «Davom etish».
    const QList<WindowState> session = SessionStore::load();
    const int realTabs = SessionStore::realTabCount(session);
    const bool restore = Settings::instance().startup() == QLatin1String("restore");

    auto* first = new BrowserWindow(false);
    if (restore && realTabs > 0) {
        if (!session.first().geometry.isEmpty()) {
            first->restoreGeometry(session.first().geometry);
        }
        first->addTab();
        first->restoreSession(session.first());   // faol varaq birinchi yuklanadi
        for (int i = 1; i < session.size(); ++i) {
            auto* w = new BrowserWindow(false);
            w->addTab();
            w->restoreSession(session[i]);
            w->show();
        }
    } else {
        if (realTabs > 0) {
            NewTabPage::setResumeInfo(SessionStore::label(session), realTabs);
        }
        first->addTab();
        // Buyruq qatoridagi manzillar (masalan: Robin.exe https://example.com).
        const QStringList args = app.arguments().mid(1);
        for (const QString& a : args) {
            if (!a.startsWith(QLatin1Char('-'))) {
                first->addTab(QUrl::fromUserInput(a, QDir::currentPath()), true, false);
            }
        }
        if (first->tabCount() > 1 && first->tabAt(0)->isNewTab()) {
            first->closeTab(0);
        }
    }
    if (KidsMode::instance().active()) {
        // Oxirgi marta bolalar bo'limidan chiqilmagan: yana shu bo'limdan boshlanadi.
        KidsWindow::enter();
    } else {
        first->show();
    }
    startBackgroundServices();

    const int rc = app.exec();
    shutdownApplication();   // oynalar profil va QApplication'dan oldin yopiladi
    return rc;
}
