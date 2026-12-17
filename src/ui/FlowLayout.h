// FlowLayout — oddiy oqim joylashuvi: elementlar sig'masa keyingi qatorga o'tadi
// (balandlik kenglikka qarab hisoblanadi). Tahrir paneli va lug'at «chip»lari uchun.
#pragma once

#include <QAbstractButton>
#include <QFontMetrics>
#include <QLayout>
#include <QList>
#include <QWidget>

#include <algorithm>

namespace robin {

// Oddiy oqim joylashuvi: elementlar sig'masa keyingi qatorga o'tadi.
class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent) : QLayout(parent) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override
    {
        while (QLayoutItem* it = takeAt(0)) {
            delete it;
        }
    }
    void addItem(QLayoutItem* item) override { items_.append(item); }
    int count() const override { return items_.size(); }
    QLayoutItem* itemAt(int i) const override { return items_.value(i); }
    QLayoutItem* takeAt(int i) override { return (i >= 0 && i < items_.size()) ? items_.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return place(QRect(0, 0, w, 0), false); }
    void setGeometry(const QRect& r) override
    {
        QLayout::setGeometry(r);
        place(r, true);
    }
    QSize sizeHint() const override { return minimumSize(); }
    // C16: eng kichik kenglik — elementning to'liq kengligi emas, kichik «qisqartiriladigan» kenglik.
    // Aks holda bitta uzun so'z butun panelni kengaytirib yuboradi yoki chegaradan chiqadi.
    QSize minimumSize() const override
    {
        QSize s;
        for (QLayoutItem* it : items_) {
            const QSize m = it->minimumSize();
            s = s.expandedTo(QSize(std::min(m.width(), kMinItemWidth), m.height()));
        }
        return s;
    }
    static constexpr int kMinItemWidth = 72;
    static constexpr const char* kFullTextProp = "robinFullText";

private:
    int place(const QRect& r, bool apply) const
    {
        const int gap = 6;
        int x = r.x(), y = r.y(), line = 0;
        for (QLayoutItem* it : items_) {
            if (it->widget() && !it->widget()->isVisibleTo(parentWidget())) {
                continue;
            }
            QSize sz = naturalSize(it);
            // C16: element qator kengligidan katta bo'lsa, qatorga sig'adigan qilib cheklanadi.
            if (r.width() > 0) {
                sz.setWidth(std::max(1, std::min(sz.width(), r.width())));
            }
            if (x > r.x() && x + sz.width() > r.right() + 1) {
                x = r.x();
                y += line + gap;
                line = 0;
            }
            if (apply) {
                fitText(it, sz.width());
                it->setGeometry(QRect(QPoint(x, y), sz));
            }
            x += sz.width() + gap;
            line = std::max(line, sz.height());
        }
        return y + line - r.y();
    }
    // Tugmaning to'liq matni. Dastur matnni o'zi almashtirgan bo'lsa (biz qo'ygan qisqasidan farqli),
    // yangi matn to'liq matn hisoblanadi.
    static QString fullText(const QAbstractButton* b)
    {
        const QString shown = b->property(kShownProp).toString();
        if (!shown.isNull() && shown == b->text()) {
            return b->property(kFullTextProp).toString();
        }
        return b->text();
    }
    // Tugmaning to'liq matni bo'yicha tabiiy o'lchami (matn qisqartirilgan bo'lsa ham).
    static QSize naturalSize(QLayoutItem* it)
    {
        QSize sz = it->sizeHint();
        if (auto* b = qobject_cast<QAbstractButton*>(it->widget())) {
            const QString full = fullText(b);
            if (full != b->text()) {
                const QFontMetrics fm(b->font());
                sz.rwidth() += fm.horizontalAdvance(full) - fm.horizontalAdvance(b->text());
            }
        }
        return sz;
    }
    // Sig'magan tugma matnini «…» bilan qisqartiradi; to'liq nomi maslahatda va o'qib berishda qoladi.
    static void fitText(QLayoutItem* it, int width)
    {
        auto* b = qobject_cast<QAbstractButton*>(it->widget());
        if (!b) {
            return;
        }
        const QString full = fullText(b);
        const QSize natural = naturalSize(it);
        QString shown = full;
        if (natural.width() > width) {
            const QFontMetrics fm(b->font());
            const int chrome = natural.width() - fm.horizontalAdvance(full);
            shown = fm.elidedText(full, Qt::ElideRight,
                                  std::max(fm.horizontalAdvance(QStringLiteral("W…")), width - chrome));
        }
        // Maslahat: qisqartirilganda to'liq nom birinchi qatorda, asl maslahat ostida.
        QString base = b->property(kBaseTipProp).toString();
        if (b->property(kBaseTipProp).isNull()) {
            base = b->toolTip();
        } else if (b->toolTip() != b->property(kTipProp).toString()) {
            base = b->toolTip(); // dastur maslahatni o'zi almashtirgan
        }
        QString tip = base;
        if (shown != full) {
            tip = base.isEmpty() || base == full ? full : full + QStringLiteral("\n") + base;
            if (b->accessibleName().isEmpty()) {
                b->setAccessibleName(full);
            }
        }
        b->setProperty(kBaseTipProp, base.isNull() ? QString(QStringLiteral("")) : base);
        b->setProperty(kTipProp, tip);
        if (b->toolTip() != tip) {
            b->setToolTip(tip);
        }
        b->setProperty(kFullTextProp, full);
        b->setProperty(kShownProp, shown);
        if (b->text() != shown) {
            b->setText(shown);
        }
    }
    static constexpr const char* kShownProp = "robinShownText";
    static constexpr const char* kBaseTipProp = "robinBaseTip";
    static constexpr const char* kTipProp = "robinTip";
    QList<QLayoutItem*> items_;
};

} // namespace robin
