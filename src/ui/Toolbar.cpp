#include "Toolbar.h"

#include "Icons.h"
#include "Suggestions.h"
#include "Theme.h"
#include "UrlInput.h"

#include <QContextMenuEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QWindow>

namespace robin {

namespace {
void repolish(QWidget* w)
{
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}
} // namespace

Toolbar::Toolbar(bool maxfiy, QWidget* parent)
    : QWidget(parent), maxfiy_(maxfiy)
{
    setObjectName(QStringLiteral("Toolbar"));
    setAttribute(Qt::WA_StyledBackground);
    setFixedHeight(56);

    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(12, 8, 8, 8);
    lay->setSpacing(4);

    back_ = makeButton(QStringLiteral("BackButton"), tr("Orqaga (Alt+Chap)\nO'ng tugma yoki uzoq bosish — ro'yxat"));
    forward_ = makeButton(QStringLiteral("ForwardButton"), tr("Oldinga (Alt+O'ng)\nO'ng tugma yoki uzoq bosish — ro'yxat"));
    reload_ = makeButton(QStringLiteral("ReloadButton"), tr("Yangilash (Ctrl+R)"));
    back_->setAccessibleName(tr("Orqaga"));
    forward_->setAccessibleName(tr("Oldinga"));
    reload_->setAccessibleName(tr("Yangilash"));

    backMenu_ = new QMenu(this);
    forwardMenu_ = new QMenu(this);
    back_->setMenu(backMenu_);
    forward_->setMenu(forwardMenu_);
    back_->setPopupMode(QToolButton::DelayedPopup);
    forward_->setPopupMode(QToolButton::DelayedPopup);
    back_->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; width: 0; }"));
    forward_->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; width: 0; }"));
    connect(backMenu_, &QMenu::aboutToShow, this, [this] { emit historyMenuAboutToShow(backMenu_, false); });
    connect(forwardMenu_, &QMenu::aboutToShow, this, [this] { emit historyMenuAboutToShow(forwardMenu_, true); });
    for (QToolButton* b : {back_, forward_}) {
        b->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(b, &QWidget::customContextMenuRequested, this, [b] {
            if (b->isEnabled()) {
                b->showMenu();
            }
        });
    }
    connect(back_, &QToolButton::clicked, this, &Toolbar::backClicked);
    connect(forward_, &QToolButton::clicked, this, &Toolbar::forwardClicked);
    connect(reload_, &QToolButton::clicked, this, [this] {
        if (loading_) {
            emit stopClicked();
        } else {
            emit reloadClicked();
        }
    });
    lay->addWidget(back_);
    lay->addWidget(forward_);
    lay->addWidget(reload_);
    lay->addSpacing(6);

    // Manzil satri
    address_ = new QFrame(this);
    address_->setObjectName(QStringLiteral("AddressFrame"));
    address_->setFixedHeight(40);
    address_->setMinimumWidth(220);
    auto* al = new QHBoxLayout(address_);
    al->setContentsMargins(6, 0, 6, 0);
    al->setSpacing(4);
    site_ = new QToolButton(address_);
    site_->setObjectName(QStringLiteral("SiteButton"));
    site_->setFixedSize(30, 30);
    site_->setIconSize(QSize(18, 18));
    site_->setAutoRaise(true);
    site_->setCursor(Qt::PointingHandCursor);
    site_->setAccessibleName(tr("Sayt ma'lumoti"));
    connect(site_, &QToolButton::clicked, this, &Toolbar::siteInfoClicked);
    edit_ = new QLineEdit(address_);
    edit_->setObjectName(QStringLiteral("AddressEdit"));
    edit_->setPlaceholderText(tr("Qidiruv yoki manzil kiriting"));
    edit_->setAccessibleName(tr("Manzil va qidiruv satri"));
    edit_->installEventFilter(this);
    zoom_ = new QToolButton(address_);
    zoom_->setObjectName(QStringLiteral("ZoomBadge"));
    zoom_->setAutoRaise(true);
    zoom_->setCursor(Qt::PointingHandCursor);
    zoom_->setToolTip(tr("Masshtab. Bosing — 100% ga qaytarish (Ctrl+0)"));
    zoom_->hide();
    connect(zoom_, &QToolButton::clicked, this, &Toolbar::zoomClicked);
    star_ = new QToolButton(address_);
    star_->setObjectName(QStringLiteral("StarButton"));
    star_->setFixedSize(30, 30);
    star_->setIconSize(QSize(18, 18));
    star_->setAutoRaise(true);
    star_->setCursor(Qt::PointingHandCursor);
    star_->setAccessibleName(tr("Xatcho'pga qo'shish"));
    star_->setToolTip(tr("Xatcho'pga qo'shish (Ctrl+D)"));
    connect(star_, &QToolButton::clicked, this, &Toolbar::starClicked);
    al->addWidget(site_);
    al->addWidget(edit_, 1);
    al->addWidget(zoom_);
    al->addWidget(star_);
    lay->addWidget(address_, 1);
    lay->addSpacing(8);

    suggestions_ = new Suggestions(edit_, this);

    focus_ = new QToolButton(this);
    focus_->setObjectName(QStringLiteral("FocusButton"));
    focus_->setText(QStringLiteral("RF"));
    focus_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    focus_->setIconSize(QSize(18, 18));
    focus_->setFixedHeight(38);
    focus_->setCursor(Qt::PointingHandCursor);
    focus_->setAccessibleName(QStringLiteral("Robin Focus"));
    connect(focus_, &QToolButton::clicked, this, &Toolbar::focusClicked);
    lay->addWidget(focus_);
    lay->addSpacing(4);

    // Robin Kids — bolalar uchun alohida oynaga bir bosishda o'tish.
    kids_ = new QToolButton(this);
    kids_->setObjectName(QStringLiteral("KidsButton"));
    kids_->setText(QStringLiteral("Kids"));
    kids_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    kids_->setIconSize(QSize(18, 18));
    kids_->setFixedHeight(38);
    kids_->setCursor(Qt::PointingHandCursor);
    kids_->setFocusPolicy(Qt::TabFocus);
    kids_->setAccessibleName(QStringLiteral("Robin Kids"));
    kids_->setToolTip(tr("Robin Kids — bolalar uchun xavfsiz oyna\n"
                         "Faqat ruxsat etilgan saytlar, reklamasiz, kunlik vaqt chegarasi bilan"));
    connect(kids_, &QToolButton::clicked, this, &Toolbar::kidsClicked);
    lay->addWidget(kids_);
    lay->addSpacing(2);

    more_ = makeButton(QStringLiteral("MoreButton"), tr("Ko'proq"));
    more_->setAccessibleName(tr("Ko'proq"));
    connect(more_, &QToolButton::clicked, this, &Toolbar::moreClicked);
    lay->addWidget(more_);

    min_ = makeButton(QStringLiteral("WinMin"), tr("Kichraytirish"));
    max_ = makeButton(QStringLiteral("WinMax"), tr("Kattalashtirish"));
    close_ = makeButton(QStringLiteral("WinClose"), tr("Yopish"));
    lay->addSpacing(6);
    lay->addWidget(min_);
    lay->addWidget(max_);
    lay->addWidget(close_);
    connect(min_, &QToolButton::clicked, this, &Toolbar::minimizeClicked);
    connect(max_, &QToolButton::clicked, this, &Toolbar::maximizeClicked);
    connect(close_, &QToolButton::clicked, this, &Toolbar::closeClicked);
    setWindowControlsVisible(false);

    connect(&Theme::instance(), &Theme::changed, this, &Toolbar::restyle);
    restyle();
    setNavState(false, false, false);
    setFocusState(FocusState::QoidaYoq);
}

QToolButton* Toolbar::makeButton(const QString& name, const QString& tip)
{
    auto* b = new QToolButton(this);
    b->setObjectName(name);
    b->setFixedSize(36, 36);
    b->setIconSize(QSize(20, 20));
    b->setAutoRaise(true);
    b->setToolTip(tip);
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::TabFocus);
    return b;
}

void Toolbar::restyle()
{
    const Palette& pal = Theme::instance().palette();
    const QColor ikon = pal.matn;
    const QColor ochiq = pal.ochiqMatn;
    auto set = [&](QToolButton* b, Ic ic) {
        QIcon i = Icons::get(ic, ikon);
        // O'chirilgan holat uchun alohida rang.
        const QIcon dis = Icons::get(ic, ochiq);
        for (int s : {16, 18, 20, 24, 32, 40}) {
            i.addPixmap(dis.pixmap(s, s), QIcon::Disabled);
        }
        b->setIcon(i);
    };
    set(back_, Ic::Back);
    set(forward_, Ic::Forward);
    set(reload_, loading_ ? Ic::Stop : Ic::Reload);
    set(more_, Ic::More);
    set(min_, Ic::Minimize);
    set(max_, maximized_ ? Ic::Restore : Ic::Maximize);
    set(close_, Ic::Close);
    kids_->setIcon(Icons::get(Ic::Kids, pal.iliq));
    star_->setIcon(bookmarked_ ? Icons::get(Ic::StarFilled, pal.urgu) : Icons::get(Ic::Star, pal.yordamchiMatn, pal.matn));
    Ic siteIc = Ic::Globe;
    QColor siteCol = pal.yordamchiMatn;
    switch (siteState_) {
    case SiteState::Xavfsiz:
        siteIc = Ic::Lock;
        break;
    case SiteState::Ogohlantirish:
        siteIc = Ic::Warning;
        siteCol = pal.iliq;
        break;
    case SiteState::Fayl:
        siteIc = Ic::File;
        break;
    case SiteState::Ichki:
        siteIc = maxfiy_ ? Ic::Private : Ic::Search;
        break;
    case SiteState::Oddiy:
        siteIc = Ic::Info;
        break;
    }
    site_->setIcon(Icons::get(siteIc, siteCol));
    switch (focusState_) {
    case FocusState::Yoqilgan:
        // Yangi dizaynlarda yoqilgan tugma to'la urg'u rangida, belgi esa uning ustida o'qiladigan rangda.
        focus_->setIcon(Icons::get(Ic::FilterActive, Theme::instance().isOriginal() ? pal.urgu : pal.faolVaraqMatn));
        break;
    default:
        focus_->setIcon(Icons::get(Ic::Filter, pal.urgu));
        break;
    }
}

void Toolbar::setNavState(bool canBack, bool canForward, bool loading)
{
    back_->setEnabled(canBack);
    forward_->setEnabled(canForward);
    if (loading != loading_) {
        loading_ = loading;
        reload_->setToolTip(loading ? tr("To'xtatish (Esc)") : tr("Yangilash (Ctrl+R)"));
        reload_->setAccessibleName(loading ? tr("To'xtatish") : tr("Yangilash"));
        // Faqat bitta tugma belgisi almashadi, butun panelni qayta bezash shart emas.
        const Palette& pal = Theme::instance().palette();
        QIcon i = Icons::get(loading ? Ic::Stop : Ic::Reload, pal.matn);
        const QIcon dis = Icons::get(loading ? Ic::Stop : Ic::Reload, pal.ochiqMatn);
        for (int s : {16, 18, 20, 24, 32, 40}) {
            i.addPixmap(dis.pixmap(s, s), QIcon::Disabled);
        }
        reload_->setIcon(i);
    }
}

void Toolbar::setAddress(const QUrl& url, SiteState state)
{
    const bool stateChanged = state != siteState_;
    url_ = url;
    siteState_ = state;
    switch (state) {
    case SiteState::Xavfsiz:
        site_->setToolTip(tr("Ulanish shifrlangan (HTTPS). Bu sayt xavfsiz degani emas.\nBatafsil — bosing"));
        break;
    case SiteState::Oddiy:
        site_->setToolTip(tr("Ulanish shifrlanmagan (HTTP). Parol va karta ma'lumotlarini kiritmang.\nBatafsil — bosing"));
        break;
    case SiteState::Ogohlantirish:
        site_->setToolTip(tr("Sertifikatda muammo bor. Batafsil — bosing"));
        break;
    case SiteState::Fayl:
        site_->setToolTip(tr("Kompyuteringizdagi fayl"));
        break;
    case SiteState::Ichki:
        site_->setToolTip(maxfiy_ ? tr("Maxfiy oyna") : tr("Robin sahifasi"));
        break;
    }
    if (!edit_->hasFocus()) {
        showDisplayText();
    }
    if (stateChanged) {
        restyle();
    }
}

void Toolbar::showDisplayText()
{
    edit_->setText(UrlInput::display(url_));
    edit_->setCursorPosition(0);
}

void Toolbar::setBookmarked(bool on)
{
    if (on == bookmarked_) {
        return;
    }
    bookmarked_ = on;
    star_->setToolTip(on ? tr("Xatcho'pni tahrirlash (Ctrl+D)") : tr("Xatcho'pga qo'shish (Ctrl+D)"));
    star_->setAccessibleName(on ? tr("Xatcho'pni tahrirlash") : tr("Xatcho'pga qo'shish"));
    restyle();
}

void Toolbar::setStarEnabled(bool on)
{
    star_->setVisible(on);
}

void Toolbar::setZoom(double factor)
{
    const int pct = qRound(factor * 100);
    if (pct == zoomPct_) {
        return;
    }
    zoomPct_ = pct;
    zoom_->setVisible(pct != 100);
    zoom_->setText(QStringLiteral("%1%").arg(pct));
    zoom_->setAccessibleName(tr("Masshtab %1%").arg(pct));
}

void Toolbar::setFocusState(FocusState s)
{
    if (s == focusState_ && focusStateSet_) {
        return;
    }
    focusStateSet_ = true;
    focusState_ = s;
    focus_->setProperty("active", s == FocusState::Yoqilgan);
    switch (s) {
    case FocusState::Yoqilgan:
        focus_->setToolTip(tr("Robin Focus (Ctrl+Shift+F)\nYoqilgan: bu saytda chalg'ituvchi bloklar yashirilgan. Bosing — sozlash yoki o'chirish"));
        break;
    case FocusState::Ochiq:
        focus_->setToolTip(tr("Robin Focus (Ctrl+Shift+F)\nO'chiq. Bosing — yoqish"));
        break;
    case FocusState::QoidaYoq:
        focus_->setToolTip(tr("Robin Focus (Ctrl+Shift+F)\nBu saytda hozircha ishlamaydi. Bosing — qaysi saytlarda ishlashini ko'rish"));
        break;
    }
    repolish(focus_);
    restyle();
}

void Toolbar::focusAddress()
{
    edit_->setFocus(Qt::ShortcutFocusReason);
    edit_->selectAll();
}

void Toolbar::setWindowControlsVisible(bool on)
{
    min_->setVisible(on);
    max_->setVisible(on);
    close_->setVisible(on);
}

void Toolbar::setKidsEnabled(bool on)
{
    if (on == kidsEnabled_) {
        return;
    }
    kidsEnabled_ = on;
    applyWidth();
}

void Toolbar::updateMaximizeIcon(bool maximized)
{
    maximized_ = maximized;
    max_->setToolTip(maximized ? tr("Oldingi o'lcham") : tr("Kattalashtirish"));
    restyle();
}

bool Toolbar::eventFilter(QObject* obj, QEvent* e)
{
    if (obj == edit_) {
        if (e->type() == QEvent::FocusIn) {
            address_->setProperty("focused", true);
            repolish(address_);
            if (!url_.isEmpty()) {
                edit_->setText(url_.toString());
            }
            QTimer::singleShot(0, edit_, &QLineEdit::selectAll);
        } else if (e->type() == QEvent::FocusOut) {
            address_->setProperty("focused", false);
            repolish(address_);
            suggestions_->hidePopup();
            showDisplayText();
        } else if (e->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(e);
            if (ke->key() == Qt::Key_Escape) {
                suggestions_->hidePopup();
                showDisplayText();
                emit escapePressed();
                return true;
            }
        }
    }
    return QWidget::eventFilter(obj, e);
}

void Toolbar::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    applyWidth();
}

void Toolbar::applyWidth()
{
    const int w = width();
    // Tor oyna: avval «RF» va «Kids» yozuvlari yashiriladi, keyin tugmalar menyuga o'tadi
    // («Kids» birinchi bo'lib ketadi — u «…» menyusida doim bor).
    const bool ixcham = w < 880;
    for (QToolButton* b : {focus_, kids_}) {
        b->setToolButtonStyle(ixcham ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
        b->setMinimumWidth(ixcham ? 38 : 0);
        b->setMaximumWidth(ixcham ? 38 : QWIDGETSIZE_MAX);
    }
    focusInMenu_ = w < 620;
    focus_->setVisible(!focusInMenu_);
    kids_->setVisible(kidsEnabled_ && w >= 680);
    forward_->setVisible(w >= 520);
}

void Toolbar::mousePressEvent(QMouseEvent* e)
{
    // Ixcham sarlavha rejimida bo'sh joydan oynani surish.
    if (min_->isVisible() && e->button() == Qt::LeftButton && window()->windowHandle()) {
        window()->windowHandle()->startSystemMove();
        return;
    }
    QWidget::mousePressEvent(e);
}

void Toolbar::mouseDoubleClickEvent(QMouseEvent* e)
{
    if (min_->isVisible() && e->button() == Qt::LeftButton) {
        emit maximizeClicked();
        return;
    }
    QWidget::mouseDoubleClickEvent(e);
}

} // namespace robin
