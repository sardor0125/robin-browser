// CaptureController — Alt+C oqimi: tekshiruv → hudud qatlami → sahifadan ko'rinadigan matn,
// formula, jadval va ranglar → natija oynasi. Hech narsa saqlanmaydi va yuborilmaydi.
//   Rad etiladi: yangi varaq, internet/fayl sahifasi bo'lmasa, kirish/parol/to'lov sahifasi.
#pragma once

#include <QImage>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QUrl>

class QWidget;

namespace robin {

class BrowserTab;
class CaptureDialog;
class CaptureOverlay;
struct CaptureResult;

class CaptureController : public QObject {
    Q_OBJECT
public:
    // host — qatlam joylashadigan maydon (sahifalar turgan joy); dialogParent — natija oynasi egasi.
    CaptureController(QWidget* host, QWidget* dialogParent);

    // Bo'sh qatorda — boshlandi; aks holda foydalanuvchiga ko'rsatiladigan sabab.
    QString start(BrowserTab* tab);
    void cancel();
    bool isActive() const { return overlay_ != nullptr; }
    CaptureOverlay* overlay() const { return overlay_; }
    void layout();   // host o'lchami o'zgarganda

    // Sahifa qoidasi (sinov uchun ochiq).
    static QString refusal(const QUrl& url, bool newTab);

signals:
    void message(const QString& text);
    void dialogOpened(robin::CaptureDialog* dialog);

private:
    void onRegion(const QRect& overlayRect);
    void onColor(const QPoint& overlayPos);
    void finishOverlay();
    void openDialog(const CaptureResult& r);

    QWidget* host_;
    QWidget* dialogParent_;
    QPointer<CaptureOverlay> overlay_;
    QPointer<BrowserTab> tab_;
    QUrl url_;
    QImage snapshot_;
    QRect viewRect_;
    qreal zoom_ = 1.0;
};

} // namespace robin
