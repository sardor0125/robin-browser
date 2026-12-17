#include "SiteStyleStore.h"

#include "SiteRules.h"
#include "Storage.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUrl>
#include <QVariant>

namespace robin {

namespace {

const QString kFormat = QStringLiteral("robin-site-style");
constexpr qsizetype kMaxFileBytes = 1024 * 1024;

QSqlDatabase conn()
{
    return QSqlDatabase::database(Storage::instance().connectionName(), false);
}

bool ready()
{
    Storage& s = Storage::instance();
    return (s.isOpen() || s.open()) && conn().isOpen();
}

std::string std8(const QString& s)
{
    return s.toUtf8().toStdString();
}

QString clean(const QString& s, std::size_t max)
{
    return QString::fromStdString(site::cleanText(std8(s), max));
}

QList<SiteRule> rulesFromJson(const QByteArray& json)
{
    QList<SiteRule> out;
    for (const QJsonValue& v : QJsonDocument::fromJson(json).array()) {
        QString err;
        SiteRule r = SiteRule::fromJson(v.toObject(), &err);
        if (err.isEmpty()) {
            out << r;   // bazadagi qoidalar ham har gal tekshiriladi
        }
    }
    return out;
}

QByteArray rulesToJson(const QList<SiteRule>& rules)
{
    QJsonArray a;
    for (const SiteRule& r : rules) {
        a.append(r.toJson());
    }
    return QJsonDocument(a).toJson(QJsonDocument::Compact);
}

} // namespace

// ------------------------------------------------------------------ qoida

bool SiteRule::operator==(const SiteRule& o) const
{
    return action == o.action && selector == o.selector && color == o.color && background == o.background
        && text == o.text && before == o.before;
}

QJsonObject SiteRule::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("action"), action);
    o.insert(QStringLiteral("selector"), selector);
    if (!color.isEmpty()) {
        o.insert(QStringLiteral("color"), color);
    }
    if (!background.isEmpty()) {
        o.insert(QStringLiteral("background"), background);
    }
    if (!text.isEmpty()) {
        o.insert(QStringLiteral("text"), text);
    }
    const auto a = site::parseAction(std8(action));
    if (a && site::isBlock(*a)) {
        o.insert(QStringLiteral("position"), before ? QStringLiteral("before") : QStringLiteral("after"));
    }
    if (!label.isEmpty()) {
        o.insert(QStringLiteral("label"), label);
    }
    return o;
}

QString SiteRule::validate() const
{
    const auto a = site::parseAction(std8(action));
    if (!a) {
        return QObject::tr("noma'lum amal «%1»").arg(action.left(30));
    }
    if (!site::validSelector(std8(selector))) {
        return QObject::tr("element yo'li ruxsat etilmagan ko'rinishda");
    }
    if (*a == site::Action::Color) {
        if (color.isEmpty() && background.isEmpty()) {
            return QObject::tr("rang ko'rsatilmagan");
        }
        if ((!color.isEmpty() && !site::validColor(std8(color)))
            || (!background.isEmpty() && !site::validColor(std8(background)))) {
            return QObject::tr("rang faqat #RRGGBB ko'rinishida bo'lishi kerak");
        }
    } else if (!color.isEmpty() || !background.isEmpty()) {
        return QObject::tr("rang faqat «rang» amalida bo'ladi");
    }
    if (*a == site::Action::Note || *a == site::Action::Heading) {
        if (text.isEmpty()) {
            return QObject::tr("blok matni bo'sh");
        }
    } else if (!text.isEmpty()) {
        return QObject::tr("matn faqat eslatma va sarlavhada bo'ladi");
    }
    if (text.size() > int(site::kMaxTextChars) * 2 || clean(text, site::kMaxTextChars) != text) {
        return QObject::tr("matn juda uzun yoki ruxsat etilmagan belgilar bor");
    }
    return {};
}

QString SiteRule::describe() const
{
    const QString what = label.isEmpty() ? QObject::tr("element") : QStringLiteral("«%1»").arg(label);
    if (action == QLatin1String("hide")) {
        return QObject::tr("Yashirish: %1").arg(what);
    }
    if (action == QLatin1String("color")) {
        QStringList parts;
        if (!color.isEmpty()) {
            parts << QObject::tr("matn %1").arg(color);
        }
        if (!background.isEmpty()) {
            parts << QObject::tr("fon %1").arg(background);
        }
        return QObject::tr("Rang (%1): %2").arg(parts.join(QStringLiteral(", ")), what);
    }
    if (action == QLatin1String("highlight")) {
        return QObject::tr("Ajratib ko'rsatish: %1").arg(what);
    }
    const QString where = before ? QObject::tr("%1 oldidan").arg(what) : QObject::tr("%1 ortidan").arg(what);
    if (action == QLatin1String("note")) {
        return QObject::tr("Eslatma «%1» — %2").arg(text.left(60), where);
    }
    if (action == QLatin1String("heading")) {
        return QObject::tr("Sarlavha «%1» — %2").arg(text.left(60), where);
    }
    return QObject::tr("Ajratgich chiziq — %1").arg(where);
}

SiteRule SiteRule::fromJson(const QJsonObject& o, QString* error)
{
    static const QSet<QString> allowed = {
        QStringLiteral("action"), QStringLiteral("selector"), QStringLiteral("color"), QStringLiteral("background"),
        QStringLiteral("text"),   QStringLiteral("position"), QStringLiteral("label"),
    };
    SiteRule r;
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (!allowed.contains(it.key())) {
            *error = QObject::tr("noma'lum maydon «%1»").arg(it.key().left(30));
            return r;
        }
        if (!it.value().isString()) {
            *error = QObject::tr("«%1» matn bo'lishi kerak").arg(it.key());
            return r;
        }
    }
    r.action = o.value(QStringLiteral("action")).toString();
    r.selector = o.value(QStringLiteral("selector")).toString();
    r.color = o.value(QStringLiteral("color")).toString().toLower();
    r.background = o.value(QStringLiteral("background")).toString().toLower();
    r.text = o.value(QStringLiteral("text")).toString();
    const QString pos = o.value(QStringLiteral("position")).toString();
    if (!pos.isEmpty() && pos != QLatin1String("before") && pos != QLatin1String("after")) {
        *error = QObject::tr("joylashuv faqat before yoki after bo'ladi");
        return r;
    }
    r.before = pos == QLatin1String("before");
    r.label = clean(o.value(QStringLiteral("label")).toString(), 80);
    *error = r.validate();
    return r;
}

int SiteImport::ruleCount() const
{
    int n = 0;
    for (const auto& s : sites) {
        n += int(s.second.size());
    }
    return n;
}

QString siteDomain(const QUrl& url)
{
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        return {};
    }
    const QString d = QString::fromStdString(site::domainKey(std8(url.host())));
    return site::validDomain(std8(d)) ? d : QString();
}

// ------------------------------------------------------------------ ombor

SiteStyleStore& SiteStyleStore::instance()
{
    static SiteStyleStore s;
    return s;
}

QList<SiteRule> SiteStyleStore::rules(const QString& domain) const
{
    if (domain.isEmpty() || !ready()) {
        return {};
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("SELECT rules FROM site_styles WHERE domain = ?"));
    q.addBindValue(domain);
    if (q.exec() && q.next()) {
        return rulesFromJson(q.value(0).toByteArray());
    }
    return {};
}

bool SiteStyleStore::writeRules(const QString& domain, const QList<SiteRule>& rules)
{
    if (failWrites_) {   // faqat sinovlar uchun
        lastError_ = QStringLiteral("test: yozish rad etildi");
        return false;
    }
    QSqlQuery q(conn());
    if (rules.isEmpty()) {
        q.prepare(QStringLiteral("DELETE FROM site_styles WHERE domain = ?"));
        q.addBindValue(domain);
    } else {
        q.prepare(QStringLiteral("INSERT OR REPLACE INTO site_styles(domain, rules, updated_at) VALUES(?,?,?)"));
        q.addBindValue(domain);
        q.addBindValue(QString::fromUtf8(rulesToJson(rules.mid(0, int(site::kMaxRulesPerSite)))));
        q.addBindValue(QDateTime::currentSecsSinceEpoch());
    }
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    return true;
}

bool SiteStyleStore::setRules(const QString& domain, const QList<SiteRule>& rules)
{
    lastError_.clear();
    if (domain.isEmpty()) {
        lastError_ = tr("Sayt nomi bo'sh.");
        return false;
    }
    if (!ready()) {
        lastError_ = tr("Baza ochilmagan: %1").arg(Storage::instance().lastError());
        return false;
    }
    if (!writeRules(domain, rules)) {
        return false;
    }
    emit changed();
    return true;
}

bool SiteStyleStore::clearDomain(const QString& domain)
{
    return setRules(domain, {});
}

QList<QPair<QString, int>> SiteStyleStore::summary() const
{
    QList<QPair<QString, int>> out;
    if (!ready()) {
        return out;
    }
    QSqlQuery q(conn());
    if (q.exec(QStringLiteral("SELECT domain, rules FROM site_styles ORDER BY domain"))) {
        while (q.next()) {
            out.append({q.value(0).toString(), int(rulesFromJson(q.value(1).toByteArray()).size())});
        }
    }
    return out;
}

int SiteStyleStore::siteCount() const
{
    if (!ready()) {
        return 0;
    }
    QSqlQuery q(conn());
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM site_styles")) && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

bool SiteStyleStore::clearAll()
{
    lastError_.clear();
    if (!ready()) {
        lastError_ = tr("Baza ochilmagan: %1").arg(Storage::instance().lastError());
        return false;
    }
    QSqlDatabase d = conn();
    if (!d.transaction()) {
        lastError_ = d.lastError().text();
        return false;
    }
    QSqlQuery q(d);
    bool ok = q.exec(QStringLiteral("DELETE FROM site_styles")) && q.exec(QStringLiteral("DELETE FROM site_templates"));
    if (!ok) {
        lastError_ = q.lastError().text();
    }
    if (!ok || !d.commit()) {
        if (ok) {
            lastError_ = d.lastError().text();
        }
        d.rollback();
        return false;
    }
    emit changed();
    return true;
}

QList<SiteTemplate> SiteStyleStore::templates() const
{
    QList<SiteTemplate> out;
    if (!ready()) {
        return out;
    }
    QSqlQuery q(conn());
    if (q.exec(QStringLiteral("SELECT id, kind, text FROM site_templates ORDER BY id"))) {
        while (q.next()) {
            out.append({q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString()});
        }
    }
    return out;
}

qint64 SiteStyleStore::addTemplate(const QString& kind, const QString& text)
{
    const QString t = clean(text, site::kMaxTextChars);
    if ((kind != QLatin1String("note") && kind != QLatin1String("heading")) || t.isEmpty() || !ready()) {
        return 0;
    }
    const QList<SiteTemplate> all = templates();
    for (const SiteTemplate& x : all) {
        if (x.kind == kind && x.text == t) {
            return x.id;
        }
    }
    if (all.size() >= int(site::kMaxTemplates)) {
        return 0;
    }
    if (failWrites_) {
        lastError_ = QStringLiteral("test: yozish rad etildi");
        return 0;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("INSERT INTO site_templates(kind, text, created_at) VALUES(?,?,?)"));
    q.addBindValue(kind);
    q.addBindValue(t);
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return 0;
    }
    const qint64 id = q.lastInsertId().toLongLong();
    if (!signalsBlocked()) {
        emit changed();
    }
    return id;
}

bool SiteStyleStore::removeTemplate(qint64 id)
{
    if (!ready()) {
        lastError_ = tr("Baza ochilmagan.");
        return false;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("DELETE FROM site_templates WHERE id = ?"));
    q.addBindValue(id);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    emit changed();
    return true;
}

QByteArray SiteStyleStore::exportPackage() const
{
    if (!ready()) {
        return {};   // ombor ochilmagan — bo'sh paket eski zaxira ustiga yozilmasin (H04)
    }
    QJsonObject root;
    root.insert(QStringLiteral("format"), kFormat);
    root.insert(QStringLiteral("version"), site::kFormatVersion);
    QJsonArray sites;
    for (const auto& s : summary()) {
        QJsonArray rules;
        for (const SiteRule& r : this->rules(s.first)) {
            rules.append(r.toJson());
        }
        if (!rules.isEmpty()) {
            sites.append(QJsonObject{{QStringLiteral("domain"), s.first}, {QStringLiteral("rules"), rules}});
        }
    }
    root.insert(QStringLiteral("sites"), sites);
    QJsonArray tpl;
    for (const SiteTemplate& t : templates()) {
        tpl.append(QJsonObject{{QStringLiteral("kind"), t.kind}, {QStringLiteral("text"), t.text}});
    }
    root.insert(QStringLiteral("templates"), tpl);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

SiteImport SiteStyleStore::parsePackage(const QByteArray& data)
{
    SiteImport imp;
    if (data.size() > kMaxFileBytes) {
        imp.fatal = QObject::tr("Fayl juda katta (1 MB dan oshmasligi kerak).");
        return imp;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        imp.fatal = QObject::tr("Fayl Robin moslash fayli emas (JSON o'qilmadi).");
        return imp;
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != kFormat) {
        imp.fatal = QObject::tr("Fayl Robin moslash fayli emas («format» maydoni mos emas).");
        return imp;
    }
    const QJsonValue ver = root.value(QStringLiteral("version"));
    if (!ver.isDouble()) {
        imp.fatal = QObject::tr("Faylda versiya ko'rsatilmagan.");
        return imp;
    }
    if (ver.toInt() != site::kFormatVersion) {
        imp.fatal = ver.toInt() > site::kFormatVersion
            ? QObject::tr("Fayl Robin'ning yangiroq versiyasida yaratilgan (versiya %1). Avval Robin'ni yangilang.").arg(ver.toInt())
            : QObject::tr("Fayl versiyasi noto'g'ri (%1).").arg(ver.toInt());
        return imp;
    }
    static const QSet<QString> rootKeys = {QStringLiteral("format"), QStringLiteral("version"), QStringLiteral("sites"),
                                           QStringLiteral("templates")};
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (!rootKeys.contains(it.key())) {
            imp.errors << QObject::tr("Noma'lum bo'lim «%1» e'tiborsiz qoldirildi.").arg(it.key().left(30));
        }
    }
    const QJsonValue sitesVal = root.value(QStringLiteral("sites"));
    const QJsonValue tplVal = root.value(QStringLiteral("templates"));
    if ((!sitesVal.isUndefined() && !sitesVal.isArray()) || (!tplVal.isUndefined() && !tplVal.isArray())) {
        imp.fatal = QObject::tr("Fayl tuzilishi noto'g'ri («sites» yoki «templates» ro'yxat emas).");
        return imp;
    }
    const QJsonArray sites = sitesVal.toArray();
    if (sites.size() > int(site::kMaxSites)) {
        imp.errors << QObject::tr("Saytlar juda ko'p: faqat birinchi %1 tasi olinadi.").arg(site::kMaxSites);
    }
    for (int i = 0; i < sites.size() && i < int(site::kMaxSites); ++i) {
        const QJsonObject so = sites.at(i).toObject();
        const QString domain = so.value(QStringLiteral("domain")).toString();
        if (!site::validDomain(std8(domain))) {
            imp.errors << QObject::tr("%1-sayt: domen noto'g'ri, butun sayt tashlandi.").arg(i + 1);
            continue;
        }
        bool badKey = false;
        for (auto it = so.begin(); it != so.end(); ++it) {
            if (it.key() != QLatin1String("domain") && it.key() != QLatin1String("rules")) {
                badKey = true;
            }
        }
        if (badKey) {
            imp.errors << QObject::tr("%1: noma'lum maydon, butun sayt tashlandi.").arg(domain);
            continue;
        }
        QList<SiteRule> ok;
        const QJsonArray rules = so.value(QStringLiteral("rules")).toArray();
        for (int k = 0; k < rules.size(); ++k) {
            if (ok.size() >= int(site::kMaxRulesPerSite)) {
                imp.errors << QObject::tr("%1: qoidalar ko'p, faqat %2 tasi olinadi.").arg(domain).arg(site::kMaxRulesPerSite);
                break;
            }
            QString err;
            if (!rules.at(k).isObject()) {
                err = QObject::tr("qoida obyekt emas");
            }
            const SiteRule r = err.isEmpty() ? SiteRule::fromJson(rules.at(k).toObject(), &err) : SiteRule();
            if (!err.isEmpty()) {
                imp.errors << QObject::tr("%1, %2-qoida: %3 — tashlandi.").arg(domain).arg(k + 1).arg(err);
                continue;
            }
            if (!ok.contains(r)) {
                ok << r;
            }
        }
        bool merged = false;
        for (auto& existing : imp.sites) {
            if (existing.first == domain) {
                for (const SiteRule& r : ok) {
                    if (!existing.second.contains(r) && existing.second.size() < int(site::kMaxRulesPerSite)) {
                        existing.second << r;
                    }
                }
                merged = true;
            }
        }
        if (!merged && !ok.isEmpty()) {
            imp.sites.append({domain, ok});
        }
    }
    const QJsonArray tpl = root.value(QStringLiteral("templates")).toArray();
    for (int i = 0; i < tpl.size(); ++i) {
        const QJsonObject to = tpl.at(i).toObject();
        const QString kind = to.value(QStringLiteral("kind")).toString();
        const QString text = to.value(QStringLiteral("text")).toString();
        if ((kind != QLatin1String("note") && kind != QLatin1String("heading")) || text.isEmpty()
            || clean(text, site::kMaxTextChars) != text || to.size() != 2) {
            imp.errors << QObject::tr("%1-shablon noto'g'ri — tashlandi.").arg(i + 1);
            continue;
        }
        if (imp.templates.size() < int(site::kMaxTemplates)) {
            imp.templates.append({0, kind, text});
        }
    }
    return imp;
}

SiteImportResult SiteStyleStore::applyImport(const SiteImport& imp)
{
    SiteImportResult res;
    lastError_.clear();
    if (!imp.usable()) {
        return res;
    }
    if (!ready()) {
        res.ok = false;
        res.error = tr("Baza ochilmagan: %1").arg(Storage::instance().lastError());
        return res;
    }
    // Hammasi bitta tranzaksiyada: biror yozuv xato bersa — hech narsa qo'shilmaydi va sonlar 0 qoladi.
    QSqlDatabase d = conn();
    if (!d.transaction()) {
        res.ok = false;
        res.error = d.lastError().text();
        return res;
    }
    SiteImportResult tmp;
    bool ok = true;
    {
        const QSignalBlocker block(this);
        for (const auto& s : imp.sites) {
            QList<SiteRule> cur = rules(s.first);
            bool any = false;
            for (const SiteRule& r : s.second) {
                if (cur.contains(r)) {
                    ++tmp.duplicate;
                } else if (cur.size() >= int(site::kMaxRulesPerSite)) {
                    ++tmp.rejected;
                } else {
                    cur << r;
                    ++tmp.added;
                    any = true;
                }
            }
            if (any && !writeRules(s.first, cur)) {
                ok = false;
                break;
            }
        }
        for (int i = 0; ok && i < imp.templates.size(); ++i) {
            const SiteTemplate& t = imp.templates.at(i);
            bool dup = false;
            for (const SiteTemplate& x : templates()) {
                dup = dup || (x.kind == t.kind && x.text == t.text);
            }
            if (dup) {
                ++tmp.duplicateTemplates;
                continue;
            }
            if (addTemplate(t.kind, t.text) == 0) {
                if (!lastError_.isEmpty()) {
                    ok = false;
                } else {
                    ++tmp.rejectedTemplates;   // shablonlar soni chegarasi
                }
            } else {
                ++tmp.addedTemplates;
            }
        }
    }
    if (!ok || !d.commit()) {
        res.ok = false;
        res.error = ok ? d.lastError().text() : lastError_;
        d.rollback();
        return res;
    }
    tmp.ok = true;
    emit changed();
    return tmp;
}

} // namespace robin
