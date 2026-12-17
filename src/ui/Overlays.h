// Overlays — kontent ustida chiqadigan kichik qatlamlar:
//   LoadingBar    — yuqoridagi yupqa yuklanish chizig'i (Robin qanoti rangida)
//   FindBar       — sahifadan qidirish (Ctrl+F)
//   Toast         — qisqa xabar, ixtiyoriy bitta tugma bilan
//   PermissionBar — sayt ruxsat so'rovi (standart javob — rad etish)
//   StatusBubble  — sichqoncha ostidagi havola manzili
#pragma once

#include <QFrame>
#include <QLabel>
#include <QPointer>
#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QTimer;
class QVariantAnimation;

namespace robin {

class LoadingBar : public QWidget {
    Q_OBJECT
public:
    explicit LoadingBar(QWidget* parent = nullptr);
    void setProgress(int percent, bool loading);
    bool isShowing() const { return opacity_ > 0; }

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    qreal shown_ = 0;
    bool loading_ = false;
    qreal opacity_ = 0;
    int drawnPx_ = -1;
    QTimer* fade_;
};

class FindBar : public QFrame {
    Q_OBJECT
public:
    explicit FindBar(QWidget* parent = nullptr);
    void open(const QString& initial = {});
    void setResult(int active, int total);
    QString text() const;
    QString resultText() const;   // «2/5», «Topilmadi» yoki bo'sh

signals:
    void findRequested(const QString& text, bool backward, bool caseSensitive);
    void closed();

protected:
    bool eventFilter(QObject* obj, QEvent* e) override;

private:
    void restyle();
    QLineEdit* edit_;
    QLabel* count_;
    QToolButton* prev_;
    QToolButton* next_;
    QToolButton* matchCase_;
    QToolButton* close_;
};

class Toast : public QFrame {
    Q_OBJECT
public:
    explicit Toast(QWidget* parent = nullptr);
    void show(const QString& text, const QString& action = {}, std::function<void()> onAction = {}, int ms = 4500);
    void reposition();
    QString text() const;   // hozirgi xabar matni (sinovlar uchun)

private:
    QLabel* text_;
    QPushButton* action_;
    QToolButton* close_;
    QTimer* timer_;
    std::function<void()> onAction_;
};

class PermissionBar : public QFrame {
    Q_OBJECT
public:
    explicit PermissionBar(QWidget* parent = nullptr);
    // waiting — shu so'rovdan keyin navbatda turgan so'rovlar soni (A08).
    void ask(const QString& host, const QString& what, int waiting = 0);

signals:
    void answered(bool grant);

private:
    QLabel* text_;
    QPushButton* allow_;
    QPushButton* deny_;
};

class StatusBubble : public QLabel {
    Q_OBJECT
public:
    explicit StatusBubble(QWidget* parent = nullptr);
    void showUrl(const QString& url);
};

} // namespace robin
