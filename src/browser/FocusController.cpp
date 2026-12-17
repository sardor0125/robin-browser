#include "FocusController.h"

#include "Settings.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

namespace robin {

namespace {
const QString kScriptName = QStringLiteral("robin-focus-boot");
}

FocusController::FocusController(QWebEngineProfile* profile, bool maxfiy, QObject* parent)
    : QObject(parent), profile_(profile), maxfiy_(maxfiy)
{
    loadRules();
    // Maxfiy oyna doimiy sozlamalarni o'qiydi, lekin o'zgarishlarni faqat xotirada saqlaydi.
    const Settings& st = Settings::instance();
    for (const QString& d : st.focusEnabledDomains()) {
        enabled_.insert(d);
    }
    for (const QString& d : st.focusDisabledDomains()) {
        disabled_.insert(d);
    }
    for (const FocusSite& s : sites_) {
        for (const FocusOption& o : s.options) {
            const QString k = s.id + QLatin1Char('/') + o.key;
            options_.insert(k, st.focusOption(k, o.byDefault) && o.available);
        }
    }
    updateBootScript();
    // «O'zi yoqilsin» sozlamasi o'zgarsa, ochiq sahifalarga darhol qo'llanadi.
    connect(&Settings::instance(), &Settings::changed, this, [this](const QString& key) {
        if (key == QLatin1String("focus/defaultOn")) {
            updateBootScript();
            emit changed();
        }
    });
}

void FocusController::loadRules()
{
    QFile f(QStringLiteral(":/robin/focus/rules.json"));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        for (const QJsonValue& sv : root.value(QStringLiteral("sites")).toArray()) {
            const QJsonObject so = sv.toObject();
            FocusSite site;
            site.id = so.value(QStringLiteral("id")).toString();
            site.name = so.value(QStringLiteral("name")).toString();
            for (const QJsonValue& d : so.value(QStringLiteral("domains")).toArray()) {
                site.domains << d.toString().toLower();
            }
            for (const QJsonValue& ov : so.value(QStringLiteral("options")).toArray()) {
                const QJsonObject oo = ov.toObject();
                FocusOption o;
                o.key = oo.value(QStringLiteral("key")).toString();
                o.label = oo.value(QStringLiteral("label")).toString();
                o.hint = oo.value(QStringLiteral("hint")).toString();
                o.byDefault = oo.value(QStringLiteral("default")).toBool(true);
                o.available = oo.value(QStringLiteral("available")).toBool(true);
                for (const QJsonValue& s : oo.value(QStringLiteral("selectors")).toArray()) {
                    o.selectors << s.toString();
                }
                site.options << o;
            }
            if (!site.id.isEmpty() && !site.domains.isEmpty()) {
                sites_ << site;
            }
        }
    }
    QFile js(QStringLiteral(":/robin/focus/focus.js"));
    if (js.open(QIODevice::ReadOnly)) {
        template_ = QString::fromUtf8(js.readAll());
    }
}

QString FocusController::ruleDomain(const QUrl& url) const
{
    const QString host = url.host().toLower();
    if (host.isEmpty()) {
        return {};
    }
    for (const FocusSite& s : sites_) {
        for (const QString& d : s.domains) {
            if (host == d || host.endsWith(QLatin1Char('.') + d)) {
                return d;
            }
        }
    }
    return {};
}

const FocusSite* FocusController::siteFor(const QUrl& url) const
{
    const QString d = ruleDomain(url);
    if (d.isEmpty()) {
        return nullptr;
    }
    for (const FocusSite& s : sites_) {
        if (s.domains.contains(d)) {
            return &s;
        }
    }
    return nullptr;
}

bool FocusController::isEnabled(const QUrl& url) const
{
    const QString d = ruleDomain(url);
    if (d.isEmpty()) {
        return false;
    }
    if (enabled_.contains(d)) {
        return true;
    }
    return Settings::instance().focusDefaultOn() && !disabled_.contains(d);
}

void FocusController::setEnabled(const QUrl& url, bool on)
{
    const QString d = ruleDomain(url);
    if (d.isEmpty() || isEnabled(url) == on) {
        return;
    }
    if (on) {
        enabled_.insert(d);
        disabled_.remove(d);
    } else {
        enabled_.remove(d);
        disabled_.insert(d);
    }
    if (!maxfiy_) {
        Settings::instance().setFocusEnabledDomains(QStringList(enabled_.cbegin(), enabled_.cend()));
        Settings::instance().setFocusDisabledDomains(QStringList(disabled_.cbegin(), disabled_.cend()));
    }
    updateBootScript();
    emit changed();
}

bool FocusController::option(const QString& siteId, const QString& key) const
{
    return options_.value(siteId + QLatin1Char('/') + key, false);
}

void FocusController::setOption(const QString& siteId, const QString& key, bool on)
{
    const QString k = siteId + QLatin1Char('/') + key;
    if (options_.value(k) == on) {
        return;
    }
    options_.insert(k, on);
    if (!maxfiy_) {
        Settings::instance().setFocusOption(k, on);
    }
    updateBootScript();
    emit changed();
}

void FocusController::resetOptions(const QString& siteId)
{
    for (const FocusSite& s : sites_) {
        if (s.id != siteId) {
            continue;
        }
        for (const FocusOption& o : s.options) {
            const QString k = s.id + QLatin1Char('/') + o.key;
            options_.insert(k, o.byDefault && o.available);
            if (!maxfiy_) {
                Settings::instance().setFocusOption(k, o.byDefault && o.available);
            }
        }
    }
    updateBootScript();
    emit changed();
}

void FocusController::resetAll()
{
    enabled_.clear();
    disabled_.clear();
    for (const FocusSite& s : sites_) {
        for (const FocusOption& o : s.options) {
            options_.insert(s.id + QLatin1Char('/') + o.key, o.byDefault && o.available);
        }
    }
    if (!maxfiy_) {
        Settings::instance().clearFocusOptions();
    }
    updateBootScript();
    emit changed();
}

QString FocusController::cssFor(const QString& siteId) const
{
    QString css;
    for (const FocusSite& s : sites_) {
        if (s.id != siteId) {
            continue;
        }
        for (const FocusOption& o : s.options) {
            if (!o.available || !option(s.id, o.key)) {
                continue;
            }
            // Har tanlovchi alohida qoida: bittasi noto'g'ri bo'lsa ham qolganlari ishlaydi.
            for (const QString& sel : o.selectors) {
                css += sel + QStringLiteral(" { display: none !important; }\n");
            }
        }
    }
    return css;
}

QString FocusController::mapJson() const
{
    QJsonObject map;
    for (const FocusSite& s : sites_) {
        const QString css = cssFor(s.id);
        if (css.isEmpty()) {
            continue;
        }
        for (const QString& d : s.domains) {
            const bool on = enabled_.contains(d) || (Settings::instance().focusDefaultOn() && !disabled_.contains(d));
            if (on) {
                map.insert(d, css);
            }
        }
    }
    return QString::fromUtf8(QJsonDocument(map).toJson(QJsonDocument::Compact));
}

QString FocusController::script(const QString& mode) const
{
    QString s = template_;
    s.replace(QLatin1String("__ROBIN_MAP__"), mapJson());
    s.replace(QLatin1String("__ROBIN_MODE__"), mode);
    return s;
}

void FocusController::updateBootScript()
{
    QWebEngineScriptCollection* col = profile_->scripts();
    const auto old = col->find(kScriptName);
    for (const QWebEngineScript& sc : old) {
        col->remove(sc);
    }
    QWebEngineScript sc;
    sc.setName(kScriptName);
    sc.setWorldId(QWebEngineScript::ApplicationWorld);
    sc.setInjectionPoint(QWebEngineScript::DocumentCreation);
    sc.setRunsOnSubFrames(false);
    sc.setSourceCode(script(QStringLiteral("boot")));
    col->insert(sc);
}

void FocusController::applyTo(QWebEnginePage* page) const
{
    if (!page) {
        return;
    }
    page->runJavaScript(script(QStringLiteral("live")), QWebEngineScript::ApplicationWorld);
}

void FocusController::countBlocks(QWebEnginePage* page, const QString& siteId,
                                  const std::function<void(const QHash<QString, int>&)>& done) const
{
    const FocusSite* site = nullptr;
    for (const FocusSite& s : sites_) {
        if (s.id == siteId) {
            site = &s;
        }
    }
    if (!page || !site) {
        done({});
        return;
    }
    QJsonObject map;
    for (const FocusOption& o : site->options) {
        if (o.available) {
            map.insert(o.key, QJsonArray::fromStringList(o.selectors));
        }
    }
    const QString js = QStringLiteral(R"((function () {
    var o = %1, r = {};
    for (var k in o) {
        var s = new Set();
        o[k].forEach(function (sel) {
            try { document.querySelectorAll(sel).forEach(function (e) { s.add(e); }); } catch (e) { }
        });
        var n = 0;
        s.forEach(function (e) {
            for (var p = e.parentElement; p; p = p.parentElement) { if (s.has(p)) { return; } }
            n++;
        });
        r[k] = n;
    }
    return JSON.stringify(r);
})())").arg(QString::fromUtf8(QJsonDocument(map).toJson(QJsonDocument::Compact)));
    page->runJavaScript(js, QWebEngineScript::ApplicationWorld, [done](const QVariant& v) {
        QHash<QString, int> out;
        const QJsonObject r = QJsonDocument::fromJson(v.toString().toUtf8()).object();
        for (auto it = r.begin(); it != r.end(); ++it) {
            out.insert(it.key(), it.value().toInt());
        }
        done(out);
    });
}

} // namespace robin
