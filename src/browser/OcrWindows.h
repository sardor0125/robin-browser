// OcrWindows — Windows.Media.Ocr ustidagi yupqa qatlam. Qt sarlavhalarisiz (C++/WinRT bilan
// to'qnashmasligi uchun alohida fayl). Faqat Windows'da yig'iladi.
#pragma once

#include <string>

namespace robin::ocrwin {

// bgra: tekis BGRA piksellar (stride baytda). Qaytaradi: UTF-8 matn (qatorlar \n bilan).
// error: bo'sh — muvaffaqiyat; "nolang" — tanish tili o'rnatilmagan; boshqasi — xato matni.
// Chaqiruvchi oqim STA bo'lmasligi kerak (QThreadPool oqimi mos keladi).
std::string recognizeBgra(const unsigned char* bgra, int width, int height, int stride, std::string& error);

// Tanish tillari (H07): qaytadi — UTF-8 «ishlatiladigan til\nboshqa o'rnatilgan tillar (vergul bilan)».
// error: "nolang" — hech bir til o'rnatilmagan; boshqasi — xato matni.
std::string languages(std::string& error);

} // namespace robin::ocrwin
