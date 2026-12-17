#pragma once

#include <QByteArray>
#include <QString>

namespace robin {

// Faylni xavfsiz yozish: avval vaqtincha faylga to'liq yoziladi, barcha baytlar yozilgani tekshiriladi,
// keyin bitta qadamda asl faylning o'rniga qo'yiladi. Yozish yarim yo'lda uzilsa eski fayl o'zgarmaydi.
// error — foydalanuvchiga ko'rsatiladigan sabab.
bool saveFileAtomically(const QString& path, const QByteArray& data, QString* error = nullptr);

} // namespace robin
