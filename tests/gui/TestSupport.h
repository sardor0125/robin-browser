// GUI sinovlari uchun umumiy yordamchilar.
// Har sinov vaqtinchalik profil papkasida ishlaydi: foydalanuvchining haqiqiy
// tarixi, xatcho'plari va sozlamalariga hech qachon tegilmaydi.
#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QtGlobal>

#include <functional>

namespace robin::test {

// QApplication yaratilishidan OLDIN chaqiriladi (Settings/Storage hali ochilmagan bo'lishi kerak).
inline QTemporaryDir& tempProfile()
{
    static QTemporaryDir dir;
    static const bool tayyor = [] {
        qputenv("ROBIN_PROFILE_DIR", dir.path().toUtf8());
        qputenv("ROBIN_TEST", "1");
        return true;
    }();
    Q_UNUSED(tayyor);
    return dir;
}

// Shart bajarilguncha voqealarni aylantiradi (QTRY_* dan moslashuvchanroq).
inline bool waitFor(const std::function<bool()>& shart, int ms = 15000)
{
    QDeadlineTimer muddat(ms);
    while (!shart()) {
        if (muddat.hasExpired()) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    }
    return true;
}

} // namespace robin::test

// QTEST_MAIN o'rniga: avval vaqtinchalik profil, keyin dastur.
#define ROBIN_TEST_MAIN(Klass)                                                                                         \
    int main(int argc, char* argv[])                                                                                   \
    {                                                                                                                  \
        robin::test::tempProfile();                                                                                    \
        robin::prepareApplication();                                                                                   \
        QApplication app(argc, argv);                                                                                  \
        robin::initApplication(app);                                                                                   \
        Klass t;                                                                                                       \
        const int r = QTest::qExec(&t, argc, argv);                                                                    \
        robin::shutdownApplication();                                                                                  \
        return r;                                                                                                      \
    }
