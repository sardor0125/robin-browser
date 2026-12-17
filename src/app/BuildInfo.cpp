#include "BuildInfo.h"

#ifndef ROBIN_VERSION
#define ROBIN_VERSION "0.0.0"
#endif
#ifndef ROBIN_COMMIT
#define ROBIN_COMMIT ""
#endif
#ifndef ROBIN_BUILD_DATE
#define ROBIN_BUILD_DATE ""
#endif

namespace robin::buildinfo {

QString version()
{
    return QStringLiteral(ROBIN_VERSION);
}

QString commit()
{
    const QString c = QStringLiteral(ROBIN_COMMIT).trimmed();
    return c.isEmpty() ? QStringLiteral("noma'lum") : c.left(7);
}

QString date()
{
    return QStringLiteral(ROBIN_BUILD_DATE);
}

QString label()
{
    QString s = QStringLiteral("Robin %1 · %2").arg(version(), commit());
    if (!date().isEmpty()) {
        s += QStringLiteral(" · ") + date();
    }
    return s;
}

} // namespace robin::buildinfo
