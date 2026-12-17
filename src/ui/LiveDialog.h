// LiveDialog — «Jonli bosh sahifa» qiymatini qo'shish yoki sozlash oynasi.
//   • Nom, tekshiruv oralig'i (15 daqiqa – 24 soat), o'zgarganda xabar berish,
//     son uchun chegara (tushsa/oshsa).
//   • Yangi qiymatda foydalanuvchi aniq rozilik beradi: Robin sahifani orqa fonda
//     oddiy profil bilan ochishini, Robin yopiq bo'lsa tekshirilmasligini va ma'lumot
//     faqat shu kompyuterda qolishini ko'radi. «Bekor qilish» — hech narsa saqlanmaydi.
#pragma once

#include "LivePicker.h"
#include "LiveStore.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QRadioButton;

namespace robin {

class LiveDialog : public QDialog {
    Q_OBJECT
public:
    // Yangi qiymat (tanlangan joydan).
    LiveDialog(const LivePick& pick, QWidget* parent = nullptr);
    // Mavjud qiymatni sozlash.
    LiveDialog(const LiveItem& item, QWidget* parent = nullptr);

    // Sinovlar uchun
    QLineEdit* nameEdit() const { return name_; }
    QComboBox* intervalBox() const { return interval_; }
    QCheckBox* notifyBox() const { return notify_; }
    QCheckBox* thresholdBox() const { return thOn_; }
    QComboBox* thresholdDirection() const { return thDir_; }
    QDoubleSpinBox* thresholdValue() const { return thValue_; }
    QComboBox* decimalMark() const { return decimal_; }
    QRadioButton* wholeTableButton() const { return wholeTable_; }

signals:
    void saved(qint64 id);

private:
    void build(bool isNew);
    void updateKind();
    void updateDecimalHint();
    void save();

    bool isNew_ = true;
    LivePick pick_;
    LiveItem item_;
    QLineEdit* name_ = nullptr;
    QLabel* preview_ = nullptr;
    QRadioButton* oneValue_ = nullptr;
    QRadioButton* wholeTable_ = nullptr;
    QComboBox* interval_ = nullptr;
    QCheckBox* notify_ = nullptr;
    QWidget* thRow_ = nullptr;
    QCheckBox* thOn_ = nullptr;
    QComboBox* thDir_ = nullptr;
    QDoubleSpinBox* thValue_ = nullptr;
    QComboBox* decimal_ = nullptr;
    QWidget* decimalRow_ = nullptr;
    QLabel* decimalHint_ = nullptr;
};

// Qiymatni ko'rsatish uchun yordamchilar (kartalar va dialog uchun umumiy).
QString liveIntervalText(int minutes);
QString liveTimeText(const QDateTime& t);
QString livePreviewText(const LiveItem& item, int maxRows = 3);

} // namespace robin
