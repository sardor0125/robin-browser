// FocusPopup — «Faqat keraklisi» oynachasi: shu sayt uchun yoqish/o'chirish,
// alohida variantlar (masalan YouTube: tavsiyalar, Shorts, avtoijro) va
// «Asliga qaytarish». Qoida bo'lmagan sahifada ochiqchasiga aytiladi.
// Soxta statistika (nechta element bloklandi va h.k.) ko'rsatilmaydi.
#pragma once

#include <QFrame>
#include <QUrl>

class QVBoxLayout;

namespace robin {

class FocusController;

class FocusPopup : public QFrame {
    Q_OBJECT
public:
    FocusPopup(FocusController* fc, const QUrl& url, QWidget* parent = nullptr);
    void popupUnder(QWidget* anchor);

private:
    void rebuild();

    FocusController* fc_;
    QUrl url_;
    QVBoxLayout* lay_;
};

} // namespace robin
