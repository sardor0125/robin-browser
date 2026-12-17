#include "OcrEngine.h"

#include <QCoreApplication>
#include <QPainter>
#include <QPointer>
#include <QRunnable>
#include <QThreadPool>

#ifdef Q_OS_WIN
#include "OcrWindows.h"
#endif

namespace robin::ocr {

bool available()
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

QImage prepare(const QImage& image)
{
    if (image.isNull()) {
        return {};
    }
    QImage src = image;
    src.setDevicePixelRatio(1.0);
    // Kichik shrift yaxshi tanilishi uchun 2 baravar kattalashtiramiz (chegaragacha).
    constexpr int kMax = 4000;
    qreal scale = 1.0;
    if (std::max(src.width(), src.height()) * 2 <= kMax && src.height() < 1200) {
        scale = 2.0;
    } else if (std::max(src.width(), src.height()) > kMax) {
        scale = qreal(kMax) / std::max(src.width(), src.height());
    }
    const QSize sz(std::max(1, int(src.width() * scale)), std::max(1, int(src.height() * scale)));
    QImage out(sz, QImage::Format_ARGB32);
    out.fill(Qt::white);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(QRect(QPoint(0, 0), sz), src);
    p.end();
    return out;
}

namespace {
[[maybe_unused]] QString noLanguageText()
{
    return QCoreApplication::translate("robin::ocr",
                                       "Windows'da matn tanish tili topilmadi. Sozlamalar → Vaqt va til → Til bo'limida "
                                       "tilni (masalan, English) «Optical character recognition» bilan o'rnating.");
}
} // namespace

void recognize(const QImage& image, QObject* receiver, Done done)
{
    QPointer<QObject> guard(receiver);
    auto finish = [guard, done](const QString& text, const QString& error) {
        // Natijani asosiy oqimga qaytaramiz; oyna yopilgan bo'lsa — jim.
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [guard, done, text, error] {
                if (guard && done) {
                    done(text, error);
                }
            },
            Qt::QueuedConnection);
    };
#ifdef Q_OS_WIN
    const QImage img = prepare(image);
    if (img.isNull()) {
        finish({}, QCoreApplication::translate("robin::ocr", "Tanish uchun rasm yo'q."));
        return;
    }
    QThreadPool::globalInstance()->start(QRunnable::create([img, finish] {
        std::string error;
        const std::string text = ocrwin::recognizeBgra(img.constBits(), img.width(), img.height(), int(img.bytesPerLine()), error);
        QString err;
        if (error == "nolang") {
            err = noLanguageText();
        } else if (!error.empty()) {
            err = QCoreApplication::translate("robin::ocr", "Rasmdan matnni tanib bo'lmadi: %1").arg(QString::fromStdString(error));
        }
        finish(QString::fromUtf8(text.data(), qsizetype(text.size())), err);
    }));
#else
    Q_UNUSED(image);
    finish({}, QCoreApplication::translate("robin::ocr",
                                           "Rasmdagi matnni tanish Windows'da ishlaydi (Windows'ning o'z xizmati, internetsiz)."));
#endif
}

void languages(QObject* receiver, LanguagesDone done)
{
    QPointer<QObject> guard(receiver);
    auto finish = [guard, done](const QString& used, const QString& others, const QString& error) {
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [guard, done, used, others, error] {
                if (guard && done) {
                    done(used, others, error);
                }
            },
            Qt::QueuedConnection);
    };
#ifdef Q_OS_WIN
    QThreadPool::globalInstance()->start(QRunnable::create([finish] {
        std::string error;
        const QString all = QString::fromStdString(ocrwin::languages(error));
        if (error == "nolang") {
            finish({}, {}, noLanguageText());
        } else if (!error.empty()) {
            finish({}, {}, QCoreApplication::translate("robin::ocr", "Tanish tillarini aniqlab bo'lmadi: %1")
                               .arg(QString::fromStdString(error)));
        } else {
            finish(all.section(QLatin1Char('\n'), 0, 0), all.section(QLatin1Char('\n'), 1), QString());
        }
    }));
#else
    finish({}, {}, QCoreApplication::translate("robin::ocr",
                                               "Rasmdagi matnni tanish Windows'da ishlaydi (Windows'ning o'z xizmati, internetsiz)."));
#endif
}

} // namespace robin::ocr
