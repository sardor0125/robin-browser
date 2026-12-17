// DictHighlight — sahifada lug'atdagi so'zlarni nozik belgilash (Lug'at, B/5).
//   • Faqat «Yangi» va «O'rganyapman» darajasidagi so'zlar belgilanadi; «Bilaman» — yo'q.
//   • Sahifa DOM'iga tegilmaydi: belgilar alohida, yopiq qatlamda (closed shadow root) chiziladi,
//     skript ApplicationWorld'da ishlaydi — sayt skriptlari so'zlar ro'yxatini ko'rmaydi.
//   • Sichqoncha so'z ustiga borsa — izoh chiqadi. Kirish/to'lov sahifalari va maydonlar tekshirilmaydi.
//   • Sozlama: Sozlamalar → Lug'at → «Sahifada lug'atdagi so'zlarni belgilash» (dict/highlight).
#pragma once

#include "DictionaryStore.h"

#include <QList>
#include <QString>
#include <QUrl>

class QWebEnginePage;

namespace robin::dicthl {

// Belgilash skripti. Bo'sh ro'yxat — avvalgi belgilarni olib tashlaydi.
QString script(const QList<DictMatch>& matches);
// Sinovlar uchun: sahifadagi belgilar soni (yo'q bo'lsa -1) — ApplicationWorld'da ishlatiladi.
QString countScript();
// Bu manzilda belgilash mumkinmi (http/https/file, kirish va to'lov sahifalari emas).
bool eligible(const QUrl& url);
// Sahifani tekshirib belgilaydi yoki (sozlama o'chiq / sahifa mos emas bo'lsa) tozalaydi.
void refresh(QWebEnginePage* page, const QUrl& url);

} // namespace robin::dicthl
