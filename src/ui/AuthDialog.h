// AuthDialog — sayt (yoki proksi) HTTP orqali login va parol so'raganda chiqadigan oyna.
// Robin login va parolni hech qayerga saqlamaydi: ular faqat shu so'rovga beriladi.
// Shifrlanmagan (http://) ulanishda alohida ogohlantirish ko'rsatiladi.
#pragma once

#include <QDialog>
#include <QUrl>

#include <functional>

class QLineEdit;

namespace robin {

struct AuthRequest {
    QUrl url;
    QString realm;       // sayt bergan izoh (bo'sh bo'lishi mumkin)
    QString proxyHost;   // bo'sh emas — proksi so'rayapti
    bool retry = false;  // oldingi urinish mos kelmadi
};

class AuthDialog : public QDialog {
    Q_OBJECT
public:
    AuthDialog(const AuthRequest& req, QWidget* parent = nullptr);
    QString user() const;
    QString password() const;

private:
    QLineEdit* user_ = nullptr;
    QLineEdit* pass_ = nullptr;
};

namespace authprompt {
// Sinovlar uchun: oyna o'rniga shu funksiya chaqiriladi. true — "Kirish".
using Hook = std::function<bool(const AuthRequest&, QString* user, QString* pass)>;
void setTestHook(Hook hook);
bool ask(QWidget* parent, const AuthRequest& req, QString* user, QString* pass);
} // namespace authprompt

} // namespace robin
