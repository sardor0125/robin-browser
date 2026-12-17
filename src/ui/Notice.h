// Notice — saqlash/o'chirish natijasini foydalanuvchiga aniq aytish uchun umumiy xabar oynasi.
// Sinovlar oyna o'rniga xabarni ushlab olishi mumkin (setHook).
#pragma once

#include <QString>

#include <functional>

class QWidget;

namespace robin::notice {

// Amal bajarilmadi: «what» — nima bajarilmadi, «reason» — bazadan kelgan sabab (bo'sh bo'lishi mumkin).
void failed(QWidget* parent, const QString& what, const QString& reason = {});

// Sinovlar uchun: xabar oynasi o'rniga shu funksiya chaqiriladi (bo'sh — oddiy oyna).
void setHook(std::function<void(const QString& what, const QString& reason)> hook);

} // namespace robin::notice
