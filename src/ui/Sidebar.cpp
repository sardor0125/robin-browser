#include "Sidebar.h"

#include "Icons.h"
#include "Theme.h"

#include <QAccessible>
#include <QApplication>
#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace robin {

// ------------------------------------------------------------------ TabList

TabList::TabList(QWidget* parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Ochiq varaqlar"));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    // Aylanuvchi belgi har kadrda emas, sekundiga ~10 marta yangilanadi:
    // har yangilanish butun oynani qayta yig'ishga sabab bo'ladi (veb ko'rinish ustida).
    spinner_ = new QTimer(this);
    spinner_->setInterval(100);
    connect(spinner_, &QTimer::timeout, this, [this] {
        spin_ = std::fmod(spin_ + 36.0, 360.0);
        for (int i = 0; i < rows_.size(); ++i) {
            if (rows_[i].loading) {
                update(rowRect(i));
            }
        }
    });
}

int TabList::rowHeight() const { return 42; }

QSize TabList::sizeHint() const
{
    return {collapsed_ ? 40 : 200, std::max(1, int(rows_.size())) * (rowHeight() + 4)};
}

namespace {
bool sameRow(const TabRow& a, const TabRow& b)
{
    return a.title == b.title && a.url == b.url && a.icon.cacheKey() == b.icon.cacheKey() && a.loading == b.loading
        && a.audible == b.audible && a.muted == b.muted && a.pinned == b.pinned && a.dormant == b.dormant
        && a.group == b.group;
}
} // namespace

QColor TabList::groupColor(const QString& group)
{
    static const QColor ranglar[] = {QColor("#4F8BFF"), QColor("#22B07D"), QColor("#F2A33A"),
                                     QColor("#E0558A"), QColor("#9B6BFF"), QColor("#19A7B8")};
    quint32 h = 0;
    for (const QChar c : group) {
        h = h * 31 + c.unicode();
    }
    return ranglar[h % 6];
}

void TabList::setRows(const QList<TabRow>& rows, int current)
{
    // Yuklanish paytida bu juda tez-tez chaqiriladi: hech narsa o'zgarmagan bo'lsa qayta chizmaymiz.
    if (current == current_ && rows.size() == rows_.size()) {
        bool same = true;
        for (int i = 0; same && i < rows.size(); ++i) {
            same = sameRow(rows[i], rows_[i]);
        }
        if (same) {
            return;
        }
    }
    rows_ = rows;
    current_ = current;
    if (focusRow_ >= rows_.size()) {
        focusRow_ = rows_.size() - 1;
    }
    bool anyLoading = false;
    for (const auto& r : rows_) {
        anyLoading = anyLoading || r.loading;
    }
    if (anyLoading && Theme::instance().duration() > 0) {
        if (!spinner_->isActive()) {
            spinner_->start();
        }
    } else {
        spinner_->stop();
    }
    setFixedHeight(sizeHint().height());
    update();
}

void TabList::setCollapsed(bool on)
{
    collapsed_ = on;
    update();
}

QRect TabList::rowRect(int i) const
{
    return QRect(0, i * (rowHeight() + 4), width(), rowHeight());
}

int TabList::rowAt(const QPoint& p) const
{
    if (p.y() < 0) {
        return -1;
    }
    const int i = p.y() / (rowHeight() + 4);
    if (i >= rows_.size() || !rowRect(i).contains(p)) {
        return -1;
    }
    return i;
}

QRect TabList::closeRect(int i) const
{
    if (collapsed_) {
        return {};
    }
    const QRect r = rowRect(i);
    return QRect(r.right() - 32, r.top() + 6, 28, 28);
}

QRect TabList::audioRect(int i) const
{
    if (collapsed_) {
        return {};
    }
    const QRect r = rowRect(i);
    return QRect(r.right() - 60, r.top() + 8, 24, 24);
}

void TabList::paintEvent(QPaintEvent*)
{
    const Palette& pal = Theme::instance().palette();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QFont base = Theme::instance().uiFont(15);
    for (int i = 0; i < rows_.size(); ++i) {
        const TabRow& row = rows_[i];
        const QRect r = rowRect(i);
        const bool active = i == current_;
        const bool hovered = i == hover_;
        if (active) {
            p.setPen(Qt::NoPen);
            p.setBrush(pal.faolVaraq);
            p.drawRoundedRect(QRectF(r), 11, 11);
        } else if (hovered) {
            p.setPen(Qt::NoPen);
            p.setBrush(pal.uchinchiSirt);
            p.drawRoundedRect(QRectF(r), 11, 11);
        }
        if (!row.group.isEmpty()) {
            // Guruh chizig'i: qo'shni varaqlar bir guruhda bo'lsa, chiziq ular orasida uzilmaydi.
            const bool oldingi = i > 0 && rows_[i - 1].group == row.group;
            const bool keyingi = i + 1 < rows_.size() && rows_[i + 1].group == row.group;
            const qreal top = oldingi ? r.top() - 4 : r.top() + 7;
            const qreal bottom = keyingi ? r.bottom() + 5 : r.bottom() - 6;
            p.setPen(Qt::NoPen);
            p.setBrush(groupColor(row.group));
            p.drawRoundedRect(QRectF(r.left() + 2, top, 3.5, bottom - top), 1.75, 1.75);
        }
        if (hasFocus() && i == focusRow_) {
            p.setPen(QPen(active ? pal.faolVaraqMatn : pal.urgu, 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(r).adjusted(1, 1, -1, -1), 10, 10);
        }
        const QColor matn = active ? pal.faolVaraqMatn : pal.matn;
        const QRect iconR = collapsed_ ? QRect(r.center().x() - 9, r.center().y() - 9, 18, 18)
                                       : QRect(r.left() + 12, r.center().y() - 9, 18, 18);
        if (row.loading) {
            // Yupqa yuklanish halqasi Robin qanoti rangida.
            p.setPen(QPen(pal.iliq, 2, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            const int start = static_cast<int>(-spin_ * 16);
            p.drawArc(QRectF(iconR).adjusted(1.5, 1.5, -1.5, -1.5), start, 100 * 16);
        } else {
            const QIcon ic = row.icon.isNull() ? Icons::get(Ic::Globe, matn) : row.icon;
            if (row.dormant) {
                p.setOpacity(0.6);
            }
            ic.paint(&p, iconR);
            p.setOpacity(1.0);
        }
        if (collapsed_) {
            if (row.audible || row.muted) {
                // Kichik nuqta: ovoz bor.
                p.setPen(Qt::NoPen);
                p.setBrush(row.muted ? pal.yordamchiMatn : pal.iliq);
                p.drawEllipse(QPointF(r.center().x() + 11, r.center().y() - 11), 3.5, 3.5);
            }
            continue;
        }
        int right = r.right() - 8;
        const bool showClose = (active || hovered) && !row.pinned;
        if (showClose) {
            right = closeRect(i).left() - 2;
            const QRect cr = closeRect(i);
            Icons::get(Ic::Close, matn).paint(&p, cr.adjusted(6, 6, -6, -6));
        } else if (row.pinned) {
            const QRect pr(r.right() - 28, r.center().y() - 8, 16, 16);
            Icons::get(Ic::Pin, active ? matn : pal.yordamchiMatn).paint(&p, pr);
            right = pr.left() - 6;
        }
        if (row.audible || row.muted) {
            const QRect ar = audioRect(i);
            Icons::get(row.muted ? Ic::SpeakerMuted : Ic::Speaker, active ? matn : pal.yordamchiMatn)
                .paint(&p, ar.adjusted(3, 3, -3, -3));
            right = ar.left() - 2;
        }
        QFont f = base;
        if (active) {
            f.setWeight(QFont::DemiBold);
        }
        p.setFont(f);
        p.setPen(row.dormant && !active ? pal.yordamchiMatn : matn);
        const QRect tr(iconR.right() + 10, r.top(), right - iconR.right() - 12, r.height());
        p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(row.title, Qt::ElideRight, tr.width()));
    }
    if (dragging_ && dragTarget_ >= 0) {
        const int y = dragTarget_ * (rowHeight() + 4) - 2;
        p.setPen(QPen(pal.urgu, 2));
        p.drawLine(4, y, width() - 4, y);
    }
}

void TabList::mousePressEvent(QMouseEvent* e)
{
    const int i = rowAt(e->pos());
    pressRow_ = i;
    pressPos_ = e->pos();
    dragging_ = false;
    if (i < 0) {
        return;
    }
    if (e->button() == Qt::MiddleButton) {
        emit closeRequested(i);
        pressRow_ = -1;
        return;
    }
    if (e->button() == Qt::LeftButton) {
        if (closeRect(i).contains(e->pos()) && !rows_[i].pinned && (i == current_ || i == hover_)) {
            emit closeRequested(i);
            pressRow_ = -1;
            return;
        }
        if ((rows_[i].audible || rows_[i].muted) && audioRect(i).contains(e->pos())) {
            emit muteToggled(i);
            pressRow_ = -1;
            return;
        }
        focusRow_ = i;
        emit activated(i);
    }
}

void TabList::mouseMoveEvent(QMouseEvent* e)
{
    const int h = rowAt(e->pos());
    if (h != hover_) {
        hover_ = h;
        update();
    }
    if (pressRow_ >= 0 && (e->buttons() & Qt::LeftButton)) {
        if (!dragging_ && (e->pos() - pressPos_).manhattanLength() > QApplication::startDragDistance()) {
            dragging_ = true;
        }
        if (dragging_) {
            const int t = std::clamp((e->pos().y() + (rowHeight() + 4) / 2) / (rowHeight() + 4), 0, int(rows_.size()));
            if (t != dragTarget_) {
                dragTarget_ = t;
                update();
            }
        }
    }
}

void TabList::mouseReleaseEvent(QMouseEvent*)
{
    if (dragging_ && pressRow_ >= 0 && dragTarget_ >= 0) {
        int to = dragTarget_ > pressRow_ ? dragTarget_ - 1 : dragTarget_;
        if (to != pressRow_) {
            emit moveRequested(pressRow_, to);
        }
    }
    dragging_ = false;
    dragTarget_ = -1;
    pressRow_ = -1;
    update();
}

void TabList::leaveEvent(QEvent*)
{
    hover_ = -1;
    update();
}

void TabList::contextMenuEvent(QContextMenuEvent* e)
{
    const int i = e->reason() == QContextMenuEvent::Keyboard ? focusRow_ : rowAt(e->pos());
    if (i >= 0) {
        const QPoint gp = e->reason() == QContextMenuEvent::Keyboard ? mapToGlobal(rowRect(i).center()) : e->globalPos();
        emit contextMenuRequested(i, gp);
    }
}

void TabList::keyPressEvent(QKeyEvent* e)
{
    if (rows_.isEmpty()) {
        QWidget::keyPressEvent(e);
        return;
    }
    if (focusRow_ < 0) {
        focusRow_ = std::max(0, current_);
    }
    const int sahifa = std::max(1, (parentWidget() ? parentWidget()->height() : height()) / std::max(1, rowHeight()) - 1);
    switch (e->key()) {
    case Qt::Key_Up:
        moveFocus(focusRow_ - 1);
        return;
    case Qt::Key_Down:
        moveFocus(focusRow_ + 1);
        return;
    case Qt::Key_Home:
        moveFocus(0);
        return;
    case Qt::Key_End:
        moveFocus(int(rows_.size()) - 1);
        return;
    case Qt::Key_PageUp:
        moveFocus(focusRow_ - sahifa);
        return;
    case Qt::Key_PageDown:
        moveFocus(focusRow_ + sahifa);
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        emit activated(focusRow_);
        return;
    case Qt::Key_Delete:
        emit closeRequested(focusRow_);
        return;
    default:
        QWidget::keyPressEvent(e);
    }
}

bool TabList::event(QEvent* e)
{
    if (e->type() == QEvent::ToolTip) {
        auto* he = static_cast<QHelpEvent*>(e);
        const int i = rowAt(he->pos());
        if (i >= 0) {
            QString t = rows_[i].title;
            if (!rows_[i].url.isEmpty() && rows_[i].url != rows_[i].title) {
                t += QLatin1Char('\n') + rows_[i].url;
            }
            if (!rows_[i].group.isEmpty()) {
                t += QLatin1Char('\n') + tr("Guruh: %1").arg(rows_[i].group);
            }
            if (rows_[i].muted) {
                t += QLatin1Char('\n') + tr("Ovoz o'chirilgan");
            } else if (rows_[i].audible) {
                t += QLatin1Char('\n') + tr("Ovoz chiqaryapti");
            }
            QToolTip::showText(he->globalPos(), t, this, rowRect(i));
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(e);
}

void TabList::focusInEvent(QFocusEvent* e)
{
    if (focusRow_ < 0) {
        focusRow_ = std::max(0, current_);
    }
    QWidget::focusInEvent(e);
    update();
    if (focusRow_ >= 0 && focusRow_ < rows_.size()) {
        emit focusRowChanged(focusRow_);
        announceFocus();
    }
}

void TabList::moveFocus(int row)
{
    if (rows_.isEmpty()) {
        return;
    }
    const int yangi = std::clamp(row, 0, int(rows_.size()) - 1);
    if (yangi == focusRow_) {
        return;
    }
    focusRow_ = yangi;
    update();
    emit focusRowChanged(focusRow_);
    announceFocus();
}

void TabList::announceFocus()
{
    if (focusRow_ < 0 || focusRow_ >= rows_.size()) {
        return;
    }
    const TabRow& r = rows_[focusRow_];
    QStringList holat;
    if (focusRow_ == current_) {
        holat << tr("ochiq");
    }
    if (r.pinned) {
        holat << tr("mahkamlangan");
    }
    if (r.muted) {
        holat << tr("ovozsiz");
    } else if (r.audible) {
        holat << tr("ovoz chiqaryapti");
    }
    if (r.dormant) {
        holat << tr("uxlab turibdi");
    }
    if (!r.group.isEmpty()) {
        holat << tr("«%1» guruhida").arg(r.group);
    }
    QString matn = tr("Varaq %1 / %2: %3").arg(focusRow_ + 1).arg(rows_.size()).arg(r.title.isEmpty() ? r.url : r.title);
    if (!holat.isEmpty()) {
        matn += QStringLiteral(" (") + holat.join(QStringLiteral(", ")) + QLatin1Char(')');
    }
    setAccessibleDescription(matn);
    QAccessibleEvent ev(this, QAccessible::DescriptionChanged);
    QAccessible::updateAccessibility(&ev);
}

void TabList::focusOutEvent(QFocusEvent* e)
{
    QWidget::focusOutEvent(e);
    update();
}

// ------------------------------------------------------------------ Sidebar

Sidebar::Sidebar(bool maxfiy, QWidget* parent)
    : QWidget(parent), maxfiy_(maxfiy)
{
    setObjectName(QStringLiteral("Sidebar"));
    setAttribute(Qt::WA_StyledBackground);
    setFixedWidth(kKeng);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 12, 12, 12);
    lay->setSpacing(8);

    auto* head = new QHBoxLayout();
    head->setSpacing(10);
    logo_ = new QLabel(this);
    logo_->setFixedSize(32, 32);
    logo_->setAccessibleName(QStringLiteral("Robin"));
    name_ = new QLabel(QStringLiteral("Robin"), this);
    name_->setFont(Theme::instance().uiFont(18, QFont::DemiBold));
    collapse_ = new QToolButton(this);
    collapse_->setFixedSize(32, 32);
    collapse_->setIconSize(QSize(20, 20));
    collapse_->setAutoRaise(true);
    collapse_->setCursor(Qt::PointingHandCursor);
    connect(collapse_, &QToolButton::clicked, this, [this] { setCollapsed(!collapsed_); });
    head->addWidget(logo_);
    head->addWidget(name_);
    head->addStretch(1);
    head->addWidget(collapse_);
    lay->addLayout(head);
    if (maxfiy_) {
        badge_ = new QLabel(tr("Maxfiy oyna"), this);
        badge_->setObjectName(QStringLiteral("PrivateBadge"));
        badge_->setAlignment(Qt::AlignCenter);
        badge_->setFixedHeight(24);
        lay->addWidget(badge_);
    }
    lay->addSpacing(6);

    newTab_ = new QPushButton(tr("Yangi varaq"), this);
    newTab_->setObjectName(QStringLiteral("NewTabButton"));
    newTab_->setFixedHeight(40);
    newTab_->setIconSize(QSize(18, 18));
    newTab_->setCursor(Qt::PointingHandCursor);
    newTab_->setToolTip(tr("Yangi varaq (Ctrl+T)"));
    newTab_->setAccessibleName(tr("Yangi varaq"));
    connect(newTab_, &QPushButton::clicked, this, &Sidebar::newTabRequested);
    lay->addWidget(newTab_);
    lay->addSpacing(4);

    scroll_ = new QScrollArea(this);
    scroll_->setObjectName(QStringLiteral("TabScroll"));
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setWidgetResizable(true);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* holder = new QWidget(scroll_);
    holder->setObjectName(QStringLiteral("TabHolder"));
    auto* hl = new QVBoxLayout(holder);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(0);
    list_ = new TabList(holder);
    connect(list_, &TabList::focusRowChanged, this, &Sidebar::ensureVisible);
    hl->addWidget(list_);
    hl->addStretch(1);
    scroll_->setWidget(holder);
    lay->addWidget(scroll_, 1);

    divider_ = new QWidget(this);
    divider_->setObjectName(QStringLiteral("Divider"));
    divider_->setFixedHeight(1);
    lay->addWidget(divider_);

    const struct {
        const char* key;
        const char* label;
        const char* shortcut;
    } navs[] = {
        {"history", QT_TR_NOOP("Tarix"), "Ctrl+H"},
        {"memory", QT_TR_NOOP("Xotira"), "Ctrl+Shift+M"},
        {"dictionary", QT_TR_NOOP("Lug'at"), "Ctrl+Shift+U"},
        {"bookmarks", QT_TR_NOOP("Xatcho'plar"), "Ctrl+Shift+O"},
        {"downloads", QT_TR_NOOP("Yuklamalar"), "Ctrl+J"},
        {"settings", QT_TR_NOOP("Sozlamalar"), ""},
    };
    for (const auto& n : navs) {
        auto* b = new QPushButton(tr(n.label), this);
        b->setObjectName(QStringLiteral("NavButton"));
        b->setCheckable(true);
        b->setFixedHeight(40);
        b->setIconSize(QSize(20, 20));
        b->setCursor(Qt::PointingHandCursor);
        b->setAccessibleName(tr(n.label));
        const QString sc = QString::fromLatin1(n.shortcut);
        b->setToolTip(sc.isEmpty() ? tr(n.label) : QStringLiteral("%1 (%2)").arg(tr(n.label), sc));
        const QString key = QString::fromLatin1(n.key);
        connect(b, &QPushButton::clicked, this, [this, key] { emit panelRequested(key); });
        lay->addWidget(b);
        nav_.append({key, b});
    }

    connect(&Theme::instance(), &Theme::changed, this, &Sidebar::restyle);
    restyle();
    applyCollapsedLayout();
}

void Sidebar::restyle()
{
    const Palette& pal = Theme::instance().palette();
    logo_->setPixmap(Icons::logo(32, devicePixelRatioF()));
    collapse_->setIcon(Icons::get(collapsed_ ? Ic::SidebarExpand : Ic::SidebarCollapse, pal.yordamchiMatn, pal.matn));
    newTab_->setIcon(Icons::get(Ic::Plus, pal.matn));
    const Ic icons[] = {Ic::History, Ic::Memory, Ic::Dictionary, Ic::Bookmark, Ic::Download, Ic::Settings};
    for (int i = 0; i < nav_.size(); ++i) {
        nav_[i].second->setIcon(Icons::get(icons[i], pal.yordamchiMatn, pal.matn));
    }
    divider_->setStyleSheet(QStringLiteral("background: %1;").arg(pal.chegara.name()));
    if (badge_) {
        badge_->setStyleSheet(QStringLiteral("background: rgba(181,140,255,40); color: %1; border: 1px solid rgba(181,140,255,110);"
                                             "border-radius: 8px; font-size: 12px; font-weight: 600;")
                                  .arg(pal.qorongi ? QStringLiteral("#D9C6FF") : QStringLiteral("#5B2DB3")));
    }
    list_->update();
}

void Sidebar::setCollapsed(bool on, bool animate)
{
    if (on == collapsed_ && anim_ == nullptr) {
        return;
    }
    collapsed_ = on;
    const int target = on ? kTor : kKeng;
    const int dur = animate ? Theme::instance().duration(160) : 0;
    if (anim_) {
        anim_->stop();
        anim_->deleteLater();
        anim_ = nullptr;
    }
    if (dur <= 0) {
        setFixedWidth(target);
        applyCollapsedLayout();
    } else {
        if (!on) {
            applyCollapsedLayout();   // kengayishda matnlar avval qaytadi, kesiladi
        }
        anim_ = new QPropertyAnimation(this, "minimumWidth", this);
        auto* a = anim_;
        a->setDuration(dur);
        a->setStartValue(width());
        a->setEndValue(target);
        a->setEasingCurve(QEasingCurve::OutCubic);
        connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { setMaximumWidth(v.toInt()); });
        connect(a, &QAbstractAnimation::finished, this, [this, target, on] {
            setFixedWidth(target);
            if (on) {
                applyCollapsedLayout();
            }
            anim_->deleteLater();
            anim_ = nullptr;
        });
        if (on) {
            // Yig'ilishda matn darhol yashiriladi — yarim kesilgan so'z ko'rinmasin.
            applyCollapsedLayout();
        }
        a->start();
    }
    restyle();
    emit collapsedChanged(on);
}

void Sidebar::applyCollapsedLayout()
{
    const bool c = collapsed_;
    auto* lay = static_cast<QVBoxLayout*>(layout());
    lay->setContentsMargins(c ? 8 : 12, 12, c ? 8 : 12, 12);
    logo_->setVisible(!c);
    name_->setVisible(!c);
    if (badge_) {
        badge_->setText(c ? QString() : tr("Maxfiy oyna"));
        badge_->setFixedHeight(c ? 6 : 24);
    }
    collapse_->setToolTip(c ? tr("Yon panelni ochish") : tr("Yon panelni yig'ish"));
    collapse_->setAccessibleName(collapse_->toolTip());
    newTab_->setText(c ? QString() : tr("Yangi varaq"));
    newTab_->setStyleSheet(c ? QStringLiteral("padding: 0;") : QString());
    for (const auto& [key, b] : nav_) {
        b->setText(c ? QString() : b->accessibleName());
        b->setStyleSheet(c ? QStringLiteral("padding: 0; text-align: center;") : QString());
    }
    list_->setCollapsed(c);
    restyle();
}

void Sidebar::setActivePanel(const QString& panel)
{
    for (const auto& [key, b] : nav_) {
        b->setChecked(key == panel);
    }
}

void Sidebar::ensureVisible(int index)
{
    if (index >= 0 && index < list_->rowCount()) {
        if (QWidget* holder = scroll_->widget(); holder && holder->layout()) {
            holder->layout()->activate();   // yangi qator qo'shilgan bo'lsa, balandlik hozir yangilansin
        }
        const QRect r = list_->rowRect(index);
        const QPoint c = list_->mapTo(scroll_->widget(), r.center());   // qator koordinatasi — ro'yxat ichida
        scroll_->ensureVisible(c.x(), c.y(), 0, r.height() / 2 + 6);
    }
}

void Sidebar::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
}

} // namespace robin
