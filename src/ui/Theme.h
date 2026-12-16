// Theme — Robin ranglari, shriftlar va QSS uslubi bitta joyda.
// Rangni o'zgartirmoqchi bo'lsangiz, faqat Theme.cpp dagi jadvalni tahrirlang.
#pragma once

#include <QColor>
#include <QFont>
#include <QObject>
#include <QString>

namespace robin {

enum class ThemeMode { Tizim, Yorug, Qorongi };

struct Palette {
    bool qorongi = true;
    QColor asosiySirt;      // oyna, yon panel, asboblar qatori
    QColor ikkinchiSirt;    // maydonlar, kartalar, tugmalar
    QColor uchinchiSirt;    // hover
    QColor bosilgan;        // bosilgan holat
    QColor matn;
    QColor yordamchiMatn;
    QColor ochiqMatn;       // o'chirilgan elementlar
    QColor urgu;            // kobalt urg'u (matn va chegara)
    QColor faolVaraq;       // faol varaq foni (kobalt sirt)
    QColor faolVaraqMatn;
    QColor chegara;
    QColor iliq;            // Robin ko'ksidagi qizil-to'q sariq
    QColor xato;
    QColor muvaffaqiyat;
    QColor maxfiy;          // maxfiy oyna belgisi
};

class Theme : public QObject {
    Q_OBJECT
public:
    static Theme& instance();

    ThemeMode mode() const { return mode_; }
    void setMode(ThemeMode mode);

    // Tizim rejimi tanlangan bo'lsa, haqiqiy natija (qorong'i yoki yorug').
    bool isDark() const;
    const Palette& palette() const { return palette_; }

    bool reduceMotion() const { return reduceMotion_; }
    void setReduceMotion(bool on);
    // Animatsiya davomiyligi (harakat kamaytirilgan bo'lsa 0).
    int duration(int ms = 150) const { return reduceMotion_ ? 0 : ms; }

    // Butun ilova uchun QSS. `maxfiy` — maxfiy oyna uchun urg'u o'zgaradi.
    QString styleSheet(bool maxfiy = false) const;
    QFont uiFont(int pixelSize = 14, int weight = QFont::Normal) const;

    static QString modeKey(ThemeMode m);
    static ThemeMode modeFromKey(const QString& key);

signals:
    void changed();

private:
    Theme();
    void rebuild();
    bool systemIsDark() const;

    ThemeMode mode_ = ThemeMode::Qorongi;
    bool reduceMotion_ = false;
    Palette palette_;
};

} // namespace robin
