#include "SessionStore.h"

#include "Settings.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUrl>

namespace robin {

namespace {
bool isReal(const TabState& t)
{
    return !t.url.isEmpty() || !t.entries.isEmpty();
}
} // namespace

QString SessionStore::path()
{
    return QDir(Settings::profileDir()).filePath(QStringLiteral("session.json"));
}

QByteArray SessionStore::toJson(const QList<WindowState>& windows)
{
    QJsonArray ws;
    for (const WindowState& w : windows) {
        QJsonArray tabs;
        for (const TabState& t : w.tabs) {
            QJsonObject o;
            o[QStringLiteral("url")] = t.url;
            o[QStringLiteral("title")] = t.title;
            o[QStringLiteral("pinned")] = t.pinned;
            o[QStringLiteral("muted")] = t.muted;
            o[QStringLiteral("group")] = t.group;
            o[QStringLiteral("zoom")] = t.zoom;
            o[QStringLiteral("current")] = t.current;
            if (!t.history.isEmpty()) {
                o[QStringLiteral("history")] = QString::fromLatin1(t.history.toBase64());
            }
            QJsonArray es;
            for (const NavEntry& e : t.entries) {
                es.append(QJsonObject{{QStringLiteral("url"), e.url}, {QStringLiteral("title"), e.title}});
            }
            o[QStringLiteral("entries")] = es;
            tabs.append(o);
        }
        QJsonObject wo;
        wo[QStringLiteral("tabs")] = tabs;
        wo[QStringLiteral("current")] = w.current;
        wo[QStringLiteral("geometry")] = QString::fromLatin1(w.geometry.toBase64());
        ws.append(wo);
    }
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("windows")] = ws;
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

QList<WindowState> SessionStore::fromJson(const QByteArray& json)
{
    QList<WindowState> out;
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    if (root.value(QStringLiteral("version")).toInt() != 1) {
        return out;
    }
    for (const QJsonValue& wv : root.value(QStringLiteral("windows")).toArray()) {
        const QJsonObject wo = wv.toObject();
        WindowState w;
        // Saqlangan faol varaq indeksi asl ro'yxatga tegishli. Ba'zi varaqlar tashlab
        // yuborilsa (ruxsat etilmagan sxema), indeks yangi ro'yxatga moslab o'tkaziladi.
        const int savedCurrent = wo.value(QStringLiteral("current")).toInt();
        int kept = -1;          // faol varaq saqlandimi (yangi indeksi)
        int nearestBefore = -1; // faol varaqdan oldingi eng yaqin saqlangan varaq
        int nearestAfter = -1;  // undan keyingi eng yaqin saqlangan varaq
        int original = -1;
        for (const QJsonValue& tv : wo.value(QStringLiteral("tabs")).toArray()) {
            ++original;
            const QJsonObject o = tv.toObject();
            TabState t;
            t.url = o.value(QStringLiteral("url")).toString();
            // Faqat ruxsat etilgan sxemalar tiklanadi.
            const QString scheme = QUrl(t.url).scheme().toLower();
            if (!t.url.isEmpty() && scheme != QLatin1String("http") && scheme != QLatin1String("https")
                && scheme != QLatin1String("file")) {
                continue;
            }
            t.title = o.value(QStringLiteral("title")).toString();
            t.pinned = o.value(QStringLiteral("pinned")).toBool();
            t.muted = o.value(QStringLiteral("muted")).toBool();
            t.group = o.value(QStringLiteral("group")).toString();
            t.zoom = o.value(QStringLiteral("zoom")).toDouble(1.0);
            t.current = o.value(QStringLiteral("current")).toInt(-1);
            t.history = QByteArray::fromBase64(o.value(QStringLiteral("history")).toString().toLatin1());
            for (const QJsonValue& ev : o.value(QStringLiteral("entries")).toArray()) {
                NavEntry e;
                e.url = ev.toObject().value(QStringLiteral("url")).toString();
                e.title = ev.toObject().value(QStringLiteral("title")).toString();
                t.entries.append(e);
            }
            if (t.current >= t.entries.size()) {
                t.current = t.entries.size() - 1;
            }
            const int idx = int(w.tabs.size());
            if (original == savedCurrent) {
                kept = idx;
            } else if (original < savedCurrent) {
                nearestBefore = idx;
            } else if (nearestAfter < 0) {
                nearestAfter = idx;
            }
            w.tabs.append(t);
        }
        // Faol varaq tashlangan bo'lsa — keyingi (bo'lmasa oldingi) eng yaqin varaq faol bo'ladi.
        int cur = kept >= 0 ? kept : (nearestAfter >= 0 ? nearestAfter : nearestBefore);
        w.current = std::clamp(cur, 0, std::max(0, int(w.tabs.size()) - 1));
        w.geometry = QByteArray::fromBase64(wo.value(QStringLiteral("geometry")).toString().toLatin1());
        if (!w.tabs.isEmpty()) {
            out.append(w);
        }
    }
    return out;
}

bool SessionStore::save(const QList<WindowState>& windows)
{
    if (realTabCount(windows) == 0) {
        clear();
        return true;
    }
    QSaveFile f(path());
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    f.write(toJson(windows));
    return f.commit();
}

QList<WindowState> SessionStore::load()
{
    QFile f(path());
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    return fromJson(f.readAll());
}

void SessionStore::clear()
{
    QFile::remove(path());
}

int SessionStore::realTabCount(const QList<WindowState>& windows)
{
    int n = 0;
    for (const auto& w : windows) {
        for (const auto& t : w.tabs) {
            n += isReal(t) ? 1 : 0;
        }
    }
    return n;
}

QString SessionStore::label(const QList<WindowState>& windows)
{
    if (windows.isEmpty() || windows.first().tabs.isEmpty()) {
        return {};
    }
    const WindowState& w = windows.first();
    const TabState& active = w.tabs.value(w.current);
    if (!active.group.isEmpty()) {
        return active.group;
    }
    // Faol varaq bo'sh bo'lsa, birinchi haqiqiy varaq olinadi.
    const TabState* t = isReal(active) ? &active : nullptr;
    for (const auto& x : w.tabs) {
        if (!t && isReal(x)) {
            t = &x;
        }
    }
    if (!t) {
        return {};
    }
    QString host = QUrl(t->url).host();
    if (host.startsWith(QLatin1String("www."))) {
        host = host.mid(4);
    }
    return host.isEmpty() ? t->title : host;
}

} // namespace robin
