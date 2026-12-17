// DictReview — «Takrorlash»: lug'atdagi so'zlarni kartochka bilan eslash (Lug'at, B/5).
//   • Navbat: «Yangi» va «O'rganyapman» so'zlar, eng uzoq ko'rilmagani birinchi (20 tagacha).
//   • So'z va u uchragan gap ko'rsatiladi; «Izohni ko'rsatish» — o'zingiz yozgan izoh ochiladi.
//   • «Esladim» — daraja bir pog'ona oshadi (Yangi → O'rganyapman → Bilaman).
//     «Hali eslay olmadim» — daraja o'zgarmaydi, so'z navbat oxiriga o'tadi.
//   • Klaviatura: Bo'sh joy — izoh, 1 — hali eslay olmadim, 2 — esladim, Esc — yopish.
//   • Hammasi shu kompyuterda; hech narsa hech qayerga yuborilmaydi.
#pragma once

#include "DictionaryStore.h"

#include <QDialog>

class QLabel;
class QProgressBar;
class QPushButton;
class QStackedWidget;

namespace robin {

class DictReviewDialog : public QDialog {
    Q_OBJECT
public:
    explicit DictReviewDialog(QWidget* parent = nullptr);

    // Sinovlar va klaviatura uchun.
    void reveal();
    void answer(bool remembered);
    int total() const { return int(queue_.size()); }
    int position() const { return pos_; }
    bool revealed() const { return revealed_; }

protected:
    void keyPressEvent(QKeyEvent* e) override;

private:
    void start();
    void showCurrent();
    void showSummary();
    void advance();
    void skip();

    QList<DictEntry> queue_;
    int pos_ = 0;
    int remembered_ = 0;
    int nowKnown_ = 0;
    int skipped_ = 0;
    bool revealed_ = false;

    QStackedWidget* stack_ = nullptr;
    QLabel* counter_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QLabel* badge_ = nullptr;
    QLabel* word_ = nullptr;
    QLabel* context_ = nullptr;
    QWidget* answerBox_ = nullptr;
    QLabel* note_ = nullptr;
    QPushButton* show_ = nullptr;
    QPushButton* again_ = nullptr;
    QPushButton* knew_ = nullptr;
    QPushButton* skip_ = nullptr;
    QLabel* error_ = nullptr;
    QLabel* summaryTitle_ = nullptr;
    QLabel* summaryText_ = nullptr;
    QPushButton* more_ = nullptr;
};

} // namespace robin
