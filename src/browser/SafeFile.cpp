#include "SafeFile.h"

#include <QCoreApplication>
#include <QSaveFile>

namespace robin {

bool saveFileAtomically(const QString& path, const QByteArray& data, QString* error)
{
    QSaveFile f(path);
    bool ok = f.open(QIODevice::WriteOnly);
    if (ok) {
        ok = f.write(data) == data.size();
        if (!ok) {
            f.cancelWriting();
        }
    }
    QString reason = f.errorString();
    if (ok) {
        ok = f.commit();
        reason = f.errorString();
    }
    if (!ok && error) {
        *error = reason.isEmpty() ? QCoreApplication::translate("robin::SafeFile", "noma'lum sabab") : reason;
    }
    return ok;
}

} // namespace robin
