#include "Overlays.h"

#include <algorithm>

#include "Icons.h"
#include "Theme.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>

namespace robin {

// ------------------------------------------------------------------ LoadingBar

LoadingBar::LoadingBar(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFixedHeight(3);
    fade_ = new QTimer(this);
    fade_->setSingleShot(true);
    connect(fade_, &QTimer::timeout, this, [this] {
        opacity_ = 0;
        shown_ = 0;
        drawnPx_ = -1;
        update();
    });
}

void LoadingBar::setProgress(int percent, bool loading)
{
    // Har kadrli animatsiya yo'q: chiziq faqat ko'rinadigan eni o'zgarganda qayta chiziladi.
    // Veb sahifa ustidagi har bir qayta chizish butun oynani qayta yig'ishga olib keladi.
    if (!loading && !loading_) {
        return;   // allaqachon tugagan — chiziq so'nmoqda yoki yashirin
    }
    loading_ = loading;
    // Boshlanishda kichik qadam: foydalanuvchi bosilganini darhol ko'radi.
    const qreal target = loading ? std::max(0.08, percent / 100.0) : 1.0;
    if (loading) {
        fade_->stop();
        opacity_ = 1;
        // Yangi yuklanish boshlansa (kichikroq qiymat) chiziq boshidan boshlanadi.
        shown_ = target;
    } else {
        shown_ = 1.0;
        fade_->start(Theme::instance().duration(250) + 60);
    }
    const int px = opacity_ > 0 ? int(width() * shown_) : -1;
    if (px != drawnPx_) {
        drawnPx_ = px;
        update();
    }
}

void LoadingBar::paintEvent(QPaintEvent*)
{
    if (opacity_ <= 0 || shown_ <= 0) {
        return;
    }
    const Palette& pal = Theme::instance().palette();
    QPainter p(this);
    p.setOpacity(opacity_);
    const qreal w = width() * shown_;
    QLinearGradient g(0, 0, w, 0);
    g.setColorAt(0, pal.iliq.darker(115));
    g.setColorAt(1, pal.iliq);
    p.fillRect(QRectF(0, 0, w, height()), g);
}

// ------------------------------------------------------------------ FindBar

FindBar::FindBar(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("FindBar"));
    setAttribute(Qt::WA_StyledBackground);
    auto* l = new QHBoxLayout(this);
    l->setContentsMargins(12, 6, 6, 6);
    l->setSpacing(4);
    edit_ = new QLineEdit(this);
    edit_->setPlaceholderText(tr("Sahifadan qidirish"));
    edit_->setAccessibleName(tr("Sahifadan qidirish"));
    edit_->setMinimumWidth(220);
    edit_->installEventFilter(this);
    count_ = new QLabel(this);
    count_->setObjectName(QStringLiteral("Muted"));
    count_->setMinimumWidth(64);
    count_->setAlignment(Qt::AlignCenter);
    auto mk = [this](const QString& tip) {
        auto* b = new QToolButton(this);
        b->setAutoRaise(true);
        b->setFixedSize(32, 32);
        b->setIconSize(QSize(18, 18));
        b->setToolTip(tip);
        b->setAccessibleName(tip);
        return b;
    };
    prev_ = mk(tr("Oldingi (Shift+Enter)"));
    next_ = mk(tr("Keyingi (Enter)"));
    matchCase_ = mk(tr("Katta-kichik harfni farqlash"));
    matchCase_->setCheckable(true);
    matchCase_->setText(QStringLiteral("Aa"));
    matchCase_->setToolButtonStyle(Qt::ToolButtonTextOnly);
    close_ = mk(tr("Yopish (Esc)"));
    l->addWidget(edit_, 1);
    l->addWidget(count_);
    l->addWidget(matchCase_);
    l->addWidget(prev_);
    l->addWidget(next_);
    l->addWidget(close_);

    connect(edit_, &QLineEdit::textChanged, this, [this](const QString& t) {
        emit findRequested(t, false, matchCase_->isChecked());
    });
    connect(prev_, &QToolButton::clicked, this, [this] { emit findRequested(edit_->text(), true, matchCase_->isChecked()); });
    connect(next_, &QToolButton::clicked, this, [this] { emit findRequested(edit_->text(), false, matchCase_->isChecked()); });
    connect(matchCase_, &QToolButton::toggled, this, [this] { emit findRequested(edit_->text(), false, matchCase_->isChecked()); });
    connect(close_, &QToolButton::clicked, this, [this] {
        hide();
        emit closed();
    });
    connect(&Theme::instance(), &Theme::changed, this, &FindBar::restyle);
    restyle();
    hide();
}

void FindBar::restyle()
{
    const Palette& pal = Theme::instance().palette();
    prev_->setIcon(Icons::get(Ic::Back, pal.matn));
    next_->setIcon(Icons::get(Ic::Forward, pal.matn));
    close_->setIcon(Icons::get(Ic::Close, pal.matn));
}

void FindBar::open(const QString& initial)
{
    if (!initial.isEmpty()) {
        edit_->setText(initial);
    } else if (!edit_->text().isEmpty()) {
        // Qayta ochilganda eski hisob (boshqa varaqniki bo'lishi mumkin) ko'rinmasin — yangidan qidiriladi.
        count_->clear();
        emit findRequested(edit_->text(), false, matchCase_->isChecked());
    }
    show();
    raise();
    edit_->setFocus(Qt::ShortcutFocusReason);
    edit_->selectAll();
}

void FindBar::setResult(int active, int total)
{
    if (edit_->text().isEmpty()) {
        count_->clear();
        return;
    }
    count_->setText(total == 0 ? tr("Topilmadi") : QStringLiteral("%1/%2").arg(active).arg(total));
}

QString FindBar::text() const { return edit_->text(); }

QString FindBar::resultText() const { return count_->text(); }

bool FindBar::eventFilter(QObject* obj, QEvent* e)
{
    if (obj == edit_ && e->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(e);
        if (ke->key() == Qt::Key_Escape) {
            hide();
            emit closed();
            return true;
        }
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            emit findRequested(edit_->text(), ke->modifiers() & Qt::ShiftModifier, matchCase_->isChecked());
            return true;
        }
    }
    return QFrame::eventFilter(obj, e);
}

// ------------------------------------------------------------------ Toast

Toast::Toast(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("Toast"));
    setAttribute(Qt::WA_StyledBackground);
    auto* l = new QHBoxLayout(this);
    l->setContentsMargins(16, 8, 8, 8);
    l->setSpacing(10);
    text_ = new QLabel(this);
    text_->setWordWrap(true);
    text_->setMaximumWidth(460);
    action_ = new QPushButton(this);
    action_->setObjectName(QStringLiteral("Primary"));
    action_->setCursor(Qt::PointingHandCursor);
    close_ = new QToolButton(this);
    close_->setAutoRaise(true);
    close_->setFixedSize(28, 28);
    close_->setToolTip(tr("Yopish"));
    close_->setAccessibleName(tr("Xabarni yopish"));
    l->addWidget(text_, 1);
    l->addWidget(action_);
    l->addWidget(close_);
    timer_ = new QTimer(this);
    timer_->setSingleShot(true);
    connect(timer_, &QTimer::timeout, this, &QWidget::hide);
    connect(close_, &QToolButton::clicked, this, &QWidget::hide);
    connect(action_, &QPushButton::clicked, this, [this] {
        hide();
        if (onAction_) {
            auto f = onAction_;
            f();
        }
    });
    hide();
}

void Toast::show(const QString& text, const QString& action, std::function<void()> onAction, int ms)
{
    close_->setIcon(Icons::get(Ic::Close, Theme::instance().palette().yordamchiMatn));
    text_->setText(text);
    // Qisqa xabar bir qatorda tursin: o'ralish faqat 460 px dan uzun matnda.
    text_->setMinimumWidth(std::min(460, text_->fontMetrics().horizontalAdvance(text) + 4));
    action_->setVisible(!action.isEmpty());
    action_->setText(action);
    onAction_ = std::move(onAction);
    adjustSize();
    reposition();
    QFrame::show();
    raise();
    timer_->start(ms);
}

QString Toast::text() const
{
    return text_->text();
}

void Toast::reposition()
{
    if (!parentWidget()) {
        return;
    }
    adjustSize();
    const QWidget* p = parentWidget();
    move((p->width() - width()) / 2, p->height() - height() - 24);
}

// ------------------------------------------------------------------ PermissionBar

PermissionBar::PermissionBar(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("PermissionBar"));
    setAttribute(Qt::WA_StyledBackground);
    auto* l = new QHBoxLayout(this);
    l->setContentsMargins(16, 10, 10, 10);
    l->setSpacing(10);
    text_ = new QLabel(this);
    text_->setWordWrap(true);
    allow_ = new QPushButton(tr("Ruxsat berish"), this);
    deny_ = new QPushButton(tr("Rad etish"), this);
    deny_->setObjectName(QStringLiteral("Primary"));   // xavfsiz tanlov — ajratilgan
    l->addWidget(text_, 1);
    l->addWidget(allow_);
    l->addWidget(deny_);
    connect(allow_, &QPushButton::clicked, this, [this] {
        hide();
        emit answered(true);
    });
    connect(deny_, &QPushButton::clicked, this, [this] {
        hide();
        emit answered(false);
    });
    hide();
}

void PermissionBar::ask(const QString& host, const QString& what, int waiting)
{
    QString t = tr("<b>%1</b> sayti %2 uchun ruxsat so'rayapti.").arg(host.toHtmlEscaped(), what.toHtmlEscaped());
    if (waiting > 0) {
        t += QStringLiteral(" <span style=\"opacity:.7\">")
            + tr("Navbatda yana %1 ta so'rov bor.").arg(waiting) + QStringLiteral("</span>");
    }
    text_->setText(t);
    show();
    raise();
    deny_->setFocus();
}

// ------------------------------------------------------------------ StatusBubble

StatusBubble::StatusBubble(QWidget* parent)
    : QLabel(parent)
{
    setObjectName(QStringLiteral("StatusBubble"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setMargin(6);
    hide();
}

void StatusBubble::showUrl(const QString& url)
{
    if (url.isEmpty()) {
        hide();
        return;
    }
    const Palette& pal = Theme::instance().palette();
    setStyleSheet(QStringLiteral("QLabel#StatusBubble { background: %1; color: %2; border: 1px solid %3; border-radius: 8px; font-size: 13px; }")
                      .arg(pal.ikkinchiSirt.name(), pal.yordamchiMatn.name(), pal.chegara.name()));
    const int maxW = parentWidget() ? parentWidget()->width() / 2 : 500;
    setText(fontMetrics().elidedText(url, Qt::ElideMiddle, maxW - 16));
    adjustSize();
    if (parentWidget()) {
        move(8, parentWidget()->height() - height() - 8);
    }
    show();
    raise();
}

} // namespace robin
