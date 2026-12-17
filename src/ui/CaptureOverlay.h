// CaptureOverlay — Alt+C: sahifa ustida hudud belgilash qatlami.
//   • Sichqoncha bilan torting — hudud tanlanadi (matn, kod, formula, jadval, ranglar).
//   • Bir marta bosing — shu nuqtaning rangi olinadi (HEX/RGB).
//   • Enter — butun ko'rinadigan sahifa; Esc yoki o'ng tugma — bekor.
//   Qatlam sahifaning «muzlatilgan» rasmini ko'rsatadi: tanlov paytida sahifa o'zgarsa ham
//   foydalanuvchi ko'rgan narsa olinadi. Sahifaga hech narsa yozilmaydi.
#pragma once

#include <QImage>
#include <QWidget>

namespace robin {

class CaptureOverlay : public QWidget {
    Q_OBJECT
public:
    // snapshot — ko'rinish rasmi (devicePixelRatio bilan); viewRect — ko'rinish shu qatlamda qayerda.
    CaptureOverlay(const QImage& snapshot, const QRect& viewRect, QWidget* parent);

    QRect viewRect() const { return viewRect_; }
    QRect selection() const { return sel_; }
    // Snapshot'dagi rang (qatlam koordinatasida).
    QColor colorAt(const QPoint& overlayPos) const;

signals:
    void regionSelected(const QRect& overlayRect);
    void colorPicked(const QPoint& overlayPos);
    void canceled();

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    bool event(QEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    QRect clampToView(const QRect& r) const;

    QImage snap_;
    QRect viewRect_;
    QPoint start_;
    QPoint cursor_;
    QRect sel_;
    bool dragging_ = false;
    bool hover_ = false;
};

} // namespace robin
