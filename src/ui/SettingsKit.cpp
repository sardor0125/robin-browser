#include "SettingsKit.h"

#include <QFontMetrics>

#include "Theme.h"

#include <QButtonGroup>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStyle>
#include <QVariantAnimation>
#include <QVBoxLayout>

namespace robin {

namespace {

constexpr int kTrackW = 40;
constexpr int kTrackH = 22;
constexpr int kKnob = 16;

QColor blend(const QColor& a, const QColor& b, qreal t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

void repolish(QWidget* w)
{
    w->style()->unpolish(w);
    w->style()->polish(w);
}

} // namespace

// ------------------------------------------------------------------ ToggleSwitch

ToggleSwitch::ToggleSwitch(QWidget* parent)
    : QCheckBox(parent)
{
    setObjectName(QStringLiteral("ToggleSwitch"));
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    anim_ = new QVariantAnimation(this);
    anim_->setEasingCurve(QEasingCurve::OutCubic);
    connect(anim_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        pos_ = v.toReal();
        update();
    });
    connect(&Theme::instance(), &Theme::changed, this, qOverload<>(&QWidget::update));
}

QSize ToggleSwitch::sizeHint() const
{
    return QSize(kTrackW + 6, kTrackH + 6);
}

bool ToggleSwitch::hitButton(const QPoint& pos) const
{
    return rect().contains(pos);
}

void ToggleSwitch::checkStateSet()
{
    QCheckBox::checkStateSet();
    // Dasturdan (setChecked) o'zgarsa — animatsiyasiz darhol.
    anim_->stop();
    pos_ = isChecked() ? 1.0 : 0.0;
    update();
}

void ToggleSwitch::nextCheckState()
{
    QCheckBox::nextCheckState();
    animateTo(isChecked());
}

void ToggleSwitch::animateTo(bool on)
{
    const int ms = Theme::instance().duration(140);
    anim_->stop();
    if (ms <= 0) {
        pos_ = on ? 1.0 : 0.0;
        update();
        return;
    }
    anim_->setDuration(ms);
    anim_->setStartValue(pos_);
    anim_->setEndValue(on ? 1.0 : 0.0);
    anim_->start();
}

void ToggleSwitch::paintEvent(QPaintEvent*)
{
    const Palette& p = Theme::instance().palette();
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    if (!isEnabled()) {
        g.setOpacity(0.45);
    }
    const QRectF track(3, (height() - kTrackH) / 2.0, kTrackW, kTrackH);
    const QColor offFill = p.qorongi ? p.bosilgan : QColor("#C9D3E3");
    const QColor onFill = p.faolVaraq;
    g.setPen(Qt::NoPen);
    g.setBrush(blend(offFill, onFill, pos_));
    g.drawRoundedRect(track, kTrackH / 2.0, kTrackH / 2.0);
    if (hasFocus()) {
        QPen ring(p.urgu, 2);
        g.setPen(ring);
        g.setBrush(Qt::NoBrush);
        g.drawRoundedRect(track.adjusted(-2.5, -2.5, 2.5, 2.5), kTrackH / 2.0 + 2.5, kTrackH / 2.0 + 2.5);
        g.setPen(Qt::NoPen);
    }
    const qreal pad = (kTrackH - kKnob) / 2.0;
    const qreal x = track.left() + pad + (kTrackW - kKnob - 2 * pad) * pos_;
    const QRectF knob(x, track.top() + pad, kKnob, kKnob);
    g.setBrush(QColor(0, 0, 0, 40));
    g.drawEllipse(knob.translated(0, 1));
    g.setBrush(QColor("#FFFFFF"));
    g.drawEllipse(knob);
}

// ------------------------------------------------------------------ SegmentedControl

SegmentedControl::SegmentedControl(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("Segmented"));
    setAttribute(Qt::WA_StyledBackground);
    lay_ = new QHBoxLayout(this);
    lay_->setContentsMargins(3, 3, 3, 3);
    lay_->setSpacing(2);
    group_ = new QButtonGroup(this);
    group_->setExclusive(true);
    connect(group_, &QButtonGroup::idClicked, this, [this](int id) {
        if (id >= 0 && id < keys_.size()) {
            emit currentChanged(keys_.at(id));
        }
    });
}

void SegmentedControl::addOption(const QString& key, const QString& text)
{
    auto* b = new QPushButton(text, this);
    b->setObjectName(QStringLiteral("SegmentButton"));
    b->setCheckable(true);
    b->setCursor(Qt::PointingHandCursor);
    b->setAccessibleName(text);
    // Tanlangan tugma qalin yoziladi — kenglik qalin matnga yetsin, harflar kesilmasin.
    QFont bold = b->font();
    bold.setWeight(QFont::DemiBold);
    b->setMinimumWidth(QFontMetrics(bold).horizontalAdvance(text) + 30);
    group_->addButton(b, keys_.size());
    keys_ << key;
    lay_->addWidget(b, 1);
}

void SegmentedControl::setCurrent(const QString& key)
{
    const int i = keys_.indexOf(key);
    if (QAbstractButton* b = group_->button(i)) {
        b->setChecked(true);
    }
}

QString SegmentedControl::current() const
{
    const int i = group_->checkedId();
    return i >= 0 && i < keys_.size() ? keys_.at(i) : QString();
}

// ------------------------------------------------------------------ SettingRow

SettingRow::SettingRow(const QString& title, const QString& desc, QWidget* control, QWidget* parent, bool below)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("SettingRow"));
    setAttribute(Qt::WA_StyledBackground);
    keywords_ = (title + QLatin1Char(' ') + desc).toLower();
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 12, 0, 12);
    outer->setSpacing(8);
    auto* top = new QHBoxLayout();
    top->setSpacing(16);
    auto* texts = new QVBoxLayout();
    texts->setSpacing(3);
    title_ = new QLabel(title, this);
    title_->setObjectName(QStringLiteral("SettingTitle"));
    title_->setWordWrap(true);
    texts->addWidget(title_);
    desc_ = new QLabel(desc, this);
    desc_->setObjectName(QStringLiteral("SettingDesc"));
    desc_->setWordWrap(true);
    desc_->setVisible(!desc.isEmpty());
    texts->addWidget(desc_);
    top->addLayout(texts, 1);
    if (control && !below) {
        top->addWidget(control, 0, Qt::AlignVCenter | Qt::AlignRight);
        if (auto* cb = qobject_cast<QAbstractButton*>(control)) {
            if (cb->accessibleName().isEmpty()) {
                cb->setAccessibleName(title);
            }
        }
        if (control->accessibleName().isEmpty()) {
            control->setAccessibleName(title);
        }
        title_->setBuddy(control);
    }
    outer->addLayout(top);
    if (control && below) {
        if (control->accessibleName().isEmpty()) {
            control->setAccessibleName(title);
        }
        outer->addWidget(control);
    }
}

void SettingRow::setDescription(const QString& desc)
{
    desc_->setText(desc);
    desc_->setVisible(!desc.isEmpty());
}

bool SettingRow::matches(const QString& needle) const
{
    return needle.isEmpty() || keywords_.contains(needle) || desc_->text().toLower().contains(needle);
}

// ------------------------------------------------------------------ SettingsCard

SettingsCard::SettingsCard(const QString& id, Ic icon, const QString& title, const QString& subtitle, QWidget* parent)
    : QFrame(parent), id_(id), icon_(icon), titleText_(title), subtitleText_(subtitle)
{
    setObjectName(QStringLiteral("SettingsCard"));
    setAttribute(Qt::WA_StyledBackground);
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(20, 18, 20, 8);
    l->setSpacing(0);
    auto* head = new QHBoxLayout();
    head->setSpacing(14);
    iconLabel_ = new QLabel(this);
    iconLabel_->setObjectName(QStringLiteral("CardIcon"));
    iconLabel_->setFixedSize(38, 38);
    iconLabel_->setAlignment(Qt::AlignCenter);
    head->addWidget(iconLabel_, 0, Qt::AlignTop);
    auto* texts = new QVBoxLayout();
    texts->setSpacing(2);
    auto* t = new QLabel(title, this);
    t->setObjectName(QStringLiteral("CardTitle"));
    texts->addWidget(t);
    if (!subtitle.isEmpty()) {
        auto* s = new QLabel(subtitle, this);
        s->setObjectName(QStringLiteral("CardSubtitle"));
        s->setWordWrap(true);
        texts->addWidget(s);
    }
    head->addLayout(texts, 1);
    l->addLayout(head);
    l->addSpacing(8);
    body_ = new QVBoxLayout();
    body_->setSpacing(0);
    l->addLayout(body_);
    setTone(tone_);
    connect(&Theme::instance(), &Theme::changed, this, &SettingsCard::refreshIcon);
}

void SettingsCard::setTone(const QString& tone)
{
    tone_ = tone;
    iconLabel_->setProperty("tone", tone);
    repolish(iconLabel_);
    refreshIcon();
}

void SettingsCard::refreshIcon()
{
    const Palette& p = Theme::instance().palette();
    QColor c = p.urgu;
    if (tone_ == QLatin1String("warm")) {
        c = p.iliq;
    } else if (tone_ == QLatin1String("green")) {
        c = p.muvaffaqiyat;
    } else if (tone_ == QLatin1String("violet")) {
        c = p.maxfiy;
    }
    iconLabel_->setPixmap(Icons::get(icon_, c).pixmap(20, 20));
}

void SettingsCard::changeEvent(QEvent* e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::StyleChange) {
        refreshIcon();
    }
}

SettingRow* SettingsCard::addRow(const QString& title, const QString& desc, QWidget* control, bool below)
{
    auto* r = new SettingRow(title, desc, control, this, below);
    body_->addWidget(r);
    rows_ << r;
    updateFirstRow();
    return r;
}

SettingRow* SettingsCard::addToggle(const QString& title, const QString& desc, ToggleSwitch* sw)
{
    return addRow(title, desc, sw);
}

void SettingsCard::addWidget(QWidget* w)
{
    body_->addWidget(w);
    extras_ << w;
}

void SettingsCard::addLayout(QLayout* l)
{
    body_->addLayout(l);
}

QLabel* SettingsCard::addNote(const QString& text)
{
    auto* n = new QLabel(text, this);
    n->setObjectName(QStringLiteral("CardNote"));
    n->setWordWrap(true);
    addWidget(n);
    return n;
}

void SettingsCard::updateFirstRow()
{
    bool first = true;
    for (SettingRow* r : rows_) {
        if (r->isHidden()) {
            continue;
        }
        if (r->property("first").toBool() != first) {
            r->setProperty("first", first);
            repolish(r);
        }
        first = false;
    }
}

bool SettingsCard::applyFilter(const QString& needle)
{
    const bool cardMatch = needle.isEmpty() || titleText_.toLower().contains(needle)
                           || subtitleText_.toLower().contains(needle);
    bool any = cardMatch;
    for (SettingRow* r : rows_) {
        const bool m = cardMatch || r->matches(needle);
        r->setVisible(m);
        any = any || m;
    }
    for (QWidget* w : extras_) {
        // Ataylab yashirilgan qismlar (masalan, ekran o'quvchilar uchun matn) yashirin qoladi.
        if (w->property("alwaysHidden").toBool()) {
            continue;
        }
        w->setVisible(cardMatch);
    }
    updateFirstRow();
    return any;
}

QLabel* makeBadge(const QString& text, QWidget* parent, const QString& tone)
{
    auto* b = new QLabel(text, parent);
    b->setObjectName(QStringLiteral("Badge"));
    b->setProperty("tone", tone);
    b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    return b;
}

} // namespace robin
