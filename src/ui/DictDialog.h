// DictDialog — lug'atga so'z qo'shish yoki tahrirlash oynasi.
//   So'z/ibora, o'zingizning izohingiz (500 belgigacha), daraja va so'z uchragan gap.
//   So'z lug'atda bo'lsa — oyna tahrir rejimida ochiladi (takror yozuv yaratilmaydi).
#pragma once

#include "DictionaryStore.h"

#include <QDialog>

class QButtonGroup;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

namespace robin {

class DictDialog : public QDialog {
    Q_OBJECT
public:
    explicit DictDialog(const DictEntry& entry, QWidget* parent = nullptr);

    DictEntry entry() const;
    qint64 savedId() const { return savedId_; }

private:
    void updateState();
    void trySave();

    DictEntry base_;
    qint64 savedId_ = 0;
    QLineEdit* word_ = nullptr;
    QLabel* wordError_ = nullptr;
    QPlainTextEdit* note_ = nullptr;
    QLabel* noteCounter_ = nullptr;
    QButtonGroup* level_ = nullptr;
    QPlainTextEdit* context_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* ok_ = nullptr;
};

// CSV importdan oldin ko'rsatiladigan oyna: nima qo'shiladi, nima o'tkazib yuboriladi, qaysi
// qatorlar xato. «Qo'shish» faqat yaroqli so'z bo'lsa yoqiq.
class DictImportDialog : public QDialog {
    Q_OBJECT
public:
    DictImportDialog(const DictImport& imp, const QString& fileName, QWidget* parent = nullptr);
};

} // namespace robin
