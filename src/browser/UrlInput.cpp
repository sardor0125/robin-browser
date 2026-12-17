#include "UrlInput.h"

#include <QHostAddress>
#include <QRegularExpression>

namespace robin {

namespace {

// Ko'p uchraydigan yuqori darajali domenlar — "so'z.so'z" qidiruvmi yoki manzilmi
// degan savolni hal qilish uchun. Ro'yxatda bo'lmasa ham, matnda "/" bo'lsa manzil deb olinadi.
bool knownTld(const QString& tld)
{
    static const QStringList ro = {
        QStringLiteral("com"), QStringLiteral("org"), QStringLiteral("net"), QStringLiteral("uz"),
        QStringLiteral("ru"), QStringLiteral("io"), QStringLiteral("dev"), QStringLiteral("app"),
        QStringLiteral("edu"), QStringLiteral("gov"), QStringLiteral("info"), QStringLiteral("me"),
        QStringLiteral("co"), QStringLiteral("ai"), QStringLiteral("tv"), QStringLiteral("biz"),
        QStringLiteral("xyz"), QStringLiteral("site"), QStringLiteral("online"), QStringLiteral("tech"),
        QStringLiteral("de"), QStringLiteral("uk"), QStringLiteral("us"), QStringLiteral("kz"),
        QStringLiteral("tj"), QStringLiteral("kg"), QStringLiteral("tr"), QStringLiteral("fr"),
        QStringLiteral("jp"), QStringLiteral("cn"), QStringLiteral("in"), QStringLiteral("eu"),
        QStringLiteral("cloud"), QStringLiteral("page"), QStringLiteral("blog"), QStringLiteral("news"),
        QStringLiteral("shop"), QStringLiteral("store"), QStringLiteral("wiki"), QStringLiteral("local"),
        QStringLiteral("lan"), QStringLiteral("internal"), QStringLiteral("home"), QStringLiteral("test"),
        QStringLiteral("localhost"), QStringLiteral("ly"), QStringLiteral("gg"), QStringLiteral("so"),
        QStringLiteral("to"), QStringLiteral("fm"), QStringLiteral("am"), QStringLiteral("it"),
        QStringLiteral("es"), QStringLiteral("pl"), QStringLiteral("nl"), QStringLiteral("ua"),
        QStringLiteral("by"), QStringLiteral("az"), QStringLiteral("ge"), QStringLiteral("ca")};
    return ro.contains(tld.toLower());
}

} // namespace

bool UrlInput::isAllowedScheme(const QString& scheme)
{
    const QString s = scheme.toLower();
    return s == QLatin1String("http") || s == QLatin1String("https") || s == QLatin1String("file")
        || s == QLatin1String("about") || s == QLatin1String("view-source");
}

bool UrlInput::isDiagnosticPage(const QUrl& url)
{
    // Brauzerning o'z tekshiruv sahifalari (faqat o'qish uchun): video karta, versiya, jarayonlar.
    if (url.scheme().compare(QLatin1String("chrome"), Qt::CaseInsensitive) != 0) {
        return false;
    }
    static const QStringList ruxsat = {QStringLiteral("gpu"), QStringLiteral("version"),
                                       QStringLiteral("process-internals"), QStringLiteral("sandbox"),
                                       QStringLiteral("media-internals"), QStringLiteral("webrtc-internals"),
                                       QStringLiteral("accessibility"), QStringLiteral("qt")};
    return ruxsat.contains(url.host().toLower());
}

bool UrlInput::isPrivateHost(const QString& hostIn)
{
    QString host = hostIn.toLower();
    if (host.startsWith(QLatin1Char('[')) && host.endsWith(QLatin1Char(']'))) {
        host = host.mid(1, host.size() - 2);
    }
    if (host == QLatin1String("localhost") || host.endsWith(QLatin1String(".localhost"))) {
        return true;
    }
    QHostAddress addr;
    if (addr.setAddress(host)) {
        if (addr.isLoopback() || addr.isLinkLocal() || addr.isSiteLocal() || addr.isUniqueLocalUnicast()) {
            return true;
        }
        if (addr.protocol() == QAbstractSocket::IPv4Protocol) {
            const quint32 v = addr.toIPv4Address();
            const quint32 a = v >> 24;
            const quint32 b = (v >> 16) & 0xFF;
            return a == 10 || a == 127 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168)
                || (a == 169 && b == 254);
        }
        return false;
    }
    return host.endsWith(QLatin1String(".local")) || host.endsWith(QLatin1String(".lan"))
        || host.endsWith(QLatin1String(".internal")) || host.endsWith(QLatin1String(".home.arpa"))
        || host.endsWith(QLatin1String(".corp"));
}

bool UrlInput::looksLikeAddress(const QString& textIn)
{
    const QString text = textIn.trimmed();
    if (text.isEmpty() || text.contains(QRegularExpression(QStringLiteral("\\s")))) {
        return false;
    }
    // Sxema bilan
    static const QRegularExpression sxema(QStringLiteral("^([a-zA-Z][a-zA-Z0-9+.-]*):"));
    const auto m = sxema.match(text);
    if (m.hasMatch() && isAllowedScheme(m.captured(1)) && m.captured(1).toLower() != QLatin1String("localhost")) {
        return true;
    }
    // host[:port][/yo'l]
    static const QRegularExpression hostRe(
        QStringLiteral("^(\\[[0-9a-fA-F:]+\\]|[^/:?#]+)(?::(\\d{1,5}))?([/?#].*)?$"));
    const auto h = hostRe.match(text);
    if (!h.hasMatch()) {
        return false;
    }
    const QString host = h.captured(1);
    const bool port = !h.captured(2).isEmpty();
    const bool yol = !h.captured(3).isEmpty();

    QHostAddress addr;
    if (addr.setAddress(host.startsWith(QLatin1Char('[')) ? host.mid(1, host.size() - 2) : host)) {
        // Faqat to'liq IPv4 (4 qism) yoki IPv6 — "3" kabi raqamni manzil demaymiz.
        return addr.protocol() == QAbstractSocket::IPv6Protocol || host.count(QLatin1Char('.')) == 3;
    }
    if (host.compare(QLatin1String("localhost"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    if (!host.contains(QLatin1Char('.'))) {
        // Bitta so'z + port — ichki server (masalan "nas:5000").
        return port;
    }
    if (host.startsWith(QLatin1Char('.')) || host.endsWith(QLatin1Char('.')) || host.contains(QLatin1String(".."))) {
        return false;
    }
    static const QRegularExpression belgi(QStringLiteral("^[\\p{L}\\p{N}._-]+$"));
    if (!belgi.match(host).hasMatch()) {
        return false;
    }
    const QString tld = host.section(QLatin1Char('.'), -1);
    if (tld.size() < 2) {
        return false;
    }
    return knownTld(tld) || port || yol || tld.startsWith(QLatin1String("xn--"));
}

QUrl UrlInput::addressAlternative(const QString& textIn)
{
    const QString text = textIn.trimmed();
    if (text.isEmpty() || looksLikeAddress(text)) {
        return {};
    }
    // Faqat harfli zona (3.14 kabi son emas), kamida ikki qism, bo'shliq va sxemasiz.
    static const QRegularExpression re(
        QStringLiteral("^(?:[\\p{L}\\p{N}](?:[\\p{L}\\p{N}-]*[\\p{L}\\p{N}])?\\.)+(\\p{L}{2,63})$"));
    const auto m = re.match(text);
    if (!m.hasMatch()) {
        return {};
    }
    const QUrl url(QStringLiteral("https://") + text, QUrl::StrictMode);
    return url.isValid() && !url.host().isEmpty() ? url : QUrl();
}

UrlInputResult UrlInput::resolve(const QString& textIn, const QString& searchTemplate)
{
    UrlInputResult r;
    const QString text = textIn.trimmed();
    if (text.isEmpty()) {
        return r;
    }
    // chrome://gpu kabi tekshiruv sahifalari — qidiruvga yuborilmaydi.
    if (text.startsWith(QLatin1String("chrome://"), Qt::CaseInsensitive) && !text.contains(QLatin1Char(' '))) {
        const QUrl diag(text, QUrl::TolerantMode);
        if (diag.isValid() && isDiagnosticPage(diag)) {
            r.kind = UrlInputResult::Kind::Manzil;
            r.url = diag;
            return r;
        }
    }
    if (looksLikeAddress(text)) {
        static const QRegularExpression sxema(QStringLiteral("^([a-zA-Z][a-zA-Z0-9+.-]*):"));
        const auto m = sxema.match(text);
        QUrl url;
        if (m.hasMatch() && isAllowedScheme(m.captured(1))) {
            url = QUrl(text, QUrl::TolerantMode);
        } else {
            // Host qismini ajratib, ichki tarmoqmi yoki yo'qligini aniqlaymiz.
            QString host = text.section(QRegularExpression(QStringLiteral("[/?#]")), 0, 0);
            if (!host.startsWith(QLatin1Char('['))) {
                host = host.section(QLatin1Char(':'), 0, 0);
            } else {
                host = host.section(QLatin1Char(']'), 0, 0) + QLatin1Char(']');
            }
            const bool ichki = isPrivateHost(host) || !host.contains(QLatin1Char('.'));
            url = QUrl((ichki ? QStringLiteral("http://") : QStringLiteral("https://")) + text, QUrl::TolerantMode);
        }
        if (url.isValid() && isAllowedScheme(url.scheme())) {
            r.kind = UrlInputResult::Kind::Manzil;
            r.url = url;
            return r;
        }
    }
    // Qidiruv: so'rov UTF-8 da foiz bilan kodlanadi ("&", "+", "‘" ham).
    const QByteArray kod = QUrl::toPercentEncoding(text);
    QString tpl = searchTemplate;
    tpl.replace(QLatin1String("%1"), QString::fromLatin1(kod));
    r.kind = UrlInputResult::Kind::Qidiruv;
    r.url = QUrl(tpl, QUrl::StrictMode);
    return r;
}

QString UrlInput::display(const QUrl& url)
{
    if (url.isEmpty()) {
        return {};
    }
    return url.toDisplayString(QUrl::PrettyDecoded);
}

} // namespace robin
