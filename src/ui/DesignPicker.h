// DesignPicker — «Dizaynni tanlash» oynasi: Robin Original, Aurora, Pearl, Eclipse, Samarqand.
// Karta tanlansa dizayn darrov ko'rinadi (faqat ko'rinish, saqlanmaydi).
// «Qo'llash» — saqlaydi; «Bekor qilish», Esc yoki oynani yopish — avvalgi dizaynni qaytaradi.
// Sahifalar qayta yuklanmaydi: matn, fokus, varaqlar va aylantirish joyi saqlanadi.
#pragma once

#include <QDialog>
#include <QList>

class QLabel;
class QPushButton;

namespace robin {

class DesignCard;

class DesignPicker : public QDialog {
    Q_OBJECT
public:
    // Bitta nusxa: ochiq bo'lsa, oldinga chiqaradi. Sozlamalar, yangi varaq tugmasi, «…» menyusi
    // va Ctrl+K — hammasi shu oynani ochadi.
    static DesignPicker* open(QWidget* parent);
    static DesignPicker* current();

    QString selected() const { return selected_; }
    void select(const QString& id);   // ko'rinishni darrov ko'rsatadi
    void apply();                     // «Qo'llash»
    void returnToOriginal();          // «Original'ga qaytish»: Original kartasini tanlaydi, saqlash — «Qo'llash»
    QList<DesignCard*> cards() const { return cards_; }
    QPushButton* applyButton() const { return apply_; }
    QPushButton* originalButton() const { return original_; }

    void reject() override;           // «Bekor qilish», Esc, yopish

protected:
    void keyPressEvent(QKeyEvent* e) override;

private:
    explicit DesignPicker(QWidget* parent);
    ~DesignPicker() override;
    void refresh();

    QString saved_;      // oyna ochilgandagi saqlangan dizayn
    QString selected_;
    bool done_ = false;
    QList<DesignCard*> cards_;
    QLabel* about_;
    QPushButton* apply_;
    QPushButton* original_;
};

} // namespace robin
