// DictionaryPanel — yon paneldagi «Lug'at» sahifasi (B bosqichi: Tildan mustaqil o'qish).
//   • «Bu sahifada»: ochiq sahifada lug'atingizdagi qaysi so'zlar uchrashi (bosilsa — sahifada
//     topib ko'rsatiladi). Sahifa matni faqat solishtirish uchun o'qiladi, hech qayerga
//     yozilmaydi va yuborilmaydi; sahifaga hech narsa qo'shilmaydi.
//   • Qidiruv va daraja bo'yicha saralash, so'z kartalari (izoh, uchragan gap, manba).
//   • Tarjima va ikki tilli subtitr — hozircha yo'q: buni aniq aytuvchi blok.
#pragma once

#include "DictionaryStore.h"

#include <QUrl>
#include <QWidget>

class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QVBoxLayout;

namespace robin {

class DictionaryPage : public QWidget {
    Q_OBJECT
public:
    explicit DictionaryPage(bool maxfiy, QWidget* parent = nullptr);

    void reload();
    void focusSearch();
    // Ochiq sahifa natijasi. hasPage=false — sahifa yo'q yoki uni tekshirib bo'lmaydi (why).
    void setPageMatches(const QList<DictMatch>& matches, bool hasPage, const QString& why = {});
    int cardCount() const { return cards_; }   // sinovlar uchun
    int chipCount() const { return chips_; }

signals:
    void findInPage(const QString& word);
    void openUrl(const QUrl& url);
    void removed(const robin::DictEntry& entry);   // oyna «Qaytarish» taklif qiladi
    void message(const QString& text);

private:
    void clearList();
    void editEntry(qint64 id);
    void entryMenu(const DictEntry& e, QWidget* w, const QPoint& pos);

    bool maxfiy_;
    QFrame* pageBox_ = nullptr;
    QLabel* pageText_ = nullptr;
    QWidget* chipsHolder_ = nullptr;
    QLineEdit* search_ = nullptr;
    QComboBox* level_ = nullptr;
    QWidget* listHolder_ = nullptr;
    QVBoxLayout* list_ = nullptr;
    QLabel* empty_ = nullptr;
    QLabel* status_ = nullptr;
    int cards_ = 0;
    int chips_ = 0;
};

} // namespace robin
