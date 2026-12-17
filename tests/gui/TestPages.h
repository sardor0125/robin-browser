// GUI sinovlari uchun kichik sahifa serveri va yordamchilar (internetga chiqilmaydi).
// Sinov dasturi brauzerga proksi sifatida shu serverni beradi: so'ralgan har qanday
// manzil tests/gui/pages papkasidagi faylga (yoki addFile bilan qo'shilganiga) aylanadi.
#pragma once

#include "BrowserTab.h"
#include "BrowserWindow.h"
#include "NavigationController.h"
#include "TestSupport.h"
#include "WebPage.h"
#include "WebView.h"

#include <QFile>
#include <QHash>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QVariant>
#include <QWebEnginePage>
#include <QWebEngineScript>

using namespace robin;

namespace {

// Juda oddiy HTTP javob beruvchi: so'rov qatoridagi yo'l bo'yicha fayl qaytaradi.
// Brauzer proksi orqali yuborgani uchun so'rov qatorida to'liq manzil keladi.
class PageServer : public QTcpServer {
public:
    explicit PageServer(const QString& dir) : dir_(dir)
    {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* s = nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, s, [this, s] { handle(s); });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
    }

    void addFile(const QString& path, const QByteArray& body) { extra_.insert(path, body); }
    void removeFile(const QString& path) { extra_.remove(path); }
    // Shu yo'lga HTTP holati (masalan "429 Too Many Requests") qaytariladi; bo'sh — oddiy.
    void setStatus(const QString& path, const QByteArray& status) { status_.insert(path, status); }
    int hits(const QString& path) const { return hits_.value(path); }
    // Shu yo'l HTTP Basic login/parol so'raydi ("login:parol"); noto'g'ri bo'lsa 401.
    void setAuth(const QString& path, const QByteArray& realm, const QByteArray& userPass)
    {
        auth_.insert(path, {realm, userPass});
    }

private:
    void handle(QTcpSocket* s)
    {
        buf_[s] += s->readAll();
        const QByteArray& b = buf_[s];
        const int end = b.indexOf("\r\n\r\n");
        if (end < 0) {
            return;
        }
        const QList<QByteArray> line = b.left(b.indexOf("\r\n")).split(' ');
        const QByteArray method = line.value(0);
        QUrl url(QString::fromLatin1(line.value(1)));
        QString path = url.path();
        if (path.isEmpty() || path == QLatin1String("/")) {
            path = url.host().endsWith(QLatin1String("youtube.com")) ? QStringLiteral("/youtube.html")
                                                                     : QStringLiteral("/article.html");
        }
        if (path == QLatin1String("/sekin.bin")) {
            // Sekin yuklama: sarlavha va birinchi bo'lak yuboriladi, qolgani hech qachon kelmaydi.
            // Ulanish ochiq qoladi — yuklamani bekor qilish sinovi uchun.
            s->write("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
                     "Content-Disposition: attachment; filename=\"sekin.bin\"\r\n"
                     "Content-Length: 50000000\r\n\r\n");
            s->write(QByteArray(64 * 1024, 'r'));
            buf_.remove(s);
            return;
        }
        QByteArray body;
        QByteArray status = "200 OK";
        QByteArray extraHead;
        hits_[path] += 1;
        bool authFailed = false;
        if (auth_.contains(path)) {
            QByteArray given;
            for (const QByteArray& h : b.left(end).split('\n')) {
                const QByteArray t = h.trimmed();
                if (t.toLower().startsWith("authorization: basic ")) {
                    given = QByteArray::fromBase64(t.mid(21).trimmed());
                }
            }
            authFailed = given != auth_.value(path).second;
        }
        if (authFailed) {
            status = "401 Unauthorized";
            extraHead = "WWW-Authenticate: Basic realm=\"" + auth_.value(path).first + "\"\r\n";
            body = "<!doctype html><meta charset=utf-8><title>Ruxsat yo'q</title>login kerak";
        } else if (!status_.value(path).isEmpty()) {
            status = status_.value(path);
            body = "<!doctype html><title>Cheklov</title>keyinroq";
        } else if (method == "POST") {
            body = "<!doctype html><meta charset=utf-8><title>Forma yuborildi</title><h1>Forma qabul qilindi</h1>";
        } else if (extra_.contains(path)) {
            body = extra_.value(path);
        } else {
            QFile f(dir_ + path);
            if (path.contains(QLatin1String("..")) || !f.open(QIODevice::ReadOnly)) {
                status = "404 Not Found";
                body = "<!doctype html><title>404</title>yo'q";
            } else {
                body = f.readAll();
            }
        }
        QByteArray type = "text/html; charset=utf-8";
        if (path.endsWith(QLatin1String(".vtt"))) {
            type = "text/vtt; charset=utf-8";
        } else if (path.endsWith(QLatin1String(".pdf"))) {
            type = "application/pdf";
        }
        s->write("HTTP/1.1 " + status + "\r\n" + extraHead + "Content-Type: " + type + "\r\nContent-Length: "
                 + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
        s->disconnectFromHost();
        buf_.remove(s);
    }

    QString dir_;
    QHash<QTcpSocket*, QByteArray> buf_;
    QHash<QString, QByteArray> extra_;
    QHash<QString, QByteArray> status_;
    QHash<QString, int> hits_;
    QHash<QString, QPair<QByteArray, QByteArray>> auth_;
};

PageServer* g_server = nullptr;

[[maybe_unused]] QUrl page(const QString& file, const QString& host = QStringLiteral("ensiklopediya.test"))
{
    return QUrl(QStringLiteral("http://%1/%2").arg(host, file));
}

[[maybe_unused]] bool loaded(BrowserTab* t, const QString& title)
{
    return test::waitFor([&] { return !t->isLoading() && t->view() && t->view()->page()->title() == title; });
}

[[maybe_unused]] QVariant js(BrowserTab* t, const QString& code)
{
    QVariant out;
    bool done = false;
    t->view()->page()->runJavaScript(code, [&](const QVariant& v) {
        out = v;
        done = true;
    });
    test::waitFor([&] { return done; }, 5000);
    return out;
}

// Robin'ning o'z dunyosida (ApplicationWorld) — sayt skriptlari ko'rmaydigan joyda.
[[maybe_unused]] QVariant appJs(BrowserTab* t, const QString& code)
{
    QVariant out;
    bool done = false;
    t->view()->page()->runJavaScript(code, QWebEngineScript::ApplicationWorld, [&](const QVariant& v) {
        out = v;
        done = true;
    });
    test::waitFor([&] { return done; }, 5000);
    return out;
}

[[maybe_unused]] int indexOf(const BrowserWindow& w, const BrowserTab* t)
{
    for (int i = 0; i < w.tabCount(); ++i) {
        if (w.tabAt(i) == t) {
            return i;
        }
    }
    return -1;
}

[[maybe_unused]] QStringList urls(const NavigationController* nav)
{
    QStringList l;
    for (const auto& e : nav->entries()) {
        l << QUrl(e.url).path();
    }
    return l;
}


} // namespace
