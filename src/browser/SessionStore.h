// SessionStore — ochiq varaqlarni diskka yozish va tiklash (JSON).
// Fayl: <profil>/session.json. Maxfiy oynalar HECH QACHON yozilmaydi.
// Tiklashda faol varaq darhol yuklanadi, qolganlari «uxlab» turadi.
#pragma once

#include "BrowserTab.h"

#include <QByteArray>
#include <QList>
#include <QString>

namespace robin {

struct WindowState {
    QList<TabState> tabs;
    int current = 0;
    QByteArray geometry;
};

class SessionStore {
public:
    static QString path();
    static bool save(const QList<WindowState>& windows);
    static QList<WindowState> load();
    static void clear();

    // «Davom etish» qatori uchun: sessiyada haqiqiy sahifali varaqlar soni
    // va qisqa nom ("Dizayn" guruhi yoki faol varaq domeni).
    static int realTabCount(const QList<WindowState>& windows);
    static QString label(const QList<WindowState>& windows);

    // Sinovlar uchun
    static QByteArray toJson(const QList<WindowState>& windows);
    static QList<WindowState> fromJson(const QByteArray& json);
};

} // namespace robin
