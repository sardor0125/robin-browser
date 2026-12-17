#include "Graphics.h"

#include "Settings.h"

#include <QTimer>

namespace robin::graphics {

namespace {

QString g_active;
bool g_noted = false;

// Ikki ro'yxatni birlashtiradi: foydalanuvchi o'zi yozgan bayroqlar saqlanadi.
QByteArray mergeFlags(const QByteArray& existing, const QStringList& ours)
{
    QByteArray out = existing.trimmed();
    for (const QString& f : ours) {
        const QByteArray b = f.toUtf8();
        if (out.contains(b)) {
            continue;
        }
        if (!out.isEmpty()) {
            out += ' ';
        }
        out += b;
    }
    return out;
}

} // namespace

Mode modeFromKey(const QString& key)
{
    if (key == QLatin1String("opengl")) {
        return Mode::OpenGL;
    }
    if (key == QLatin1String("off")) {
        return Mode::Ochiq;
    }
    if (key == QLatin1String("force")) {
        return Mode::Majburiy;
    }
    return Mode::Avtomatik;
}

QString keyOf(Mode m)
{
    switch (m) {
    case Mode::OpenGL:
        return QStringLiteral("opengl");
    case Mode::Ochiq:
        return QStringLiteral("off");
    case Mode::Majburiy:
        return QStringLiteral("force");
    case Mode::Avtomatik:
        break;
    }
    return QStringLiteral("auto");
}

Plan plan(Mode mode, bool fallback)
{
    Plan p;
    switch (mode) {
    case Mode::Ochiq:
        p.chromiumFlags = {QStringLiteral("--disable-gpu"), QStringLiteral("--disable-gpu-compositing")};
        return p;
    case Mode::Avtomatik:
        // Chromium'ning moslik qarori saqlanadi: hech narsa majburlanmaydi, sinov ham kerak emas.
        return p;
    case Mode::OpenGL:
        p.openGL = true;
        break;
    case Mode::Majburiy:
        break;
    }
    if (fallback) {
        // Avvalgi safar majburlash yordam bermadi: Chromium o'zi tanlasin.
        return p;
    }
    p.chromiumFlags = {QStringLiteral("--ignore-gpu-blocklist"), QStringLiteral("--enable-gpu-rasterization")};
    p.needsProbe = true;
    return p;
}

void applyBeforeApp()
{
    Settings& s = Settings::instance();
    const Mode mode = modeFromKey(s.graphicsMode());
    bool fallback = s.graphicsFallback();
    if (!fallback && (mode == Mode::Majburiy || mode == Mode::OpenGL) && s.graphicsProbePending()) {
        // Oldingi safar video kartani majburlab yoqdik, lekin birorta sahifa ko'rinmay Robin yopildi
        // (ehtimol drayver tufayli qulagan). Endi xavfsiz yo'l.
        fallback = true;
        s.setGraphicsFallback(true);
    }
    const Plan p = plan(mode, fallback);
    s.setGraphicsProbePending(p.needsProbe);
    s.sync();

    if (!p.chromiumFlags.isEmpty()) {
        qputenv("QTWEBENGINE_CHROMIUM_FLAGS", mergeFlags(qgetenv("QTWEBENGINE_CHROMIUM_FLAGS"), p.chromiumFlags));
    }
    if (p.openGL) {
        if (qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND")) {
            qputenv("QSG_RHI_BACKEND", "opengl");
        }
        if (qEnvironmentVariableIsEmpty("QT_WIDGETS_RHI_BACKEND")) {
            qputenv("QT_WIDGETS_RHI_BACKEND", "opengl");
        }
    }
    switch (mode) {
    case Mode::Ochiq:
        g_active = QStringLiteral("off");
        break;
    case Mode::OpenGL:
        g_active = fallback ? QStringLiteral("opengl-fallback") : QStringLiteral("opengl");
        break;
    case Mode::Majburiy:
        g_active = fallback ? QStringLiteral("force-fallback") : QStringLiteral("force");
        break;
    case Mode::Avtomatik:
        g_active = QStringLiteral("auto");
        break;
    }
}

QString activeKey() { return g_active; }

void noteWebPageShown()
{
    if (g_noted) {
        return;
    }
    g_noted = true;
    // Sahifa chizildi va 8 soniya davomida Robin qulamadi — video karta yo'li ishlayapti.
    QTimer::singleShot(8000, [] {
        Settings::instance().setGraphicsProbePending(false);
        Settings::instance().sync();
    });
}

void noteCleanExit()
{
    if (g_noted && Settings::instance().graphicsProbePending()) {
        Settings::instance().setGraphicsProbePending(false);
        Settings::instance().sync();
    }
}

QString activeDescription()
{
    const QString check = QObject::tr(" Amalda video karta ishlayaptimi — «Holatini ko'rish» tugmasi ko'rsatadi.");
    if (g_active == QLatin1String("off")) {
        return QObject::tr("Hozir: video kartasiz, sahifani protsessor chizmoqda.");
    }
    if (g_active.endsWith(QLatin1String("-fallback"))) {
        return QObject::tr("Tanlangan rejim video kartani majburlaydi, lekin bu oldingi safar ishlamadi, shuning "
                           "uchun hozir Chromium o'zi tanlamoqda. Rejimni qayta tanlasangiz, yana urinib ko'radi.")
            + check;
    }
    if (g_active == QLatin1String("opengl")) {
        return QObject::tr("Hozir: muqobil (OpenGL) usul, video karta majburlab yoqilgan.") + check;
    }
    if (g_active == QLatin1String("force")) {
        return QObject::tr("Hozir: video karta Chromium ro'yxatiga qaramay majburlab yoqilgan.") + check;
    }
    if (g_active == QLatin1String("auto")) {
        return QObject::tr("Hozir: Chromium video kartani o'zi tanlamoqda. Sahifalar sekin aylansa, "
                           "«Video kartani majburlash»ni sinab ko'ring.")
            + check;
    }
    return QString();
}

} // namespace robin::graphics
