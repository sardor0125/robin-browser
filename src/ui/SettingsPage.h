#pragma once

#include <QList>
#include <QUrl>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace robin {

class SettingsCard;
enum class Ic;

// Sozlamalar oynasi: yuqorida qidiruv, chapda bo'limlar ro'yxati, o'ngda kartalar.
// Har bir bo'lim alohida funksiyada quriladi (build*), shuning uchun yangi sozlama
// qo'shish uchun faqat tegishli funksiyani o'zgartirish kifoya.
class SettingsPage : public QWidget {
    Q_OBJECT
public:
    explicit SettingsPage(bool maxfiy, QWidget* parent = nullptr);

    // Bo'limga o'tish: "umumiy", "korinish", "tezlik", "focus", "sayt", "lugat",
    // "xotira", "jonli", "kids", "maxfiylik".
    void showSection(const QString& id);
    QStringList sectionIds() const;
    void setFilter(const QString& text);

    static constexpr int kKenglik = 820;   // SidePanel shu sahifa uchun kengayadi

signals:
    void message(const QString& text);
    void openUrl(const QUrl& url, bool newTab);

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    SettingsCard* addCard(const QString& id, Ic icon, const QString& title, const QString& subtitle,
                          const QString& tone = QStringLiteral("blue"));
    void buildGeneral();
    void buildAppearance();
    void buildSpeed();
    void buildFocus();
    void buildSiteStyle();
    void buildDictionary();
    void buildMemory();
    void buildLive();
    void buildKids();
    void buildPrivacy();
    void syncNav();

    bool maxfiy_;
    QLineEdit* search_ = nullptr;
    QWidget* nav_ = nullptr;
    QVBoxLayout* navLay_ = nullptr;
    QScrollArea* scroll_ = nullptr;
    QVBoxLayout* cardsLay_ = nullptr;
    QLabel* empty_ = nullptr;
    QList<SettingsCard*> cards_;
    QList<QPushButton*> navButtons_;
    bool scrolling_ = false;
};

} // namespace robin
