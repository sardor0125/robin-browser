// WebPage — QWebEnginePage ustiga Robin qoidalari:
//   * asosiy freym navigatsiyasining turini NavigationController'ga aytadi;
//   * faqat ruxsat etilgan sxemalarni ochadi;
//   * forma (POST) natijasi bo'lgan yozuvlarni belgilaydi — ular qayta yuborilmaydi;
//   * JavaScript oynalarini o'zbekcha sarlavha bilan ko'rsatadi.
// Sertifikat xatolari hech qachon avtomatik qabul qilinmaydi (Qt standarti: rad etish).
#pragma once

#include <QWebEnginePage>

namespace robin {

class WebPage : public QWebEnginePage {
    Q_OBJECT
public:
    WebPage(QWebEngineProfile* profile, QObject* parent = nullptr);

    // Oxirgi asosiy freym navigatsiyasi forma yuborish bo'lganmi.
    bool lastWasFormSubmission() const { return lastFormSubmit_; }

signals:
    void mainFrameNavigation(QWebEnginePage::NavigationType type, bool userInitiated, const QUrl& url);
    void blockedScheme(const QUrl& url);

protected:
    bool acceptNavigationRequest(const QUrl& url, NavigationType type, bool isMainFrame) override;
    void javaScriptAlert(const QUrl& origin, const QString& msg) override;
    bool javaScriptConfirm(const QUrl& origin, const QString& msg) override;
    bool javaScriptPrompt(const QUrl& origin, const QString& msg, const QString& def, QString* result) override;
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString&, int, const QString&) override {}

private:
    QString dialogTitle(const QUrl& origin) const;
    bool lastFormSubmit_ = false;
};

} // namespace robin
