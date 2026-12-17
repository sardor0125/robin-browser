// KidsWindow — «Bolalar bo'limi» oynasi.
//
// Kirish:  KidsWindow::enter()  — oddiy Robin oynalari yashiriladi, bolalar oynasi ochiladi.
// Chiqish: «Bolalar bo'limidan chiqish» tugmasi (KidsWindow::leave()) — bolalar oynasi yopilib,
//          oddiy oynalar qaytadi. PIN kod yoki parol yo'q: kirish ham, chiqish ham bitta tugma.
// Bolalar oynasi X bilan yopilsa, butun dastur yopiladi; keyingi ochilishda yana bolalar
// bo'limidan boshlanadi (chiqish tugmasi bosilmaguncha).
#pragma once

#include <QUrl>
#include <QWidget>

class QLabel;
class QPushButton;
class QStackedWidget;
class QTimer;
class QToolButton;
class QWebEngineView;

namespace robin {

class KidsHome;
class KidsNotice;

class KidsWindow : public QWidget {
    Q_OBJECT
public:
    // Ochiq bolalar oynasi (bo'lmasa nullptr).
    static KidsWindow* current();
    // Bolalar bo'limiga o'tish (oyna allaqachon ochiq bo'lsa — uni oldinga chiqaradi).
    static KidsWindow* enter();
    // Bolalar bo'limidan chiqish: oddiy oynalar qaytadi.
    static void leave();

    ~KidsWindow() override;

    enum class Screen { Home, Web, Notice };
    Screen screen() const;
    KidsHome* home() const { return home_; }
    KidsNotice* notice() const { return notice_; }
    QWebEngineView* view() const { return view_; }
    QString toastText() const;

    void openUrl(const QUrl& url);
    void goHome();
    // Vaqt hisobini oldinga surish (taymer har soniyada 1 bilan chaqiradi; sinovlar ham ishlatadi).
    void advanceClock(int seconds);

protected:
    void closeEvent(QCloseEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    KidsWindow();
    QWidget* buildBar();
    // Tor oynada yoki katta shriftda panel sig'sin: avval «Chiqish» qisqa yoziladi, keyin nom yashirinadi.
    void fitBar();
    void showBlocked(const QUrl& url);
    void showToast(const QString& text);
    void updateBar();
    void updateClock();
    void goBack();
    void setFull(bool on);

    QWidget* bar_ = nullptr;
    QToolButton* back_ = nullptr;
    QToolButton* forward_ = nullptr;
    QToolButton* homeBtn_ = nullptr;
    QToolButton* reload_ = nullptr;
    QLabel* title_ = nullptr;
    QLabel* time_ = nullptr;
    QPushButton* exit_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    KidsHome* home_ = nullptr;
    QWebEngineView* view_ = nullptr;
    KidsNotice* notice_ = nullptr;
    QLabel* toast_ = nullptr;
    QTimer* toastTimer_ = nullptr;
    QTimer* clock_ = nullptr;
    bool webHasPage_ = false;   // ko'rinishda haqiqiy sahifa bormi (bosh sahifadan keyin)
    bool leaving_ = false;
    bool timeUp_ = false;
};

} // namespace robin
