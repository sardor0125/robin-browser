#include "SiteStyleController.h"

#include "SiteScript.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

namespace robin {

namespace {
const QString kScriptName = QStringLiteral("robin-site-style-boot");
}

SiteStyleController::SiteStyleController(QWebEngineProfile* profile, QObject* parent)
    : QObject(parent), profile_(profile)
{
    updateBootScript();
    connect(&SiteStyleStore::instance(), &SiteStyleStore::changed, this, &SiteStyleController::updateBootScript);
}

QString SiteStyleController::rulesJson(const QList<SiteRule>& rules)
{
    QJsonArray a;
    for (const SiteRule& r : rules) {
        a.append(r.toJson());
    }
    return QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact));
}

void SiteStyleController::updateBootScript()
{
    QJsonObject map;
    SiteStyleStore& st = SiteStyleStore::instance();
    for (const auto& s : st.summary()) {
        const QList<SiteRule> rules = st.rules(s.first);
        QJsonArray a;
        for (const SiteRule& r : rules) {
            a.append(r.toJson());
        }
        if (!a.isEmpty()) {
            map.insert(s.first, a);
        }
    }
    QWebEngineScriptCollection* col = profile_->scripts();
    for (const QWebEngineScript& sc : col->find(kScriptName)) {
        col->remove(sc);
    }
    QWebEngineScript sc;
    sc.setName(kScriptName);
    sc.setWorldId(QWebEngineScript::ApplicationWorld);
    sc.setInjectionPoint(QWebEngineScript::DocumentCreation);
    sc.setRunsOnSubFrames(false);
    sc.setSourceCode(sitescript::boot(QString::fromUtf8(QJsonDocument(map).toJson(QJsonDocument::Compact))));
    col->insert(sc);
}

void SiteStyleController::applyRules(QWebEnginePage* page, const QList<SiteRule>& rules,
                                     const std::function<void(const QString&)>& done)
{
    if (!page) {
        return;
    }
    page->runJavaScript(sitescript::apply(rulesJson(rules)), QWebEngineScript::ApplicationWorld,
                        [done](const QVariant& v) {
                            if (done) {
                                done(v.toString());
                            }
                        });
}

} // namespace robin
