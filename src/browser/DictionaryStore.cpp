#include "DictionaryStore.h"
#include "DictScript.h"

#include "DictRules.h"
#include "SiteRules.h"
#include "Storage.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUrl>
#include <QVariant>

#include <algorithm>

namespace robin {

namespace {

const QStringList kHeader = {QStringLiteral("soz"),   QStringLiteral("izoh"),    QStringLiteral("daraja"),
                             QStringLiteral("kontekst"), QStringLiteral("til"), QStringLiteral("manba"),
                             QStringLiteral("qoshilgan")};
// 8-ustun sarlavhasi: «'» himoyasi qaytariluvchi (H03). Bu belgisiz fayl — eski 1-format.
const QString kFormat2 = QStringLiteral("robin-format-2");

QSqlDatabase conn()
{
    return QSqlDatabase::database(Storage::instance().connectionName(), false);
}

// SQLite'ga bo'sh QString NULL bo'lib boradi — ustunlar NOT NULL, shuning uchun doim "".
QString nn(const QString& s)
{
    return s.isNull() ? QStringLiteral("") : s;
}

bool ready()
{
    Storage& s = Storage::instance();
    return (s.isOpen() || s.open()) && conn().isOpen();
}

std::string std8(const QString& s)
{
    return s.toStdString();
}

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

QString clip(const QString& text, std::size_t maxChars)
{
    return qs(site::cleanText(std8(text), maxChars));
}

DictEntry fromQuery(const QSqlQuery& q)
{
    DictEntry e;
    e.id = q.value(0).toLongLong();
    e.word = q.value(1).toString();
    e.note = q.value(2).toString();
    e.context = q.value(3).toString();
    e.lang = q.value(4).toString();
    e.level = std::clamp(q.value(5).toInt(), 0, 2);
    e.source = q.value(6).toString();
    e.added = QDateTime::fromSecsSinceEpoch(q.value(7).toLongLong());
    e.updated = QDateTime::fromSecsSinceEpoch(q.value(8).toLongLong());
    return e;
}

const char* kColumns = "id, word, note, context, lang, level, source, added_at, updated_at";

// Matnni so'zlarga ajratish: harf, raqam, belgi (diakritika), apostrof va chiziqcha so'z ichida.
QStringList tokens(const QString& text)
{
    QStringList out;
    QString cur;
    auto flush = [&] {
        while (!cur.isEmpty() && (cur.front() == QLatin1Char('\'') || cur.front() == QLatin1Char('-'))) {
            cur.remove(0, 1);
        }
        while (!cur.isEmpty() && (cur.back() == QLatin1Char('\'') || cur.back() == QLatin1Char('-'))) {
            cur.chop(1);
        }
        if (!cur.isEmpty()) {
            out << cur;
        }
        cur.clear();
    };
    for (const QChar c : text) {
        if (c.isLetterOrNumber() || c.isMark() || c == QLatin1Char('\'') || c == QLatin1Char('-')
            || c == QLatin1Char('+') || c == QLatin1Char('#')) {
            cur += c;
        } else {
            flush();
        }
    }
    flush();
    return out;
}

} // namespace

DictionaryStore& DictionaryStore::instance()
{
    static DictionaryStore s;
    return s;
}

QString DictionaryStore::wordKey(const QString& word)
{
    QString k = qs(dict::normalizeApostrophes(std8(word))).toCaseFolded().simplified();
    return tokens(k).join(QLatin1Char(' '));
}

QString DictionaryStore::cleanWord(const QString& text)
{
    return qs(dict::cleanWord(std8(text)));
}

QString DictionaryStore::wordProblem(const QString& cleaned)
{
    const std::string p = dict::wordProblem(std8(cleaned));
    if (!p.empty()) {
        return qs(p);
    }
    return wordKey(cleaned).isEmpty() ? tr("Belgilangan matnda so'z yo'q.") : QString();
}

QString DictionaryStore::sourceOf(const QUrl& url)
{
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        return {};
    }
    return url.adjusted(QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::RemoveUserInfo).toString();
}

QString DictionaryStore::levelName(int level)
{
    switch (level) {
    case 1: return tr("O'rganyapman");
    case 2: return tr("Bilaman");
    default: return tr("Yangi");
    }
}

std::optional<DictEntry> DictionaryStore::find(const QString& word) const
{
    const QString key = wordKey(cleanWord(word));
    if (key.isEmpty() || !ready()) {
        return std::nullopt;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("SELECT %1 FROM dictionary WHERE word_key = ?").arg(QLatin1String(kColumns)));
    q.addBindValue(key);
    if (q.exec() && q.next()) {
        return fromQuery(q);
    }
    return std::nullopt;
}

std::optional<DictEntry> DictionaryStore::entry(qint64 id) const
{
    if (!ready()) {
        return std::nullopt;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("SELECT %1 FROM dictionary WHERE id = ?").arg(QLatin1String(kColumns)));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        return fromQuery(q);
    }
    return std::nullopt;
}

qint64 DictionaryStore::save(const DictEntry& in, QString* error)
{
    auto fail = [error](const QString& why) {
        if (error) {
            *error = why;
        }
        return qint64(0);
    };
    const QString word = cleanWord(in.word);
    const QString problem = wordProblem(word);
    if (!problem.isEmpty()) {
        return fail(problem);
    }
    if (!ready()) {
        return fail(tr("Lug'at bazasini ochib bo'lmadi."));
    }
    const QString key = wordKey(word);
    const QString note = nn(qs(dict::cleanNote(std8(in.note))));
    const QString context = nn(clip(in.context, dict::kMaxContextChars));
    const QString lang = nn(qs(dict::cleanLang(std8(in.lang))));
    const int level = std::clamp(in.level, 0, 2);
    const QString source = nn(in.source.isEmpty() ? QString() : sourceOf(QUrl(in.source)));
    const qint64 now = QDateTime::currentSecsSinceEpoch();

    // Shu kalitli boshqa yozuv bormi? (tahrirda so'z o'zgartirilgan bo'lishi mumkin)
    QSqlQuery f(conn());
    f.prepare(QStringLiteral("SELECT id FROM dictionary WHERE word_key = ?"));
    f.addBindValue(key);
    qint64 existing = 0;
    if (f.exec() && f.next()) {
        existing = f.value(0).toLongLong();
    }
    if (in.id != 0 && existing != 0 && existing != in.id) {
        return fail(tr("«%1» lug'atda alohida yozuv sifatida bor.").arg(word));
    }
    const qint64 id = in.id != 0 ? in.id : existing;
    QSqlQuery q(conn());
    if (id != 0) {
        q.prepare(QStringLiteral("UPDATE dictionary SET word = ?, word_key = ?, note = ?, context = ?, lang = ?,"
                                 " level = ?, source = CASE WHEN ? = '' THEN source ELSE ? END, updated_at = ?"
                                 " WHERE id = ?"));
        q.addBindValue(word);
        q.addBindValue(key);
        q.addBindValue(note);
        q.addBindValue(context);
        q.addBindValue(lang);
        q.addBindValue(level);
        q.addBindValue(source);
        q.addBindValue(source);
        q.addBindValue(now);
        q.addBindValue(id);
        if (!q.exec() || q.numRowsAffected() != 1) {
            return fail(tr("Saqlab bo'lmadi: %1").arg(q.lastError().text()));
        }
        emit changed();
        return id;
    }
    if (count() >= int(dict::kMaxEntries)) {
        return fail(tr("Lug'at to'ldi (%1 ta so'z). Keraksizlarini o'chiring.").arg(dict::kMaxEntries));
    }
    q.prepare(QStringLiteral("INSERT INTO dictionary (word, word_key, note, context, lang, level, source, added_at,"
                             " updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    q.addBindValue(word);
    q.addBindValue(key);
    q.addBindValue(note);
    q.addBindValue(context);
    q.addBindValue(lang);
    q.addBindValue(level);
    q.addBindValue(source);
    q.addBindValue(in.added.isValid() ? in.added.toSecsSinceEpoch() : now);
    q.addBindValue(now);
    if (!q.exec()) {
        return fail(tr("Saqlab bo'lmadi: %1").arg(q.lastError().text()));
    }
    emit changed();
    return q.lastInsertId().toLongLong();
}

bool DictionaryStore::setLevel(qint64 id, int level)
{
    if (!ready()) {
        return false;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("UPDATE dictionary SET level = ?, updated_at = ? WHERE id = ?"));
    q.addBindValue(std::clamp(level, 0, 2));
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    q.addBindValue(id);
    const bool ok = q.exec() && q.numRowsAffected() == 1;
    if (ok) {
        emit changed();
    }
    return ok;
}

bool DictionaryStore::remove(qint64 id)
{
    if (!ready()) {
        return false;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("DELETE FROM dictionary WHERE id = ?"));
    q.addBindValue(id);
    const bool ok = q.exec() && q.numRowsAffected() == 1;
    if (ok) {
        emit changed();
    }
    return ok;
}

void DictionaryStore::clearAll()
{
    if (!ready()) {
        return;
    }
    QSqlQuery q(conn());
    q.exec(QStringLiteral("DELETE FROM dictionary"));
    emit changed();
}

QList<DictEntry> DictionaryStore::reviewQueue(int limit) const
{
    QList<DictEntry> out;
    if (!ready()) {
        return out;
    }
    QSqlQuery q(conn());
    q.prepare(QStringLiteral("SELECT %1 FROM dictionary WHERE level < 2 ORDER BY updated_at ASC, id ASC LIMIT ?")
                  .arg(QLatin1String(kColumns)));
    q.addBindValue(limit);
    if (q.exec()) {
        while (q.next()) {
            out << fromQuery(q);
        }
    }
    return out;
}

QList<DictEntry> DictionaryStore::list(const QString& filter, int level, int limit) const
{
    QList<DictEntry> out;
    if (!ready()) {
        return out;
    }
    QString sql = QStringLiteral("SELECT %1 FROM dictionary WHERE 1=1").arg(QLatin1String(kColumns));
    const QString f = filter.simplified();
    if (!f.isEmpty()) {
        sql += QStringLiteral(" AND (word_key LIKE ? ESCAPE '\\' OR note LIKE ? ESCAPE '\\' OR context LIKE ? ESCAPE '\\')");
    }
    if (level >= 0) {
        sql += QStringLiteral(" AND level = ?");
    }
    sql += QStringLiteral(" ORDER BY updated_at DESC, id DESC LIMIT ?");
    QSqlQuery q(conn());
    q.prepare(sql);
    if (!f.isEmpty()) {
        auto likeOf = [](QString v) {
            v.replace(QLatin1String("\\"), QLatin1String("\\\\"))
                .replace(QLatin1String("%"), QLatin1String("\\%"))
                .replace(QLatin1String("_"), QLatin1String("\\_"));
            return QStringLiteral("%") + v + QStringLiteral("%");
        };
        const QString key = wordKey(f);
        q.addBindValue(likeOf(key.isEmpty() ? f : key));
        q.addBindValue(likeOf(f));
        q.addBindValue(likeOf(f));
    }
    if (level >= 0) {
        q.addBindValue(level);
    }
    q.addBindValue(limit);
    if (q.exec()) {
        while (q.next()) {
            out << fromQuery(q);
        }
    }
    return out;
}

int DictionaryStore::count(int level) const
{
    if (!ready()) {
        return 0;
    }
    QSqlQuery q(conn());
    if (level >= 0) {
        q.prepare(QStringLiteral("SELECT COUNT(*) FROM dictionary WHERE level = ?"));
        q.addBindValue(level);
    } else {
        q.prepare(QStringLiteral("SELECT COUNT(*) FROM dictionary"));
    }
    return q.exec() && q.next() ? q.value(0).toInt() : 0;
}

QList<DictMatch> DictionaryStore::matchText(const QString& text, int limit) const
{
    QList<DictMatch> out;
    if (text.isEmpty() || !ready()) {
        return out;
    }
    // H01: matn chaqiruvchi chegarasigacha (dictscript::kPageTextLimit) to'liq olinadi.
    const QStringList toks = tokens(qs(dict::normalizeApostrophes(std8(text.left(dictscript::kPageTextLimit)))).toCaseFolded());
    QHash<QString, int> single;
    for (const QString& t : toks) {
        ++single[t];
    }
    if (single.isEmpty()) {
        return out;
    }

    // 1) Bitta so'zlar — butun lug'atni o'qimay, sahifadagi so'zlar bo'yicha indeksdan (word_key UNIQUE) topiladi.
    const QStringList keys = single.keys();
    constexpr int kBatch = 400;
    for (int i = 0; i < keys.size(); i += kBatch) {
        const QStringList part = keys.mid(i, kBatch);
        QString marks = QStringLiteral("?");
        for (int k = 1; k < part.size(); ++k) {
            marks += QStringLiteral(",?");
        }
        QSqlQuery q(conn());
        q.prepare(QStringLiteral("SELECT %1, word_key FROM dictionary WHERE word_key IN (%2)")
                      .arg(QLatin1String(kColumns), marks));
        for (const QString& k : part) {
            q.addBindValue(k);
        }
        if (!q.exec()) {
            return {};
        }
        while (q.next()) {
            const int n = single.value(q.value(9).toString());
            if (n > 0) {
                out << DictMatch{fromQuery(q), n};
            }
        }
    }

    // 2) Iboralar — faqat barcha so'zlari sahifada uchragan iboralar uchun matndan sanaladi.
    QSqlQuery q(conn());
    if (!q.exec(QStringLiteral("SELECT %1, word_key FROM dictionary WHERE word_key LIKE '% %'")
                    .arg(QLatin1String(kColumns)))) {
        return out;
    }
    QString joined;   // « so'z so'z so'z »
    bool joinedReady = false;
    while (q.next()) {
        const QString key = q.value(9).toString();
        bool possible = true;
        for (const QString& part : key.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            if (!single.contains(part)) {
                possible = false;
                break;
            }
        }
        if (!possible) {
            continue;
        }
        if (!joinedReady) {
            joined = QLatin1Char(' ') + toks.join(QLatin1Char(' ')) + QLatin1Char(' ');
            joinedReady = true;
        }
        const QString needle = QLatin1Char(' ') + key + QLatin1Char(' ');
        int n = 0;
        for (qsizetype from = joined.indexOf(needle); from >= 0; from = joined.indexOf(needle, from + needle.size() - 1)) {
            ++n;
        }
        if (n > 0) {
            out << DictMatch{fromQuery(q), n};
        }
    }
    std::sort(out.begin(), out.end(), [](const DictMatch& a, const DictMatch& b) {
        if (a.count != b.count) {
            return a.count > b.count;
        }
        return a.entry.word.localeAwareCompare(b.entry.word) < 0;
    });
    if (out.size() > limit) {
        out.resize(limit);
    }
    return out;
}

QByteArray DictionaryStore::exportCsv(QString* error) const
{
    if (!ready()) {
        if (error) {
            *error = tr("Lug'at bazasi ochilmagan.");
        }
        return {};
    }
    std::string csv = "\xEF\xBB\xBF";
    std::vector<std::string> head;
    for (const QString& h : kHeader) {
        head.push_back(std8(h));
    }
    head.push_back(std8(kFormat2));
    csv += dict::csvLine(head);
    QSqlQuery q(conn());
    if (!q.exec(QStringLiteral("SELECT %1 FROM dictionary ORDER BY added_at, id").arg(QLatin1String(kColumns)))) {
        if (error) {
            *error = tr("Lug'atni o'qib bo'lmadi: %1").arg(q.lastError().text());
        }
        return {};
    }
    while (q.next()) {
        const DictEntry e = fromQuery(q);
        csv += dict::csvLine({std8(e.word), std8(e.note), dict::levelKey(dict::Level(e.level)), std8(e.context),
                              std8(e.lang), std8(e.source), std8(e.added.toUTC().toString(Qt::ISODate))});
    }
    return QByteArray::fromStdString(csv);
}

DictImport DictionaryStore::parseCsv(const QByteArray& data) const
{
    DictImport imp;
    if (data.size() > qsizetype(dict::kMaxImportBytes)) {
        imp.fatal = tr("Fayl juda katta (2 MB dan oshmasin).");
        return imp;
    }
    const auto rows = dict::parseCsv(data.toStdString());
    if (!rows) {
        imp.fatal = tr("Fayl CSV ko'rinishida emas (qo'shtirnoq yopilmagan).");
        return imp;
    }
    if (rows->empty()) {
        imp.fatal = tr("Fayl bo'sh.");
        return imp;
    }
    QStringList head;
    for (const std::string& h : rows->front()) {
        head << qs(h).trimmed().toLower();
    }
    if (head.size() < 3 || head.mid(0, 3) != kHeader.mid(0, 3)) {
        imp.fatal = tr("Bu Robin lug'ati fayli emas: birinchi qatorda «soz, izoh, daraja, …» sarlavhalari bo'lishi kerak.");
        return imp;
    }
    if (rows->size() - 1 > dict::kMaxImportRows) {
        imp.fatal = tr("Faylda %1 dan ortiq qator bor.").arg(dict::kMaxImportRows);
        return imp;
    }
    const bool format2 = head.size() >= 8 && head.at(7) == kFormat2;
    QSet<QString> seen;
    for (std::size_t r = 1; r < rows->size(); ++r) {
        const auto& row = (*rows)[r];
        auto cell = [&](int i) { return i < int(row.size()) ? qs(dict::uncsvField(row[std::size_t(i)], format2)) : QString(); };
        const int line = int(r) + 1;
        DictEntry e;
        e.word = cleanWord(cell(0));
        if (e.word.isEmpty()) {
            imp.errors << tr("%1-qator: so'z ustuni bo'sh.").arg(line);
            continue;
        }
        const QString problem = wordProblem(e.word);
        if (!problem.isEmpty()) {
            imp.errors << tr("%1-qator: %2").arg(line).arg(problem);
            continue;
        }
        const QString levelText = cell(2).trimmed();
        const auto lvl = dict::parseLevel(std8(levelText));
        if (!levelText.isEmpty() && !lvl) {
            imp.errors << tr("%1-qator («%2»): daraja noma'lum — «%3».").arg(line).arg(e.word, levelText.left(30));
            continue;
        }
        e.level = lvl ? int(*lvl) : 0;
        e.note = cell(1);
        e.context = cell(3);
        e.lang = qs(dict::cleanLang(std8(cell(4).trimmed())));
        const QString src = cell(5).trimmed();
        if (!src.isEmpty()) {
            e.source = sourceOf(QUrl(src, QUrl::StrictMode));
            if (e.source.isEmpty()) {
                imp.errors << tr("%1-qator («%2»): manba manzili noto'g'ri — manbasiz qo'shiladi.").arg(line).arg(e.word);
            }
        }
        const QDateTime added = QDateTime::fromString(cell(6).trimmed(), Qt::ISODate);
        e.added = added.isValid() && added <= QDateTime::currentDateTimeUtc().addDays(1) ? added : QDateTime();
        const QString key = wordKey(e.word);
        if (seen.contains(key)) {
            imp.errors << tr("%1-qator («%2»): faylda takror.").arg(line).arg(e.word);
            continue;
        }
        seen.insert(key);
        if (find(e.word)) {
            ++imp.existing;
            continue;
        }
        imp.entries << e;
    }
    return imp;
}

int DictionaryStore::applyImport(const DictImport& imp)
{
    if (!imp.usable() || !ready()) {
        return imp.usable() ? -1 : 0;
    }
    int added = 0;
    bool committed = false;
    {
        const QSignalBlocker block(this);   // har so'z uchun emas, oxirida bitta changed()
        QSqlDatabase d = conn();
        if (!d.transaction()) {
            return -1;
        }
        for (const DictEntry& e : imp.entries) {
            if (find(e.word)) {
                continue;
            }
            DictEntry c = e;
            c.id = 0;
            if (save(c) != 0) {
                ++added;
            }
        }
        committed = d.commit();
        if (!committed) {
            d.rollback();
        }
    }
    if (!committed) {
        return -1;   // hisobot bazadagi holatga mos bo'lsin: hech narsa qo'shilmadi
    }
    if (added > 0) {
        emit changed();
    }
    return added;
}

} // namespace robin
