// OcrEngine — rasmdagi matnni KOMPYUTERNING O'ZIDA tanish (internetga hech narsa yuborilmaydi).
//   Windows 10/11: tizimning o'z «Windows.Media.Ocr» xizmati (foydalanuvchi tillari bo'yicha,
//   bo'lmasa ingliz tili). Boshqa tizimlarda — mavjud emas (available() == false).
//   Tanish alohida oqimda bajariladi; natija receiver oqimida (asosiy oqim) chaqiriladi.
#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <functional>

namespace robin::ocr {

bool available();

// text bo'sh va error to'ldirilgan bo'lsa — tanib bo'lmadi (error — foydalanuvchiga tushunarli matn).
using Done = std::function<void(const QString& text, const QString& error)>;
void recognize(const QImage& image, QObject* receiver, Done done);

// Rasmni tanishga tayyorlaydi: shaffof joylar oq bo'ladi, kichik matn kattalashtiriladi,
// juda katta rasm kichraytiriladi. Natija — Format_ARGB32 (xotirada BGRA).
QImage prepare(const QImage& image);

} // namespace robin::ocr
