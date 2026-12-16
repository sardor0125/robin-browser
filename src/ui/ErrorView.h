// ErrorView — sahifa ochilmaganda ko'rsatiladigan xato sahifasi («Qayta urinish» bilan).
// Hech qachon «sayt xavfsiz» deb kafolat bermaydi va sertifikat xatosini chetlab o'tish tugmasi yo'q.
#pragma once

#include <QUrl>
#include <QWidget>

class QLabel;
class QPushButton;

namespace robin {

class ErrorView : public QWidget {
    Q_OBJECT
public:
    explicit ErrorView(QWidget* parent = nullptr);
    void setError(const QString& title, const QString& text, const QUrl& url);
    QUrl url() const { return url_; }

signals:
    void retryRequested();

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    void restyle();
    QLabel* icon_;
    QLabel* title_;
    QLabel* text_;
    QLabel* address_;
    QPushButton* retry_;
    QUrl url_;
};

} // namespace robin
