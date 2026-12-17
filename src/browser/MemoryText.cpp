#include "MemoryText.h"

#include <QUrlQuery>

#include <algorithm>
#include <vector>

namespace robin::memtext {

namespace {

bool isApostrophe(QChar c)
{
    const char16_t u = c.unicode();
    return u == u'\'' || u == u'`' || u == 0x2018 || u == 0x2019 || u == 0x02BB || u == 0x02BC || u == 0x00B4;
}

// normalize() bilan bir xil o'zgartirish, lekin har bir chiqish belgisi asl matndagi qaysi joydan kelganini ham beradi.
QString normalizeMapped(const QString& text, std::vector<int>* map)
{
    QString out;
    out.reserve(text.size());
    const QString folded = text.toCaseFolded();
    // toCaseFolded uzunlikni o'zgartirishi mumkin (masalan ß) — bunday holatda xarita taxminiy bo'ladi.
    const bool same = folded.size() == text.size();
    bool lastSpace = true;
    for (int i = 0; i < folded.size(); ++i) {
        const QChar c = folded.at(i);
        if (isApostrophe(c)) {
            // So'z ichidagi tutuq belgisi (o‘, g‘, ma'lumot) — tashlab yuboriladi.
            continue;
        }
        if (c.isSpace()) {
            if (!lastSpace) {
                out += QLatin1Char(' ');
                if (map) {
                    map->push_back(same ? i : std::min<int>(i, text.size() - 1));
                }
            }
            lastSpace = true;
            continue;
        }
        out += c;
        if (map) {
            map->push_back(same ? i : std::min<int>(i, text.size() - 1));
        }
        lastSpace = false;
    }
    if (out.endsWith(QLatin1Char(' '))) {
        out.chop(1);
        if (map) {
            map->pop_back();
        }
    }
    return out;
}

const QStringList& suffixes()
{
    // Uzunidan qisqasiga. Faqat eng ko'p uchraydigan qo'shimchalar — maqsad mukammal o'zak emas,
    // balki «ranglari», «ranglar», «rangi» so'zlarining bir xil boshlanishini topish.
    static const QStringList s = {
        QStringLiteral("larimizning"), QStringLiteral("laringizning"), QStringLiteral("larimizda"),
        QStringLiteral("larining"),    QStringLiteral("larimiz"),      QStringLiteral("laringiz"),
        QStringLiteral("larning"),     QStringLiteral("laridan"),      QStringLiteral("larida"),
        QStringLiteral("lariga"),      QStringLiteral("larini"),       QStringLiteral("lardan"),
        QStringLiteral("larda"),       QStringLiteral("larga"),        QStringLiteral("larni"),
        QStringLiteral("imizning"),    QStringLiteral("ingizning"),    QStringLiteral("lari"),
        QStringLiteral("ning"),        QStringLiteral("imiz"),         QStringLiteral("ingiz"),
        QStringLiteral("dagi"),        QStringLiteral("dan"),          QStringLiteral("lar"),
        QStringLiteral("ini"),         QStringLiteral("ing"),          QStringLiteral("ies"),
        QStringLiteral("ed"),          QStringLiteral("da"),           QStringLiteral("ga"),
        QStringLiteral("ka"),          QStringLiteral("qa"),           QStringLiteral("ni"),
        QStringLiteral("si"),          QStringLiteral("im"),           QStringLiteral("es"),
        QStringLiteral("i"),           QStringLiteral("s"),
    };
    return s;
}

} // namespace

QString normalize(const QString& text)
{
    return normalizeMapped(text, nullptr);
}

QString stem(const QString& w)
{
    QString s = w;
    for (int round = 0; round < 3; ++round) {
        bool cut = false;
        for (const QString& suf : suffixes()) {
            if (s.size() - suf.size() >= 3 && s.endsWith(suf)) {
                s.chop(suf.size());
                cut = true;
                break;
            }
        }
        if (!cut) {
            break;
        }
    }
    return s;
}

QStringList queryStems(const QString& userQuery)
{
    QStringList out;
    const QString n = normalize(userQuery);
    QString cur;
    auto flush = [&] {
        if (cur.size() >= 2) {
            const QString st = stem(cur);
            if (!out.contains(st)) {
                out << st;
            }
        }
        cur.clear();
    };
    for (QChar c : n) {
        if (c.isLetterOrNumber()) {
            cur += c;
        } else {
            flush();
        }
    }
    flush();
    return out;
}

QString ftsQuery(const QString& userQuery, bool any)
{
    QStringList parts;
    for (const QString& st : queryStems(userQuery)) {
        QString q = st;
        q.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        parts << QLatin1Char('"') + q + QStringLiteral("\"*");
    }
    return parts.join(any ? QStringLiteral(" OR ") : QStringLiteral(" "));
}

Snippet snippet(const QString& text, const QString& userQuery, int radius)
{
    Snippet r;
    std::vector<int> map;
    const QString n = normalizeMapped(text, &map);
    int pos = -1;
    int nlen = 0;
    for (const QString& st : queryStems(userQuery)) {
        // So'z boshida turgan o'zak.
        int from = 0;
        while ((from = n.indexOf(st, from)) >= 0) {
            if (from == 0 || !n.at(from - 1).isLetterOrNumber()) {
                break;
            }
            ++from;
        }
        if (from >= 0 && (pos < 0 || from < pos)) {
            pos = from;
            nlen = st.size();
            while (pos + nlen < n.size() && n.at(pos + nlen).isLetterOrNumber()) {
                ++nlen;   // butun so'zni belgilaymiz
            }
        }
    }
    const QString clean = text.simplified();
    if (pos < 0 || map.empty()) {
        r.text = clean.size() > 2 * radius ? clean.left(2 * radius).trimmed() + QStringLiteral("…") : clean;
        return r;
    }
    const int origStart = map[size_t(pos)];
    const int origEnd = map[size_t(std::min<int>(pos + nlen - 1, int(map.size()) - 1))] + 1;
    int from = std::max(0, origStart - radius);
    int to = std::min<int>(text.size(), origEnd + radius);
    // So'z o'rtasidan kesmaslik.
    while (from > 0 && !text.at(from - 1).isSpace()) {
        --from;
    }
    while (to < text.size() && !text.at(to).isSpace()) {
        ++to;
    }
    QString head = text.mid(from, origStart - from);
    QString hit = text.mid(origStart, origEnd - origStart);
    QString tail = text.mid(origEnd, to - origEnd);
    head = head.simplified();
    if (!head.isEmpty() && origStart > from && text.at(origStart - 1).isSpace()) {
        head += QLatin1Char(' ');
    }
    const bool tailSpace = !tail.isEmpty() && tail.at(0).isSpace();
    tail = tail.simplified();
    if (tailSpace && !tail.isEmpty()) {
        tail.prepend(QLatin1Char(' '));
    }
    QString prefix = from > 0 ? QStringLiteral("…") : QString();
    QString suffix = to < text.size() ? QStringLiteral("…") : QString();
    r.text = prefix + head + hit + tail + suffix;
    r.start = int(prefix.size() + head.size());
    r.length = int(hit.size());
    return r;
}

QUrl cleanUrl(const QUrl& url)
{
    QUrl u = url.adjusted(QUrl::RemoveFragment | QUrl::RemoveUserInfo);
    if (!u.hasQuery()) {
        return u;
    }
    static const QStringList bad = {
        QStringLiteral("token"),  QStringLiteral("session"), QStringLiteral("sid"),    QStringLiteral("auth"),
        QStringLiteral("key"),    QStringLiteral("pass"),    QStringLiteral("secret"), QStringLiteral("sig"),
        QStringLiteral("code"),   QStringLiteral("otp"),     QStringLiteral("ticket"), QStringLiteral("jwt"),
        QStringLiteral("credential"),
    };
    QUrlQuery q(u);
    QUrlQuery out;
    for (const auto& [k, v] : q.queryItems(QUrl::FullyEncoded)) {
        const QString lk = k.toLower();
        bool drop = false;
        for (const QString& b : bad) {
            drop = drop || lk.contains(b);
        }
        if (!drop) {
            out.addQueryItem(k, v);
        }
    }
    if (out.isEmpty()) {
        u.setQuery(QString());   // null — so'rov qismi butunlay olib tashlanadi
    } else {
        u.setQuery(out.query(QUrl::FullyEncoded), QUrl::StrictMode);
    }
    return u;
}

bool samePage(const QUrl& loaded, const QString& target)
{
    const QUrl a = cleanUrl(loaded);
    const QUrl b(target);
    auto path = [](const QUrl& u) {
        QString p = u.path();
        while (p.endsWith(QLatin1Char('/'))) {
            p.chop(1);
        }
        return p;
    };
    return a.host().compare(b.host(), Qt::CaseInsensitive) == 0 && path(a) == path(b) && a.query() == b.query();
}

bool canReopen(const QUrl& url)
{
    const QString sx = url.scheme().toLower();
    return url.isValid() && (sx == QLatin1String("http") || sx == QLatin1String("https") || sx == QLatin1String("file"));
}

bool isSensitiveUrl(const QUrl& url)
{
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https") && scheme != QLatin1String("file")) {
        return true;
    }
    if (scheme == QLatin1String("file")) {
        return false;
    }
    const QString host = url.host().toLower();
    static const QStringList hostStarts = {
        QStringLiteral("mail."),  QStringLiteral("accounts."), QStringLiteral("account."), QStringLiteral("login."),
        QStringLiteral("auth."),  QStringLiteral("secure."),   QStringLiteral("pay."),     QStringLiteral("payment."),
        QStringLiteral("bank."),  QStringLiteral("id."),       QStringLiteral("sso."),     QStringLiteral("signin."),
        QStringLiteral("checkout."), QStringLiteral("wallet."),
    };
    for (const QString& h : hostStarts) {
        if (host.startsWith(h)) {
            return true;
        }
    }
    const QString path = url.path().toLower();
    static const QStringList pathWords = {
        QStringLiteral("login"),   QStringLiteral("signin"),   QStringLiteral("sign-in"), QStringLiteral("logout"),
        QStringLiteral("signup"),  QStringLiteral("register"), QStringLiteral("oauth"),   QStringLiteral("/auth"),
        QStringLiteral("/sso"),    QStringLiteral("password"), QStringLiteral("account"), QStringLiteral("checkout"),
        QStringLiteral("payment"), QStringLiteral("/pay"),     QStringLiteral("billing"), QStringLiteral("/cart"),
        QStringLiteral("wallet"),  QStringLiteral("/admin"),   QStringLiteral("settings"), QStringLiteral("profile"),
        QStringLiteral("/inbox"),  QStringLiteral("/messages"), QStringLiteral("/bank"),
    };
    for (const QString& w : pathWords) {
        if (path.contains(w)) {
            return true;
        }
    }
    return false;
}

QString siteKey(const QUrl& url)
{
    if (url.isLocalFile() || url.scheme() == QLatin1String("file")) {
        return QStringLiteral("file");
    }
    QString h = url.host().toLower();
    if (h.startsWith(QLatin1String("www."))) {
        h.remove(0, 4);
    }
    return h;
}

QStringList chunk(const QString& text, int maxLen)
{
    QStringList out;
    const QString t = text.simplified();
    if (t.isEmpty()) {
        return out;
    }
    if (t.size() <= maxLen) {
        out << t;
        return out;
    }
    int start = 0;
    while (start < t.size()) {
        int end = std::min<int>(t.size(), start + maxLen);
        if (end < t.size()) {
            // Oxirgi gap chegarasini qidiramiz (yarmidan keyin).
            int cut = -1;
            for (int i = end - 1; i > start + maxLen / 2; --i) {
                const QChar c = t.at(i);
                if ((c == QLatin1Char('.') || c == QLatin1Char('!') || c == QLatin1Char('?') || c == QLatin1Char(';'))
                    && i + 1 < t.size() && t.at(i + 1).isSpace()) {
                    cut = i + 1;
                    break;
                }
            }
            if (cut < 0) {
                const int sp = t.lastIndexOf(QLatin1Char(' '), end);
                cut = sp > start ? sp : end;
            }
            end = cut;
        }
        out << t.mid(start, end - start).trimmed();
        start = end;
        while (start < t.size() && t.at(start).isSpace()) {
            ++start;
        }
    }
    return out;
}

QList<qint64> prune(const QList<PageMeta>& pages, const QDateTime& now, int maxAgeDays, qint64 maxBytes)
{
    QList<qint64> out;
    QList<PageMeta> keep;
    for (const PageMeta& p : pages) {
        if (maxAgeDays > 0 && p.saved.isValid() && p.saved.daysTo(now) > maxAgeDays) {
            out << p.id;
        } else {
            keep << p;
        }
    }
    if (maxBytes > 0) {
        qint64 total = 0;
        for (const PageMeta& p : keep) {
            total += p.bytes;
        }
        std::sort(keep.begin(), keep.end(), [](const PageMeta& a, const PageMeta& b) { return a.saved < b.saved; });
        for (const PageMeta& p : keep) {
            if (total <= maxBytes) {
                break;
            }
            out << p.id;
            total -= p.bytes;
        }
    }
    return out;
}

QString formatSeconds(qint64 s)
{
    if (s < 0) {
        s = 0;
    }
    const qint64 h = s / 3600;
    const qint64 m = (s % 3600) / 60;
    const qint64 sec = s % 60;
    if (h > 0) {
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(sec, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2").arg(m).arg(sec, 2, 10, QLatin1Char('0'));
}

} // namespace robin::memtext
