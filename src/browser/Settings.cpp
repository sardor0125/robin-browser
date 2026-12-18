#include "Settings.h"

#include <algorithm>

#include <QDir>
#include <QStandardPaths>

namespace robin {

QString Settings::profileDir()
{
    static const QString dir = [] {
        QString d = qEnvironmentVariable("ROBIN_PROFILE_DIR");
        if (d.isEmpty()) {
            d = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        }
        QDir().mkpath(d);
        return d;
    }();
    return dir;
}

Settings& Settings::instance()
{
    static Settings s;
    return s;
}

Settings::Settings()
    : s_(QDir(profileDir()).filePath(QStringLiteral("robin.ini")), QSettings::IniFormat)
{
}

void Settings::set(const QString& key, const QVariant& v)
{
    if (s_.value(key) == v) {
        return;
    }
    s_.setValue(key, v);
    emit changed(key);
}

QList<SearchEngine> Settings::searchEngines()
{
    return {
        {QStringLiteral("google"), QStringLiteral("Google"), QStringLiteral("https://www.google.com/search?q=%1")},
        {QStringLiteral("duckduckgo"), QStringLiteral("DuckDuckGo"), QStringLiteral("https://duckduckgo.com/?q=%1")},
        {QStringLiteral("bing"), QStringLiteral("Bing"), QStringLiteral("https://www.bing.com/search?q=%1")},
        {QStringLiteral("yandex"), QStringLiteral("Yandex"), QStringLiteral("https://yandex.uz/search/?text=%1")},
    };
}

SearchEngine Settings::searchEngine() const
{
    const QString key = s_.value(QStringLiteral("search/engine"), QStringLiteral("google")).toString();
    for (const auto& e : searchEngines()) {
        if (e.key == key) {
            return e;
        }
    }
    return searchEngines().front();
}

void Settings::setSearchEngine(const QString& key) { set(QStringLiteral("search/engine"), key); }

QString Settings::startup() const { return s_.value(QStringLiteral("general/startup"), QStringLiteral("newtab")).toString(); }
void Settings::setStartup(const QString& v) { set(QStringLiteral("general/startup"), v); }
bool Settings::saveSession() const { return s_.value(QStringLiteral("general/saveSession"), true).toBool(); }
void Settings::setSaveSession(bool on) { set(QStringLiteral("general/saveSession"), on); }

QString Settings::theme() const { return s_.value(QStringLiteral("appearance/theme"), QStringLiteral("dark")).toString(); }
void Settings::setTheme(const QString& v) { set(QStringLiteral("appearance/theme"), v); }
QString Settings::design() const
{
    static const QStringList known = {QStringLiteral("original"), QStringLiteral("aurora"), QStringLiteral("pearl"),
                                      QStringLiteral("eclipse"), QStringLiteral("samarqand")};
    const QString v = s_.value(QStringLiteral("appearance/design"), QStringLiteral("original")).toString();
    return known.contains(v) ? v : QStringLiteral("original");
}
void Settings::setDesign(const QString& v) { set(QStringLiteral("appearance/design"), v); }
bool Settings::reduceMotion() const { return s_.value(QStringLiteral("appearance/reduceMotion"), false).toBool(); }
void Settings::setReduceMotion(bool on) { set(QStringLiteral("appearance/reduceMotion"), on); }

double Settings::defaultZoom() const { return s_.value(QStringLiteral("appearance/zoom"), 1.0).toDouble(); }
void Settings::setDefaultZoom(double z) { set(QStringLiteral("appearance/zoom"), z); }

QString Settings::language() const { return s_.value(QStringLiteral("general/language"), QStringLiteral("uz")).toString(); }
void Settings::setLanguage(const QString& v) { set(QStringLiteral("general/language"), v); }

QString Settings::downloadDir() const
{
    QString d = s_.value(QStringLiteral("downloads/dir")).toString();
    if (d.isEmpty()) {
        d = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    }
    return d;
}
void Settings::setDownloadDir(const QString& v) { set(QStringLiteral("downloads/dir"), v); }

bool Settings::sidebarCollapsed() const { return s_.value(QStringLiteral("ui/sidebarCollapsed"), false).toBool(); }
void Settings::setSidebarCollapsed(bool on) { set(QStringLiteral("ui/sidebarCollapsed"), on); }

QString Settings::ntpBackground() const { return s_.value(QStringLiteral("ui/ntpBackground"), QStringLiteral("wallpaper")).toString(); }
void Settings::setNtpBackground(const QString& v) { set(QStringLiteral("ui/ntpBackground"), v); }
bool Settings::ntpShowLinks() const { return s_.value(QStringLiteral("ntp/showLinks"), true).toBool(); }
void Settings::setNtpShowLinks(bool on) { set(QStringLiteral("ntp/showLinks"), on); }
bool Settings::kidsButton() const { return s_.value(QStringLiteral("toolbar/kidsButton"), true).toBool(); }
void Settings::setKidsButton(bool on) { set(QStringLiteral("toolbar/kidsButton"), on); }

QString Settings::graphicsMode() const { return s_.value(QStringLiteral("graphics/mode"), QStringLiteral("auto")).toString(); }
void Settings::setGraphicsMode(const QString& v)
{
    if (v != graphicsMode()) {
        s_.setValue(QStringLiteral("graphics/fallback"), false);
        s_.setValue(QStringLiteral("graphics/probe"), false);
    }
    set(QStringLiteral("graphics/mode"), v);
}
bool Settings::graphicsFallback() const { return s_.value(QStringLiteral("graphics/fallback"), false).toBool(); }
void Settings::setGraphicsFallback(bool on) { set(QStringLiteral("graphics/fallback"), on); }
bool Settings::graphicsProbePending() const { return s_.value(QStringLiteral("graphics/probe"), false).toBool(); }
void Settings::setGraphicsProbePending(bool on) { set(QStringLiteral("graphics/probe"), on); }
bool Settings::lowMemorySleep() const { return s_.value(QStringLiteral("tabs/lowMemorySleep"), true).toBool(); }
void Settings::setLowMemorySleep(bool on) { set(QStringLiteral("tabs/lowMemorySleep"), on); }
void Settings::sync() { s_.sync(); }
bool Settings::smoothScroll() const { return s_.value(QStringLiteral("ui/smoothScroll"), false).toBool(); }
void Settings::setSmoothScroll(bool on) { set(QStringLiteral("ui/smoothScroll"), on); }
bool Settings::compactTitleBar() const { return s_.value(QStringLiteral("ui/compactTitleBar"), false).toBool(); }
void Settings::setCompactTitleBar(bool on) { set(QStringLiteral("ui/compactTitleBar"), on); }

bool Settings::focusDefaultOn() const { return s_.value(QStringLiteral("focus/defaultOn"), false).toBool(); }
void Settings::setFocusDefaultOn(bool on) { set(QStringLiteral("focus/defaultOn"), on); }
QStringList Settings::focusEnabledDomains() const { return s_.value(QStringLiteral("focus/enabled")).toStringList(); }
void Settings::setFocusEnabledDomains(const QStringList& d) { set(QStringLiteral("focus/enabled"), d); }
QStringList Settings::focusDisabledDomains() const { return s_.value(QStringLiteral("focus/disabled")).toStringList(); }
void Settings::setFocusDisabledDomains(const QStringList& d) { set(QStringLiteral("focus/disabled"), d); }
bool Settings::focusOption(const QString& key, bool def) const { return s_.value(QStringLiteral("focus/opt/") + key, def).toBool(); }
void Settings::setFocusOption(const QString& key, bool on) { set(QStringLiteral("focus/opt/") + key, on); }
void Settings::clearFocusOptions()
{
    s_.remove(QStringLiteral("focus/opt"));
    s_.remove(QStringLiteral("focus/enabled"));
    s_.remove(QStringLiteral("focus/disabled"));
    emit changed(QStringLiteral("focus/opt"));
}
bool Settings::dictHighlight() const { return s_.value(QStringLiteral("dict/highlight"), true).toBool(); }
void Settings::setDictHighlight(bool on) { set(QStringLiteral("dict/highlight"), on); }

bool Settings::memoryEnabled() const { return s_.value(QStringLiteral("memory/enabled"), false).toBool(); }
void Settings::setMemoryEnabled(bool on) { set(QStringLiteral("memory/enabled"), on); }
int Settings::memoryDays() const { return std::max(0, s_.value(QStringLiteral("memory/days"), 90).toInt()); }
void Settings::setMemoryDays(int d) { set(QStringLiteral("memory/days"), std::max(0, d)); }
int Settings::memoryMaxMB() const { return std::clamp(s_.value(QStringLiteral("memory/maxMB"), 200).toInt(), 10, 5000); }
void Settings::setMemoryMaxMB(int mb) { set(QStringLiteral("memory/maxMB"), std::clamp(mb, 10, 5000)); }

bool Settings::livePaused() const { return s_.value(QStringLiteral("live/paused"), false).toBool(); }
void Settings::setLivePaused(bool on) { set(QStringLiteral("live/paused"), on); }
bool Settings::liveSystemNotify() const { return s_.value(QStringLiteral("live/systemNotify"), true).toBool(); }
void Settings::setLiveSystemNotify(bool on) { set(QStringLiteral("live/systemNotify"), on); }

bool Settings::tabSleepEnabled() const { return s_.value(QStringLiteral("saving/sleepTabs"), false).toBool(); }
void Settings::setTabSleepEnabled(bool on) { set(QStringLiteral("saving/sleepTabs"), on); }
int Settings::tabSleepMinutes() const
{
    const int m = s_.value(QStringLiteral("saving/sleepMinutes"), 30).toInt();
    return m >= 5 ? m : 30;
}
void Settings::setTabSleepMinutes(int m) { set(QStringLiteral("saving/sleepMinutes"), m); }

} // namespace robin
