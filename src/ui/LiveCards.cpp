#include "LiveCards.h"

#include "Notice.h"

#include <algorithm>

#include "Icons.h"
#include "LiveChecker.h"
#include "LiveDialog.h"
#include "LiveRules.h"
#include "Settings.h"
#include "Theme.h"

#include <QContextMenuEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QToolButton>
#include <QVBoxLayout>

#include <cmath>

namespace robin {

namespace {

constexpr int kCardWidth = 236;
constexpr int kColumns = 4;
constexpr int kMaxCards = 8;
constexpr int kManualGapSec = 60;

QString signedNumber(double v)
{
    QLocale l(QLocale::Uzbek, QLocale::Uzbekistan);
    const bool whole = std::abs(v - std::round(v)) < 1e-9;
    const QString s = l.toString(std::abs(v), 'f', whole ? 0 : 2);
    return (v > 0 ? QStringLiteral("+") : v < 0 ? QStringLiteral("−") : QString()) + s;
}

} // namespace

bool liveIsStale(const LiveItem& item, const QDateTime& now)
{
    if (!item.valueAt.isValid()) {
        return true;
    }
    const qint64 limit = std::max<qint64>(3600, qint64(item.intervalMin) * 60 * 2);
    return item.valueAt.secsTo(now) > limit;
}

QString liveDiffText(const LiveItem& item)
{
    if (item.prevValue.isEmpty() || !item.changedAt.isValid()) {
        return {};
    }
    if (item.kind == LiveKind::Son) {
        const auto a = liveNumber(item, item.prevValue);
        const auto b = liveNumber(item, item.value);
        if (a && b) {
            const double d = *b - *a;
            QString t = (d > 0 ? QStringLiteral("▲ ") : d < 0 ? QStringLiteral("▼ ") : QString()) + signedNumber(d);
            if (const auto p = live::percentChange(*a, *b)) {
                QLocale l(QLocale::Uzbek, QLocale::Uzbekistan);
                t += QStringLiteral(" (%1%2%)").arg(*p > 0 ? QStringLiteral("+") : QString(), l.toString(*p, 'f', 1));
            }
            return QObject::tr("%1 · %2 da o'zgardi").arg(t, liveTimeText(item.changedAt));
        }
    }
    if (item.kind == LiveKind::Jadval) {
        return QObject::tr("Jadval %1 da o'zgardi").arg(liveTimeText(item.changedAt));
    }
    QString prev = item.prevValue.simplified();
    if (prev.size() > 40) {
        prev = prev.left(39) + QStringLiteral("…");
    }
    return QObject::tr("Oldin: %1 · %2 da o'zgardi").arg(prev, liveTimeText(item.changedAt));
}

// ------------------------------------------------------------------

LiveCard::LiveCard(const LiveItem& item, QWidget* parent)
    : QFrame(parent), item_(item)
{
    setObjectName(QStringLiteral("LiveCard"));
    setCursor(Qt::PointingHandCursor);
    setFixedWidth(kCardWidth);
    setMinimumHeight(118);
    setToolTip(tr("%1\nBosing — manbani ochish. O'ng tugma — sozlash.").arg(item_.url));
    setAccessibleName(item_.title);

    const Palette& pal = Theme::instance().palette();
    const QDateTime now = QDateTime::currentDateTime();
    stale_ = item_.status == LiveStatus::Xato || liveIsStale(item_, now);

    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(14, 10, 8, 10);
    v->setSpacing(4);
    auto* top = new QHBoxLayout();
    top->setSpacing(4);
    title_ = new QLabel(this);
    title_->setObjectName(QStringLiteral("LiveTitle"));
    title_->setTextFormat(Qt::PlainText);
    title_->setText(title_->fontMetrics().elidedText(item_.title, Qt::ElideRight, kCardWidth - 60));
    more_ = new QToolButton(this);
    more_->setObjectName(QStringLiteral("LiveMore"));
    more_->setIcon(Icons::get(Ic::More, pal.yordamchiMatn));
    more_->setAutoRaise(true);
    more_->setFixedSize(26, 26);
    more_->setToolTip(tr("Amallar"));
    more_->setAccessibleName(tr("Jonli qiymat amallari"));
    connect(more_, &QToolButton::clicked, this, [this] { showMenu(more_->mapToGlobal(QPoint(0, more_->height()))); });
    top->addWidget(title_, 1);
    top->addWidget(more_);
    v->addLayout(top);

    value_ = new QLabel(this);
    value_->setObjectName(QStringLiteral("LiveValue"));
    value_->setTextFormat(Qt::PlainText);
    value_->setWordWrap(true);
    QString val = livePreviewText(item_, 3);
    if (val.isEmpty()) {
        val = item_.status == LiveStatus::Xato ? tr("Qiymat hali olinmadi") : QStringLiteral("—");
    }
    if (val.size() > 140) {
        val = val.left(139) + QStringLiteral("…");
    }
    value_->setText(val);
    v->addWidget(value_);

    diff_ = new QLabel(liveDiffText(item_), this);
    diff_->setObjectName(QStringLiteral("LiveDiff"));
    diff_->setTextFormat(Qt::PlainText);
    diff_->setWordWrap(true);
    diff_->setVisible(!diff_->text().isEmpty());
    v->addWidget(diff_);

    meta_ = new QLabel(this);
    meta_->setObjectName(QStringLiteral("LiveMeta"));
    meta_->setTextFormat(Qt::PlainText);
    meta_->setWordWrap(true);
    QString meta;
    if (item_.status == LiveStatus::Xato) {
        meta = tr("Tekshirib bo'lmadi: %1").arg(item_.error);
        if (item_.valueAt.isValid()) {
            meta += QLatin1Char(' ') + tr("Ko'rsatilgan qiymat %1 holatiga.").arg(liveTimeText(item_.valueAt));
        }
    } else if (stale_) {
        meta = tr("Eski ma'lumot: oxirgi marta %1 da olingan.").arg(liveTimeText(item_.valueAt));
    } else {
        meta = tr("Yangilandi %1 · %2").arg(liveTimeText(item_.valueAt), liveIntervalText(item_.intervalMin));
    }
    if (Settings::instance().livePaused()) {
        meta += QLatin1Char(' ') + tr("(tekshiruv to'xtatilgan)");
    }
    meta_->setText(meta);
    v->addWidget(meta_);
    v->addStretch(1);

    const bool d = pal.qorongi;
    QString bg = d ? QStringLiteral("rgba(23,29,44,0.88)") : QStringLiteral("rgba(255,255,255,0.94)");
    QString border = stale_ ? pal.iliq.name() : (d ? QStringLiteral("#3A4560") : pal.chegara.name());
    QString fg = d ? QStringLiteral("#F4F7FF") : pal.matn.name();
    QString sub = d ? QStringLiteral("#AAB4C8") : pal.yordamchiMatn.name();
    if (!Theme::instance().isOriginal()) {
        // Boshqa dizaynlarda kartalar yangi varaqdagi tezkor havolalar bilan bir xil.
        const NtpLook& n = Theme::instance().ntp();
        QColor k = n.kartaFon;
        k.setAlpha(std::max(k.alpha(), 230));
        bg = QStringLiteral("rgba(%1,%2,%3,%4)").arg(k.red()).arg(k.green()).arg(k.blue()).arg(k.alpha());
        border = stale_ ? pal.iliq.name() : n.kartaChegara.name(QColor::HexArgb);
        fg = n.matn.name();
        sub = n.yordamchi.name();
    }
    QString diffColor = sub;
    if (item_.kind == LiveKind::Son && !item_.prevValue.isEmpty()) {
        const auto a = liveNumber(item_, item_.prevValue);
        const auto b = liveNumber(item_, item_.value);
        if (a && b && *b != *a) {
            diffColor = (*b > *a ? pal.muvaffaqiyat : pal.xato).name();
        }
    }
    setStyleSheet(QStringLiteral(
        "QFrame#LiveCard { background: %1; border: 1px solid %2; border-radius: 14px; }"
        "QLabel { background: transparent; border: none; }"
        "QLabel#LiveTitle { color: %4; font-size: 13px; }"
        "QLabel#LiveValue { color: %3; font-size: %7px; font-weight: 600; }"
        "QLabel#LiveDiff { color: %5; font-size: 12px; }"
        "QLabel#LiveMeta { color: %6; font-size: 12px; }")
                      .arg(bg, border, fg, sub, diffColor, stale_ ? pal.iliq.name() : sub)
                      .arg(item_.kind == LiveKind::Jadval ? 13 : 20));
}

QString LiveCard::valueText() const { return value_->text(); }
QString LiveCard::metaText() const { return meta_->text(); }

void LiveCard::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton && rect().contains(e->pos())) {
        emit openUrl(QUrl(item_.url));
        return;
    }
    QFrame::mouseReleaseEvent(e);
}

void LiveCard::contextMenuEvent(QContextMenuEvent* e)
{
    showMenu(e->globalPos());
}

void LiveCard::showMenu(const QPoint& globalPos)
{
    QMenu m(this);
    QAction* refresh = m.addAction(Icons::get(Ic::Reload), tr("Hozir yangilash"));
    const auto fresh = LiveStore::instance().item(item_.id);
    const bool recent = fresh && fresh->checkedAt.isValid()
                        && fresh->checkedAt.secsTo(QDateTime::currentDateTime()) < kManualGapSec;
    if (recent) {
        refresh->setEnabled(false);
        refresh->setText(tr("Hozir yangilash (1 daqiqadan keyin)"));
    }
    QAction* open = m.addAction(Icons::get(Ic::Globe), tr("Manbani ochish"));
    QAction* edit = m.addAction(Icons::get(Ic::Edit), tr("Sozlash…"));
    m.addSeparator();
    QAction* del = m.addAction(Icons::get(Ic::Trash), tr("Olib tashlash"));
    QAction* a = m.exec(globalPos);
    if (a == refresh) {
        LiveChecker::instance().checkNow(item_.id);
    } else if (a == open) {
        emit openUrl(QUrl(item_.url));
    } else if (a == edit && fresh) {
        auto* dlg = new LiveDialog(*fresh, window());
        dlg->open();
    } else if (a == del) {
        if (!LiveStore::instance().remove(item_.id) && !LiveStore::instance().lastError().isEmpty()) {
            notice::failed(window(), tr("Karta o'chirilmadi."), LiveStore::instance().lastError());
        }
    }
}

// ------------------------------------------------------------------

LiveBoard::LiveBoard(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("LiveBoard"));
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    heading_ = new QLabel(tr("Jonli bosh sahifa"), this);
    heading_->setObjectName(QStringLiteral("LiveHeading"));
    v->addWidget(heading_, 0, Qt::AlignHCenter);
    grid_ = new QWidget(this);
    gridLayout_ = new QGridLayout(grid_);
    gridLayout_->setContentsMargins(0, 0, 0, 0);
    gridLayout_->setSpacing(12);
    v->addWidget(grid_, 0, Qt::AlignHCenter);
    connect(&LiveStore::instance(), &LiveStore::changed, this, &LiveBoard::rebuild);
    connect(&Theme::instance(), &Theme::changed, this, &LiveBoard::rebuild);
    connect(&Settings::instance(), &Settings::changed, this, [this](const QString& key) {
        if (key.startsWith(QLatin1String("live/"))) {
            rebuild();
        }
    });
    rebuild();
}

QList<LiveCard*> LiveBoard::cards() const
{
    return grid_->findChildren<LiveCard*>(QString(), Qt::FindDirectChildrenOnly);
}

void LiveBoard::rebuild()
{
    while (QLayoutItem* it = gridLayout_->takeAt(0)) {
        delete it->widget();
        delete it;
    }
    const QList<LiveItem> items = LiveStore::instance().items();
    const Palette& pal = Theme::instance().palette();
    heading_->setStyleSheet(QStringLiteral("color: %1; font-size: 13px; font-weight: 600; background: transparent;")
                                .arg(!Theme::instance().isOriginal() ? Theme::instance().ntp().yordamchi.name()
                                     : pal.qorongi ? QStringLiteral("#C3CCDD") : pal.yordamchiMatn.name()));
    for (int i = 0; i < items.size() && i < kMaxCards; ++i) {
        auto* c = new LiveCard(items[i], grid_);
        connect(c, &LiveCard::openUrl, this, &LiveBoard::openUrl);
        gridLayout_->addWidget(c, i / kColumns, i % kColumns);
    }
    setVisible(!items.isEmpty());
}

} // namespace robin
