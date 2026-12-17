// SettingsKit — Sozlamalar oynasining qurilish bloklari (bir xil ko'rinish uchun):
//   • ToggleSwitch — yoqish/o'chirish tugmachasi. QCheckBox'dan meros: signal va holat
//     o'sha-o'sha (toggled, isChecked), faqat chizilishi boshqa (yumaloq «pill» va surilgan doira).
//   • SegmentedControl — 2–4 variantdan birini tanlash (masalan mavzu: Tizim / Yorug' / Qorong'i).
//   • SettingsCard — bo'lim kartasi: rangli ikonka, sarlavha, qisqa izoh va qatorlar.
//   • SettingRow — chapda nom + izoh, o'ngda boshqaruv elementi. Qidiruv shu matnlarga qaraydi.
// Ranglar Theme'dan olinadi (QSS: Theme.cpp «Sozlamalar» bo'limi), shuning uchun mavzu
// almashganda hammasi o'zi yangilanadi.
#pragma once

#include "Icons.h"

#include <QCheckBox>
#include <QFrame>
#include <QList>
#include <QStringList>
#include <QWidget>

class QButtonGroup;
class QHBoxLayout;
class QLabel;
class QVariantAnimation;
class QVBoxLayout;

namespace robin {

class ToggleSwitch : public QCheckBox {
    Q_OBJECT
public:
    explicit ToggleSwitch(QWidget* parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent* e) override;
    bool hitButton(const QPoint& pos) const override;
    void checkStateSet() override;
    void nextCheckState() override;

private:
    void animateTo(bool on);
    qreal pos_ = 0.0;   // 0 — o'chiq, 1 — yoqiq
    QVariantAnimation* anim_ = nullptr;
};

class SegmentedControl : public QFrame {
    Q_OBJECT
public:
    explicit SegmentedControl(QWidget* parent = nullptr);
    void addOption(const QString& key, const QString& text);
    void setCurrent(const QString& key);
    QString current() const;

signals:
    void currentChanged(const QString& key);

private:
    QHBoxLayout* lay_ = nullptr;
    QButtonGroup* group_ = nullptr;
    QStringList keys_;
};

class SettingRow : public QFrame {
    Q_OBJECT
public:
    // control — o'ngdagi element (ToggleSwitch, QComboBox, tugma...). nullptr bo'lishi mumkin.
    // below=true bo'lsa, element matn ostiga to'liq kenglikda qo'yiladi (keng ro'yxatlar uchun).
    SettingRow(const QString& title, const QString& desc, QWidget* control, QWidget* parent = nullptr,
               bool below = false);
    void setDescription(const QString& desc);
    QLabel* descriptionLabel() const { return desc_; }
    // Qidiruv: sarlavha, izoh yoki qo'shimcha kalit so'zlar ichida bormi.
    bool matches(const QString& needle) const;
    void addKeywords(const QString& words) { keywords_ += QLatin1Char(' ') + words.toLower(); }

private:
    QLabel* title_ = nullptr;
    QLabel* desc_ = nullptr;
    QString keywords_;
};

class SettingsCard : public QFrame {
    Q_OBJECT
public:
    SettingsCard(const QString& id, Ic icon, const QString& title, const QString& subtitle, QWidget* parent = nullptr);

    QString id() const { return id_; }
    QString title() const { return titleText_; }
    Ic icon() const { return icon_; }
    // Ikonka plitkasining rangi: "blue" (standart), "warm", "green", "violet".
    void setTone(const QString& tone);
    QString tone() const { return tone_; }

    SettingRow* addRow(const QString& title, const QString& desc, QWidget* control, bool below = false);
    SettingRow* addToggle(const QString& title, const QString& desc, ToggleSwitch* sw);
    void addWidget(QWidget* w);       // qidiruvda kartaning o'zi bilan ko'rinadi/yashirinadi
    QLabel* addNote(const QString& text);   // kichik izoh (kulrang)
    void addLayout(QLayout* l);

    // Qidiruv: true — kartada mos narsa bor (qatorlar shunga ko'ra ko'rsatiladi/yashiriladi).
    bool applyFilter(const QString& needle);

protected:
    void changeEvent(QEvent* e) override;

private:
    void refreshIcon();
    void updateFirstRow();

    QString id_;
    Ic icon_;
    QString titleText_;
    QString subtitleText_;
    QString tone_ = QStringLiteral("blue");
    QLabel* iconLabel_ = nullptr;
    QVBoxLayout* body_ = nullptr;
    QList<SettingRow*> rows_;
    QList<QWidget*> extras_;
};

// Kichik yorliq (masalan «Tajribaviy», «Tavsiya»).
QLabel* makeBadge(const QString& text, QWidget* parent, const QString& tone = QStringLiteral("accent"));

} // namespace robin
