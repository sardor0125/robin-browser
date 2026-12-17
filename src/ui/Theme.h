// Theme — Robin ranglari, shriftlar va QSS uslubi bitta joyda.
// Rangni o'zgartirmoqchi bo'lsangiz, faqat Theme.cpp dagi jadvalni tahrirlang.
#pragma once

#include <QColor>
#include <QFont>
#include <QList>
#include <QObject>
#include <QPointF>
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

// Tezkor havolalar shakli (yangi varaq).
enum class LinkShape {
    Kvadrat, // yumaloq burchakli kvadrat, nomi pastida (Original, Aurora, Eclipse)
    Tugma,   // gorizontal yumaloq tugma: ikonka chapda, nom o'ngda (Pearl)
    Doira    // doira, nomi pastida (Samarqand)
};

// Yangi varaq sahifasining ko'rinishi. Original uchun eski qiymatlar, qolgan dizaynlar uchun o'zlariniki.
struct NtpLook {
    QString wallpaper;            // resurs yo'li; bo'sh — rasm yo'q (Original yorug' rejimda gradient)
    QPointF fokus{0.5, 0.5};      // fon kesilganda saqlanadigan nuqta (0..1)
    QColor fonRang;               // rasm topilmasa — shu rangdagi oddiy fon
    QColor matn;                  // tezkor havola nomlari, qidiruv matni
    QColor yordamchi;             // «Ctrl + L», sarlavhalar
    QColor wordmark;              // «Robin» yozuvi
    QColor qidiruvFon;            // alfa bilan
    QColor qidiruvChegara;
    int qidiruvRadius = 28;
    QColor kartaFon;              // tezkor havola, «Davom etish», sozlash tugmasi
    QColor kartaHover;
    QColor kartaBosilgan;
    QColor kartaChegara;
    QColor kartaMatn;             // Doira/Tugma ichidagi belgi uchun
    int kartaRadius = 14;
    LinkShape shakl = LinkShape::Kvadrat;
    bool chapga = false;          // keng oynada guruh chapda (Eclipse)
    bool soya = false;            // qidiruv va tugmalar ostida yengil soya (Pearl)
    bool qoplama = false;         // markazga o'tganda matn ostida mahalliy qoramtir qatlam (Eclipse)
    int yuqoriVazn = 5;           // guruhdan yuqori va pastdagi bo'sh joy nisbati
    int pastkiVazn = 7;
};

// Tanlanadigan dizayn haqida qisqa ma'lumot (tanlagich kartalari uchun).
struct DesignInfo {
    QString id;
    QString nom;
    QString tavsif;
    bool qorongi = true;
    QString thumb;                // kartadagi kichik namuna uchun fon rasmi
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

    // Dizayn (rang rejimidan alohida). "original" — amaldagi ko'k va to'q sariq ko'rinish,
    // unda rang rejimi (tizim/yorug'/qorong'i) ishlaydi. Boshqa dizaynlarning o'z palitrasi bor.
    QString design() const { return design_; }
    void setDesign(const QString& id);
    bool isOriginal() const { return design_ == QLatin1String("original"); }
    const NtpLook& ntp() const { return ntp_; }

    static QList<DesignInfo> designs();
    static DesignInfo designInfo(const QString& id);   // noma'lum id — Original
    // Tanlagich namunasi uchun: dizaynning asosiy ranglari (sirt, matn, urg'u, faol varaq).
    static QList<QColor> swatches(const QString& id, bool originalDark);
    // Istalgan dizaynning yangi varaq ko'rinishi (maxfiy oyna doim to'q Original ko'rinishida).
    static NtpLook ntpLook(const QString& id, bool originalDark);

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
    QString design_ = QStringLiteral("original");
    NtpLook ntp_;
    bool reduceMotion_ = false;
    Palette palette_;
};

} // namespace robin
