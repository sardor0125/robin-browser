// AppInit — dasturni ishga tushirishdagi umumiy qadamlar.
// main.cpp va skrinshot/sinov dasturlari bir xil tartibda ishga tushadi.
#pragma once

class QApplication;

namespace robin {

// QApplication yaratilishidan OLDIN chaqiriladi (atributlar, nom).
void prepareApplication();
// QApplication yaratilgandan keyin: shrift, ma'lumotlar bazasi, mavzu.
void initApplication(QApplication& app);
// Chiqishda: oynalarni va profillarni to'g'ri tartibda yopish.
void shutdownApplication();

} // namespace robin
