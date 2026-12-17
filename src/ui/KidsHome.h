// KidsHome — «Bolalar bo'limi»ning bosh sahifasi va xabar sahifalari (oynasiz qismlar).
//   * KidsHome   — salomlashish, xavfsiz qidiruv maydoni va katta rangli sayt plitkalari.
//   * KidsNotice — «Bu sahifa ro'yxatda yo'q» va «Bugungi vaqt tugadi» sahifalari.
// Ranglar va belgilar KidsTheme'dan olinadi.
#pragma once

#include <QAbstractButton>
#include <QUrl>
#include <QWidget>

class QBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

namespace robin {

class FlowLayout;

// Bitta sayt plitkasi: rangli kvadrat, belgi, nom va qisqa izoh.
class KidsTile : public QAbstractButton {
    Q_OBJECT
public:
    KidsTile(const QString& name, const QString& about, const QString& glyph, const QString& domain,
             const QUrl& url, QWidget* parent = nullptr);
    QUrl url() const { return url_; }
    QString domain() const { return domain_; }
    QString about() const { return about_; }
    // Plitkada ko'rinadigan izoh (ko'pi bilan 2 qator, sig'masa «…» bilan).
    QString shownAbout() const;
    // Asosiy o'lcham 210×176; katta shriftda (kidstheme::textScale) shu nisbatda o'sadi.
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;
    // Enter/Space — ochadi; strelkalar — qo'shni plitkaga o'tadi.
    void keyPressEvent(QKeyEvent* e) override;
    // Fokus olgan plitka aylantiriladigan joyda ko'rinadigan qilinadi.
    void focusInEvent(QFocusEvent* e) override;

private:
    QString about_;
    QString glyph_;
    QString domain_;
    QUrl url_;
    bool hover_ = false;
};

class KidsHome : public QWidget {
    Q_OBJECT
public:
    explicit KidsHome(QWidget* parent = nullptr);

    // Qidiruv uchun manzil (Kiddle ro'yxatda bo'lmasa — bo'sh: maydon yashiriladi).
    static QUrl searchUrl(const QString& text);
    QList<KidsTile*> tiles() const;
    QLineEdit* searchBox() const { return search_; }

signals:
    void openUrl(const QUrl& url);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    void rebuild();
    void fitGrid();

    QVBoxLayout* content_ = nullptr;
    QLineEdit* search_ = nullptr;
    QWidget* grid_ = nullptr;
    FlowLayout* flow_ = nullptr;
};

class KidsNotice : public QWidget {
    Q_OBJECT
public:
    enum class Kind { Blocked, TimeUp };
    explicit KidsNotice(QWidget* parent = nullptr);

    void showBlocked(const QUrl& url);
    void showTimeUp();
    Kind kind() const { return kind_; }
    QString titleText() const;

signals:
    void backRequested();
    void homeRequested();

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    void fitLayout();

    Kind kind_ = Kind::Blocked;
    QBoxLayout* buttons_ = nullptr;
    QVBoxLayout* body_ = nullptr;
    QLabel* logo_ = nullptr;
    QLabel* title_ = nullptr;
    QLabel* text_ = nullptr;
    QLabel* site_ = nullptr;
    QPushButton* back_ = nullptr;
    QPushButton* home_ = nullptr;
};

} // namespace robin
