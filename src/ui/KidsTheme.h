// KidsTheme — «Bolalar bo'limi»ning ranglari, shriftlari va plitka belgilari.
// Bo'lim ko'rinishini o'zgartirmoqchi bo'lsangiz, faqat KidsTheme.cpp ni tahrirlang:
// oyna, bosh sahifa va sozlamalar shu yerdan oladi.
// Bo'lim doim yorug' va quvnoq ranglarda (brauzer mavzusiga bog'liq emas).
// Matn va fon orasidagi kontrast kamida 4.5:1 (katta qalin matnda 3:1).
#pragma once

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QRectF>
#include <QString>

class QPainter;

namespace robin::kidstheme {

struct Colors {
    QColor osmonYuqori;     // bosh sahifa fonining yuqorisi (osmon)
    QColor osmonPast;       // pastki qismi (iliq)
    QColor panel;           // yuqori panel va kartalar
    QColor chegara;
    QColor matn;
    QColor yordamchiMatn;
    QColor tugma;           // dumaloq navigatsiya tugmalari foni
    QColor tugmaHover;
    QColor tugmaBelgi;      // tugmalardagi chiziqli belgilar
    QColor urgu;            // asosiy (ko'k) tugma
    QColor urguMatn;
    QColor chiqish;         // «Bolalar bo'limidan chiqish» tugmasi
    QColor chiqishMatn;
    QColor ogohlantirish;   // vaqt kam qolganda
    QColor vaqt;            // vaqt yorlig'i foni
};

const Colors& colors();

// Plitka rangi: boshlang'ich saytlar belgisi bo'yicha, qolganlari domen bo'yicha (doim bir xil rang).
QColor tileColor(const QString& glyph, const QString& domain);

// Robin Kids matnlari piksel o'lchamda, lekin Windows'dagi «Matn hajmi» (katta shrift)
// oshirilgan bo'lsa shu nisbatda kattalashadi (1.0 … 1.75). Plitkalar ham shu nisbatda o'sadi.
double textScale();
// Sinovlar uchun: 0 dan katta qiymat o'rnatilsa, textScale() shuni qaytaradi; 0 — odatiy hisob.
void setTextScaleOverride(double scale);
// Nisbatga ko'paytirilgan butun o'lcham (piksel).
int scaled(int px);
QFont font(int pixelSize, int weight = QFont::Normal);

// Bolalar oynasidagi barcha vidjetlar uchun QSS.
QString styleSheet();

// Plitka belgisi: play, code, book, planet, search, star, paint, paw, abc.
// Boshqa nom bo'lsa `letter` (masalan domenning birinchi harfi) katta qilib chiziladi.
void paintGlyph(QPainter& p, const QRectF& r, const QString& glyph, const QColor& color,
                const QString& letter = QString());

// «Bosh sahifa» tugmasi uchun uycha belgisi (umumiy ikonkalar to'plamida yo'q).
QIcon homeIcon(const QColor& color);

} // namespace robin::kidstheme
