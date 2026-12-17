// BuildInfo — har bir yig'ishning belgisi: versiya, commit va sana.
// Qiymatlar CMake sozlanayotganda yoziladi (CI'da GITHUB_SHA, uyda git). Shu belgi
// Sozlamalar oxirida, paketdagi VERSIYA.txt'da va test loglarida bir xil ko'rinadi (tahlil J05).
#pragma once

#include <QString>

namespace robin::buildinfo {

QString version(); // masalan "0.2.0"
QString commit();  // qisqa commit (7 belgi) yoki "noma'lum"
QString date();    // yig'ish sanasi, YYYY-MM-DD
// "Robin 0.2.0 · 1a2b3c4 · 2026-12-18"
QString label();

} // namespace robin::buildinfo
