// Robin — dastur kirish nuqtasi.
// Bu yerda faqat ishga tushirish tartibi: sozlamalar, mavzu, saqlash, birinchi oyna.

#include "AppInit.h"
#include "BrowserWindow.h"
#include "KidsMode.h"
#include "KidsWindow.h"
#include "ProcessStats.h"
#include "SessionKeeper.h"
#include "Settings.h"

#include <QApplication>

using namespace robin;

int main(int argc, char* argv[])
{
    ProcessStats::markStart();
    prepareApplication();
    QApplication app(argc, argv);
    initApplication(app);

    // Oldingi seans («tiklash» tanlangan bo'lsa — darhol, aks holda yangi varaqda «Davom etish»)
    // va buyruq qatoridagi manzillar.
    BrowserWindow* first = SessionKeeper::openStartup(app.arguments().mid(1));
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
