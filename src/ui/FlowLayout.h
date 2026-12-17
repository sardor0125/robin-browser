// FlowLayout — oddiy oqim joylashuvi: elementlar sig'masa keyingi qatorga o'tadi
// (balandlik kenglikka qarab hisoblanadi). Tahrir paneli va lug'at «chip»lari uchun.
#pragma once

#include <QLayout>
#include <QList>
#include <QWidget>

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
    QSize minimumSize() const override
    {
        QSize s;
        for (QLayoutItem* it : items_) {
            s = s.expandedTo(it->minimumSize());
        }
        return s;
    }

private:
    int place(const QRect& r, bool apply) const
    {
        const int gap = 6;
        int x = r.x(), y = r.y(), line = 0;
        for (QLayoutItem* it : items_) {
            if (it->widget() && !it->widget()->isVisibleTo(parentWidget())) {
                continue;
            }
            const QSize sz = it->sizeHint();
            if (x > r.x() && x + sz.width() > r.right() + 1) {
                x = r.x();
                y += line + gap;
                line = 0;
            }
            if (apply) {
                it->setGeometry(QRect(QPoint(x, y), sz));
            }
            x += sz.width() + gap;
            line = std::max(line, sz.height());
        }
        return y + line - r.y();
    }
    QList<QLayoutItem*> items_;
};

} // namespace robin
