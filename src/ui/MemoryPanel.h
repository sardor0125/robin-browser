// MemoryPanel — yon paneldagi «Xotira» sahifasi (B bosqichi: Brauzer xotirasi).
//   • Xotira o'chiq bo'lsa — nima qilishi va qayerda saqlanishi tushuntiriladi, yoqish tugmasi.
//   • Joriy sayt: «Bu saytni eslab qolish» / «Saytni xotiradan chiqarish», «Faqat shu sahifani eslab qolish».
//   • Qidiruv: eslab qolingan sahifa, PDF va video subtitrlaridan — topilgan parcha bilan.
//   • Qidiruv bo'sh bo'lsa: «Davom etish» (oxirgi o'qilgan joylar), ish guruhlari, yaqinda eslab qolinganlar.
// Panel faqat ko'rsatadi va signal beradi; sahifani ochish/joyga qaytishni oyna bajaradi.
#pragma once

#include "MemoryCapture.h"
#include "MemoryStore.h"

#include <QUrl>
#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

namespace robin {

class MemoryPage : public QWidget {
    Q_OBJECT
public:
    explicit MemoryPage(bool maxfiy, QWidget* parent = nullptr);

    void setCurrentUrl(const QUrl& url);
    void reload();
    void focusSearch();
    int resultCount() const { return results_; }   // sinovlar uchun

signals:
    void openTarget(const robin::MemoryTarget& target, bool newTab);
    void restoreGroup(const robin::MemoryGroup& group);
    void rememberSite();
    void forgetSite();
    void rememberPage();
    void message(const QString& text);

private:
    void rebuildSite();
    void clearList();
    QWidget* addCard(const QString& title, const QString& meta, const QString& snippetHtml,
                     std::function<void()> open, std::function<void(QWidget*, const QPoint&)> menu);
    void addHeader(const QString& text);
    void sitesMenu();
    std::function<void(QWidget*, const QPoint&)> pageMenu(qint64 id, const MemoryTarget& target);
    void showHits(const QString& q, const QList<MemoryHit>& hits);

    bool maxfiy_;
    QUrl url_;
    QStackedWidget* stack_ = nullptr;
    QLabel* siteText_ = nullptr;
    QPushButton* siteBtn_ = nullptr;
    QPushButton* pageBtn_ = nullptr;
    QLineEdit* search_ = nullptr;
    QWidget* listHolder_ = nullptr;
    QVBoxLayout* list_ = nullptr;
    QLabel* empty_ = nullptr;
    QLabel* status_ = nullptr;
    quint64 searchSeq_ = 0; // F06: faqat eng so'nggi qidiruv javobi chiziladi
    int results_ = 0;
};

} // namespace robin
