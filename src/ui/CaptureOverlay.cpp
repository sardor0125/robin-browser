#include "CaptureOverlay.h"

#include "CaptureRules.h"
#include "Theme.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

namespace robin {

namespace {

constexpr int kClickSlop = 4;   // shundan kichik tortish — bosish (rang olish)

} // namespace

CaptureOverlay::CaptureOverlay(const QImage& snapshot, const QRect& viewRect, QWidget* parent)
    : QWidget(parent), snap_(snapshot), viewRect_(viewRect)
{
    setObjectName(QStringLiteral("CaptureOverlay"));
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::CrossCursor);
    setAccessibleName(tr("Hudud tanlash"));
    setAccessibleDescription(tr("Sichqoncha bilan hududni torting. Bir marta bosish — rang. Enter — butun sahifa. Esc — bekor."));
}

QColor CaptureOverlay::colorAt(const QPoint& p) const
{
    if (snap_.isNull() || !viewRect_.contains(p)) {
        return {};
    }
    // H08: kasrli masshtabda (125%, 150%) mantiqiy pikselning markazi tushgan rasm pikseli olinadi.
    const qreal dpr = snap_.devicePixelRatio();
    const QPoint in = p - viewRect_.topLeft();
    const QPoint q(capture::pixelAt(in.x(), dpr, snap_.width()), capture::pixelAt(in.y(), dpr, snap_.height()));
    if (!snap_.rect().contains(q)) {
        return {};
    }
    return QColor(snap_.pixel(q));
}

QRect CaptureOverlay::clampToView(const QRect& r) const
{
    return r.normalized().intersected(viewRect_);
}

void CaptureOverlay::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    setFocus(Qt::OtherFocusReason);
}

void CaptureOverlay::paintEvent(QPaintEvent*)
{
    const Palette& pal = Theme::instance().palette();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (!snap_.isNull()) {
        p.drawImage(viewRect_, snap_);
    }
    // Tanlanmagan joy xiralashadi, tanlangan joy aniq qoladi.
    QPainterPath dim;
    dim.addRect(QRectF(rect()));
    if (!sel_.isEmpty()) {
        QPainterPath hole;
        hole.addRect(QRectF(sel_));
        dim = dim.subtracted(hole);
    }
    p.fillPath(dim, QColor(0, 0, 0, 110));
    if (!sel_.isEmpty()) {
        QPen pen(pal.urgu, 2);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(sel_).adjusted(-1, -1, 1, 1));
        // O'lcham yorlig'i.
        const QString size = QStringLiteral("%1 × %2").arg(sel_.width()).arg(sel_.height());
        p.setFont(Theme::instance().uiFont(12, QFont::DemiBold));
        const QFontMetrics fm(p.font());
        QRect lab(0, 0, fm.horizontalAdvance(size) + 14, fm.height() + 6);
        lab.moveTopLeft(sel_.bottomLeft() + QPoint(0, 6));
        if (lab.bottom() > height() - 4) {
            lab.moveBottomLeft(sel_.topLeft() - QPoint(0, 6));
        }
        if (lab.top() < 2) {
            lab.moveTopLeft(sel_.topLeft() + QPoint(6, 6));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 24, 32, 230));
        p.drawRoundedRect(lab, 5, 5);
        p.setPen(Qt::white);
        p.drawText(lab, Qt::AlignCenter, size);
    }

    // Yuqoridagi ko'rsatma.
    const QString hint = tr("Hududni sichqoncha bilan belgilang  ·  Bir marta bosish — rang  ·  Enter — butun sahifa  ·  Esc — bekor");
    p.setFont(Theme::instance().uiFont(13, QFont::Medium));
    const QFontMetrics fm(p.font());
    const int hw = std::min(width() - 24, fm.horizontalAdvance(hint) + 32);
    const QRect hr((width() - hw) / 2, 14, hw, fm.height() + 16);
    if (!(dragging_ && hr.adjusted(-8, -8, 8, 8).intersects(sel_))) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 24, 32, 235));
        p.drawRoundedRect(hr, 10, 10);
        p.setPen(Qt::white);
        p.drawText(hr.adjusted(12, 0, -12, 0), Qt::AlignCenter, fm.elidedText(hint, Qt::ElideRight, hr.width() - 24));
    }

    // Kursor ostidagi rang (bosib olishdan oldin ko'rinadi).
    if (hover_ && !dragging_) {
        const QColor c = colorAt(cursor_);
        if (c.isValid()) {
            const QString hex = QString::fromStdString(capture::hexColor(c.red(), c.green(), c.blue()));
            p.setFont(Theme::instance().uiFont(12, QFont::DemiBold));
            const QFontMetrics f2(p.font());
            QRect box(0, 0, f2.horizontalAdvance(hex) + 40, f2.height() + 10);
            box.moveTopLeft(cursor_ + QPoint(16, 16));
            if (box.right() > width() - 4) {
                box.moveRight(cursor_.x() - 16);
            }
            if (box.bottom() > height() - 4) {
                box.moveBottom(cursor_.y() - 16);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(20, 24, 32, 235));
            p.drawRoundedRect(box, 6, 6);
            const QRect sw(box.left() + 8, box.center().y() - 7, 14, 14);
            p.setBrush(c);
            p.setPen(QPen(QColor(255, 255, 255, 200), 1));
            p.drawRoundedRect(sw, 3, 3);
            p.setPen(Qt::white);
            p.drawText(box.adjusted(30, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, hex);
        }
    }
}

void CaptureOverlay::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::RightButton) {
        emit canceled();
        return;
    }
    if (e->button() != Qt::LeftButton) {
        return;
    }
    start_ = e->position().toPoint();
    cursor_ = start_;
    dragging_ = true;
    sel_ = QRect();
    update();
}

void CaptureOverlay::mouseMoveEvent(QMouseEvent* e)
{
    cursor_ = e->position().toPoint();
    hover_ = viewRect_.contains(cursor_);
    if (dragging_) {
        const QPoint d = cursor_ - start_;
        if (std::abs(d.x()) > kClickSlop || std::abs(d.y()) > kClickSlop) {
            sel_ = clampToView(QRect(start_, cursor_));
        }
    }
    update();
}

void CaptureOverlay::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton || !dragging_) {
        return;
    }
    dragging_ = false;
    const QPoint end = e->position().toPoint();
    const QPoint d = end - start_;
    if (std::abs(d.x()) <= kClickSlop && std::abs(d.y()) <= kClickSlop) {
        if (viewRect_.contains(start_)) {
            emit colorPicked(start_);
        }
        return;
    }
    sel_ = clampToView(QRect(start_, end));
    update();
    if (sel_.width() >= 4 && sel_.height() >= 4) {
        emit regionSelected(sel_);
    }
}

bool CaptureOverlay::event(QEvent* e)
{
    // Esc va Enter oynaning umumiy tugmalariga emas, shu qatlamga tegishli.
    if (e->type() == QEvent::ShortcutOverride) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Escape || k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            e->accept();
            return true;
        }
    }
    return QWidget::event(e);
}

void CaptureOverlay::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape) {
        emit canceled();
        return;
    }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        sel_ = viewRect_;
        update();
        emit regionSelected(sel_);
        return;
    }
    QWidget::keyPressEvent(e);
}

} // namespace robin
