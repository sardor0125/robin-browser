#include "WebPage.h"

#include "UrlInput.h"

#include <QAbstractButton>
#include <QInputDialog>
#include <QMessageBox>
#include <QWebEngineView>

namespace robin {

WebPage::WebPage(QWebEngineProfile* profile, QObject* parent)
    : QWebEnginePage(profile, parent)
{
}

bool WebPage::acceptNavigationRequest(const QUrl& url, NavigationType type, bool isMainFrame)
{
    if (!isMainFrame) {
        return true;   // iframe'lar varaq tarixiga ta'sir qilmaydi
    }
    const QString scheme = url.scheme().toLower();
    // Ichki va tashqi xavfli sxemalar: veb-sahifa ularni asosiy freymda ocholmaydi.
    static const QStringList ruxsat = {QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("file"),
                                       QStringLiteral("about"), QStringLiteral("data"), QStringLiteral("blob"),
                                       QStringLiteral("view-source")};
    // chrome://gpu kabi tekshiruv sahifalari faqat foydalanuvchi o'zi yozganda (sayt havolasidan emas).
    const bool tekshiruv = UrlInput::isDiagnosticPage(url)
        && (type == NavigationTypeTyped || type == NavigationTypeReload || type == NavigationTypeBackForward);
    if (!ruxsat.contains(scheme) && !tekshiruv) {
        emit blockedScheme(url);
        return false;
    }
    lastFormSubmit_ = (type == NavigationTypeFormSubmitted);
    emit mainFrameNavigation(type, type == NavigationTypeTyped || type == NavigationTypeLinkClicked, url);
    return true;
}

QString WebPage::dialogTitle(const QUrl& origin) const
{
    const QString host = origin.host();
    return host.isEmpty() ? tr("Sahifa xabari") : tr("%1 sahifasi xabari").arg(host);
}

void WebPage::javaScriptAlert(const QUrl& origin, const QString& msg)
{
    QMessageBox box(QMessageBox::NoIcon, dialogTitle(origin), msg, QMessageBox::Ok, QWebEngineView::forPage(this));
    box.button(QMessageBox::Ok)->setText(tr("Yaxshi"));
    box.exec();
}

bool WebPage::javaScriptConfirm(const QUrl& origin, const QString& msg)
{
    QMessageBox box(QMessageBox::NoIcon, dialogTitle(origin), msg, QMessageBox::Ok | QMessageBox::Cancel, QWebEngineView::forPage(this));
    box.button(QMessageBox::Ok)->setText(tr("Ha"));
    box.button(QMessageBox::Cancel)->setText(tr("Bekor qilish"));
    return box.exec() == QMessageBox::Ok;
}

bool WebPage::javaScriptPrompt(const QUrl& origin, const QString& msg, const QString& def, QString* result)
{
    bool ok = false;
    const QString v = QInputDialog::getText(QWebEngineView::forPage(this), dialogTitle(origin), msg, QLineEdit::Normal, def, &ok);
    if (ok && result) {
        *result = v;
    }
    return ok;
}

} // namespace robin
