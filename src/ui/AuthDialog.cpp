#include "AuthDialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace robin {

namespace {
authprompt::Hook& hook()
{
    static authprompt::Hook h;
    return h;
}
} // namespace

AuthDialog::AuthDialog(const AuthRequest& req, QWidget* parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("AuthDialog"));
    setWindowTitle(req.proxyHost.isEmpty() ? tr("Saytga kirish") : tr("Proksiga kirish"));
    auto* lay = new QVBoxLayout(this);

    const QString host = req.proxyHost.isEmpty() ? req.url.host() : req.proxyHost;
    auto* head = new QLabel(req.proxyHost.isEmpty()
                                ? tr("<b>%1</b> sayti login va parol so'rayapti.").arg(host.toHtmlEscaped())
                                : tr("<b>%1</b> proksi serveri login va parol so'rayapti.").arg(host.toHtmlEscaped()),
                            this);
    head->setWordWrap(true);
    lay->addWidget(head);
    if (!req.realm.isEmpty()) {
        auto* realm = new QLabel(tr("Sayt izohi: «%1»").arg(req.realm.left(120)), this);
        realm->setTextFormat(Qt::PlainText);
        realm->setWordWrap(true);
        lay->addWidget(realm);
    }
    if (req.retry) {
        auto* again = new QLabel(tr("Oldingi login yoki parol mos kelmadi. Qayta kiriting."), this);
        again->setObjectName(QStringLiteral("AuthRetry"));
        again->setWordWrap(true);
        lay->addWidget(again);
    }
    if (req.proxyHost.isEmpty() && req.url.scheme() == QLatin1String("http")) {
        auto* warn = new QLabel(tr("Diqqat: bu ulanish shifrlanmagan (http). Login va parol tarmoqda ochiq ketadi."), this);
        warn->setObjectName(QStringLiteral("AuthInsecure"));
        warn->setWordWrap(true);
        lay->addWidget(warn);
    }

    auto* form = new QFormLayout;
    user_ = new QLineEdit(this);
    user_->setObjectName(QStringLiteral("AuthUser"));
    pass_ = new QLineEdit(this);
    pass_->setObjectName(QStringLiteral("AuthPassword"));
    pass_->setEchoMode(QLineEdit::Password);
    form->addRow(tr("Login:"), user_);
    form->addRow(tr("Parol:"), pass_);
    lay->addLayout(form);

    auto* note = new QLabel(tr("Robin login va parolni saqlamaydi."), this);
    note->setWordWrap(true);
    lay->addWidget(note);

    auto* box = new QDialogButtonBox(this);
    QPushButton* ok = box->addButton(tr("Kirish"), QDialogButtonBox::AcceptRole);
    box->addButton(tr("Bekor qilish"), QDialogButtonBox::RejectRole);
    ok->setDefault(true);
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(box);
    user_->setFocus();
    setMinimumWidth(380);
}

QString AuthDialog::user() const { return user_->text(); }
QString AuthDialog::password() const { return pass_->text(); }

namespace authprompt {

void setTestHook(Hook h) { hook() = std::move(h); }

bool ask(QWidget* parent, const AuthRequest& req, QString* user, QString* pass)
{
    if (hook()) {
        return hook()(req, user, pass);
    }
    AuthDialog d(req, parent);
    if (d.exec() != QDialog::Accepted) {
        return false;
    }
    *user = d.user();
    *pass = d.password();
    return true;
}

} // namespace authprompt

} // namespace robin
