#include "KidsHome.h"

#include "FlowLayout.h"

#include <algorithm>
#include <cmath>
#include "Icons.h"
#include "KidsMode.h"
#include "KidsRules.h"
#include "KidsTheme.h"

#include <QEnterEvent>
#include <QKeyEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QUrlQuery>
#include <QVBoxLayout>

namespace robin {

namespace kt = kidstheme;

namespace {

void paintSky(QWidget* w)
{
    QPainter p(w);
    QLinearGradient g(0, 0, 0, w->height());
    g.setColorAt(0, kt::colors().osmonYuqori);
    g.setColorAt(1, kt::colors().osmonPast);
    p.fillRect(w->rect(), g);
    // Bir nechta yumshoq bulut — faqat bezak
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 150));
    const int W = w->width();
    auto cloud = [&](double x, double y, double s) {
        p.drawEllipse(QPointF(x, y), 46 * s, 26 * s);
        p.drawEllipse(QPointF(x + 40 * s, y - 12 * s), 38 * s, 30 * s);
        p.drawEllipse(QPointF(x + 78 * s, y), 40 * s, 22 * s);
    };
    cloud(W * 0.08, 70, 1.0);
    cloud(W * 0.78, 52, 0.8);
    cloud(W * 0.55, 140, 0.55);
}

} // namespace

// ---------------------------------------------------------------- KidsTile

KidsTile::KidsTile(const QString& name, const QString& about, const QString& glyph, const QString& domain,
                   const QUrl& url, QWidget* parent)
    : QAbstractButton(parent), about_(about), glyph_(glyph), domain_(domain), url_(url)
{
    setText(name);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    // Ekran o'quvchi va maslahat uchun to'liq ma'no matnda: nom, izoh va sayt.
    setAccessibleName(name);
    setAccessibleDescription(about.isEmpty() ? domain : about + QStringLiteral(". ") + domain);
    setToolTip(about.isEmpty() ? name + QLatin1Char('\n') + domain
                               : name + QLatin1Char('\n') + about + QLatin1Char('\n') + domain);
    setFixedSize(sizeHint());
}

QSize KidsTile::sizeHint() const
{
    return {kt::scaled(210), kt::scaled(176)};
}

QString KidsTile::shownAbout() const
{
    // Ikki qatorga sig'adigan qism; sig'masa oxiri «…».
    const QFont f = kt::font(13);
    const QFontMetrics fm(f);
    const double s = height() / 176.0;
    const int w = int(width() - 8 - 24 * s);
    QStringList lines;
    QString rest = about_.simplified();
    for (int line = 0; line < 2 && !rest.isEmpty(); ++line) {
        if (line == 1) {
            lines << fm.elidedText(rest, Qt::ElideRight, w);
            rest.clear();
            break;
        }
        if (fm.horizontalAdvance(rest) <= w) {
            lines << rest;
            rest.clear();
            break;
        }
        // So'z chegarasida bo'lamiz
        int cut = rest.size();
        while (cut > 0 && fm.horizontalAdvance(rest.left(cut)) > w) {
            const int sp = rest.lastIndexOf(QLatin1Char(' '), cut - 1);
            cut = sp > 0 ? sp : cut - 1;
        }
        if (cut <= 0) {
            cut = 1;
        }
        lines << rest.left(cut).trimmed();
        rest = rest.mid(cut).trimmed();
    }
    return lines.join(QLatin1Char('\n'));
}

void KidsTile::enterEvent(QEnterEvent* e)
{
    hover_ = true;
    update();
    QAbstractButton::enterEvent(e);
}

void KidsTile::leaveEvent(QEvent* e)
{
    hover_ = false;
    update();
    QAbstractButton::leaveEvent(e);
}

void KidsTile::keyPressEvent(QKeyEvent* e)
{
    const int k = e->key();
    if (k == Qt::Key_Return || k == Qt::Key_Enter) {
        animateClick();
        return;
    }
    if (k != Qt::Key_Left && k != Qt::Key_Right && k != Qt::Key_Up && k != Qt::Key_Down) {
        QAbstractButton::keyPressEvent(e);
        return;
    }
    // Qo'shni plitkani joylashuv bo'yicha topamiz.
    const QPoint me = geometry().center();
    KidsTile* best = nullptr;
    long bestScore = 0;
    const auto siblings = parentWidget() ? parentWidget()->findChildren<KidsTile*>(QString(), Qt::FindDirectChildrenOnly)
                                         : QList<KidsTile*>();
    for (KidsTile* t : siblings) {
        if (t == this || !t->isVisible()) {
            continue;
        }
        const QPoint c = t->geometry().center();
        const int dx = c.x() - me.x();
        const int dy = c.y() - me.y();
        bool ok = false;
        long score = 0;
        if (k == Qt::Key_Right || k == Qt::Key_Left) {
            // Avval shu qatordan, so'ng keyingi/oldingi qatordan (o'qish tartibida).
            const bool forward = (k == Qt::Key_Right);
            const long order = (long(dy) * 100000 + dx) * (forward ? 1 : -1);
            ok = order > 0;
            score = order;
        } else {
            const bool down = (k == Qt::Key_Down);
            ok = down ? dy > height() / 2 : dy < -height() / 2;
            score = long(std::abs(dy)) * 100000 + std::abs(dx);
        }
        if (ok && (!best || score < bestScore)) {
            best = t;
            bestScore = score;
        }
    }
    if (best) {
        best->setFocus(Qt::TabFocusReason);
    }
    e->accept();
}

void KidsTile::focusInEvent(QFocusEvent* e)
{
    QAbstractButton::focusInEvent(e);
    for (QWidget* w = parentWidget(); w; w = w->parentWidget()) {
        if (auto* sa = qobject_cast<QScrollArea*>(w)) {
            sa->ensureWidgetVisible(this, 8, 8);
            break;
        }
    }
    update();
}

void KidsTile::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double s = height() / 176.0; // katta shriftda hamma o'lchov shu nisbatda
    const QColor base = kt::tileColor(glyph_, domain_);
    QRectF r = QRectF(rect()).adjusted(4, 4, -4, -8);
    if (hover_ || isDown()) {
        r.translate(0, isDown() ? 2 : -2);
    }
    // Soya
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(22, 36, 59, 40));
    p.drawRoundedRect(r.translated(0, 5), 26, 26);
    // Plitka
    p.setBrush(hover_ ? base.lighter(112) : base);
    p.drawRoundedRect(r, 26, 26);
    if (hasFocus()) {
        // Fokus faqat rang bilan emas: qalin to'q chiziq va ichida oq chiziq.
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(kt::colors().matn, 4));
        p.drawRoundedRect(r.adjusted(-1, -1, 1, 1), 27, 27);
        p.setPen(QPen(Qt::white, 2));
        p.drawRoundedRect(r.adjusted(4, 4, -4, -4), 22, 22);
    }
    // Belgi: oq doira ichida rangli
    const QPointF c(r.center().x(), r.top() + 52 * s);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawEllipse(c, 36 * s, 36 * s);
    const QString letter = domain_.isEmpty() ? QString() : domain_.left(1).toUpper();
    kt::paintGlyph(p, QRectF(c.x() - 25 * s, c.y() - 25 * s, 50 * s, 50 * s), glyph_, base, letter);
    // Nom va izoh (oq matn)
    p.setPen(Qt::white);
    p.setFont(kt::font(19, QFont::Bold));
    const QRectF nameR(r.left() + 10, r.top() + 96 * s, r.width() - 20, 28 * s);
    p.drawText(nameR, Qt::AlignCenter, p.fontMetrics().elidedText(text(), Qt::ElideRight, int(nameR.width())));
    p.setFont(kt::font(13));
    const QRectF aboutR(r.left() + 12 * s, r.top() + 124 * s, r.width() - 24 * s, r.bottom() - (r.top() + 124 * s));
    p.drawText(aboutR, Qt::AlignHCenter | Qt::AlignTop, shownAbout());
}

// ---------------------------------------------------------------- KidsHome

KidsHome::KidsHome(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("KidsHome"));
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet(QStringLiteral("QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; }"));
    outer->addWidget(scroll);

    auto* content = new QWidget(scroll);
    content->setAttribute(Qt::WA_TranslucentBackground);
    auto* l = new QVBoxLayout(content);
    content_ = l;
    l->setContentsMargins(40, 44, 40, 40);
    l->setSpacing(14);
    scroll->setWidget(content);

    auto* hello = new QLabel(tr("Salom! Bugun nima qilamiz?"), content);
    hello->setObjectName(QStringLiteral("KidsHello"));
    hello->setFont(kt::font(34, QFont::Bold));
    hello->setAlignment(Qt::AlignHCenter);
    hello->setWordWrap(true); // tor oynada yoki katta shriftda ikki qatorga o'tadi
    l->addWidget(hello);

    auto* sub = new QLabel(tr("O'yna, o'rgan va yangi narsalarni kashf qil. Bu yerda faqat kattalar tanlagan saytlar ochiladi."),
                           content);
    sub->setProperty("muted", true);
    sub->setFont(kt::font(16));
    sub->setWordWrap(true);
    sub->setAlignment(Qt::AlignHCenter);
    l->addWidget(sub);

    auto* searchRow = new QHBoxLayout();
    search_ = new QLineEdit(content);
    search_->setObjectName(QStringLiteral("KidsSearch"));
    search_->setPlaceholderText(tr("Nima haqida bilmoqchisan? Yoz va Enter bos"));
    search_->setAccessibleName(tr("Robin Kids: xavfsiz qidiruv"));
    search_->setFont(kt::font(17));
    search_->setMaximumWidth(kt::scaled(620));
    search_->setMinimumWidth(200); // tor oynada ham qatordan chiqmaydi
    searchRow->addStretch();
    searchRow->addWidget(search_, 1);
    searchRow->addStretch();
    l->addSpacing(6);
    l->addLayout(searchRow);
    connect(search_, &QLineEdit::returnPressed, this, [this] {
        const QUrl u = searchUrl(search_->text());
        if (u.isValid() && !search_->text().trimmed().isEmpty()) {
            emit openUrl(u);
            search_->clear();
        }
    });

    l->addSpacing(16);
    grid_ = new QWidget(content);
    grid_->setAttribute(Qt::WA_TranslucentBackground);
    flow_ = new FlowLayout(grid_);
    flow_->setSpacing(18);
    auto* gridRow = new QHBoxLayout();
    gridRow->addStretch(1);
    gridRow->addWidget(grid_);
    gridRow->addStretch(1);
    l->addLayout(gridRow);
    l->addStretch(1);

    rebuild();
    connect(&KidsMode::instance(), &KidsMode::changed, this, &KidsHome::rebuild);
}

void KidsHome::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    // Tor oynada chetlar kichrayadi, shunda plitkalar va qidiruv sig'adi.
    const int side = width() < 640 ? 16 : 40;
    const int top = height() < 520 ? 20 : 44;
    content_->setContentsMargins(side, top, side, side);
    fitGrid();
}

// Plitkalar markazda tursin: kenglikni to'liq ustunlar soniga moslaymiz.
void KidsHome::fitGrid()
{
    const QList<KidsTile*> all = tiles();
    if (all.isEmpty()) {
        return;
    }
    const int sp = flow_->spacing();
    const int tw = all.first()->width();
    const QMargins m = content_->contentsMargins();
    const int avail = width() - m.left() - m.right() - 24;
    int cols = std::max(1, (avail + sp) / (tw + sp));
    cols = std::min<int>(cols, all.size());
    grid_->setFixedWidth(cols * (tw + sp) - sp);
}

QUrl KidsHome::searchUrl(const QString& text)
{
    const QString q = text.trimmed();
    if (!KidsMode::instance().isAllowed(QUrl(QStringLiteral("https://www.kiddle.co/")))) {
        return {};
    }
    QUrl u(QStringLiteral("https://www.kiddle.co/s.php"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), q);
    u.setQuery(query);
    return u;
}

QList<KidsTile*> KidsHome::tiles() const
{
    return grid_->findChildren<KidsTile*>(QString(), Qt::FindDirectChildrenOnly);
}

void KidsHome::rebuild()
{
    for (KidsTile* t : tiles()) {
        flow_->removeWidget(t);
        t->hide();
        t->setParent(nullptr);
        t->deleteLater();
    }
    const QStringList sites = KidsMode::instance().allowedSites();
    for (const QString& d : sites) {
        const std::string dd = d.toStdString();
        const kids::StarterSite* known = nullptr;
        for (const kids::StarterSite& s : kids::starterSites()) {
            if (s.domain == dd) {
                known = &s;
            }
        }
        KidsTile* t = nullptr;
        if (known) {
            t = new KidsTile(QString::fromStdString(known->name), QString::fromStdString(known->about),
                             QString::fromStdString(known->glyph), d, QUrl(QString::fromStdString(known->url)), grid_);
        } else {
            t = new KidsTile(d, tr("Kattalar qo'shgan sayt"), QString(), d,
                             QUrl(QStringLiteral("https://") + d + QLatin1Char('/')), grid_);
        }
        connect(t, &QAbstractButton::clicked, this, [this, t] { emit openUrl(t->url()); });
        flow_->addWidget(t);
    }
    search_->setVisible(searchUrl(QStringLiteral("x")).isValid());
    fitGrid();
}

void KidsHome::paintEvent(QPaintEvent*)
{
    paintSky(this);
}

// ---------------------------------------------------------------- KidsNotice

KidsNotice::KidsNotice(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("KidsNotice"));
    // Past oynada yoki katta shriftda matn siqilmasin: hammasi aylantiriladigan joyda.
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet(QStringLiteral("QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; }"));
    outer->addWidget(scroll);
    auto* content = new QWidget(scroll);
    content->setAttribute(Qt::WA_TranslucentBackground);
    scroll->setWidget(content);
    auto* l = new QVBoxLayout(content);
    body_ = l;
    l->setContentsMargins(40, 40, 40, 40);
    l->setSpacing(14);
    l->addStretch(1);

    logo_ = new QLabel(this);
    logo_->setAlignment(Qt::AlignHCenter);
    l->addWidget(logo_);

    title_ = new QLabel(this);
    title_->setFont(kt::font(30, QFont::Bold));
    title_->setAlignment(Qt::AlignHCenter);
    title_->setWordWrap(true);
    l->addWidget(title_);

    text_ = new QLabel(this);
    text_->setFont(kt::font(17));
    text_->setAlignment(Qt::AlignHCenter);
    text_->setWordWrap(true);
    text_->setProperty("muted", true);
    l->addWidget(text_);

    site_ = new QLabel(this);
    site_->setFont(kt::font(14));
    site_->setAlignment(Qt::AlignHCenter);
    site_->setProperty("muted", true);
    site_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->addWidget(site_);

    auto* row = new QBoxLayout(QBoxLayout::LeftToRight);
    buttons_ = row;
    row->addStretch();
    back_ = new QPushButton(tr("Orqaga qaytish"), this);
    back_->setObjectName(QStringLiteral("KidsSecondary"));
    back_->setFont(kt::font(16, QFont::DemiBold));
    back_->setCursor(Qt::PointingHandCursor);
    back_->setAccessibleName(tr("Orqaga qaytish"));
    home_ = new QPushButton(tr("Bosh sahifa"), this);
    home_->setObjectName(QStringLiteral("KidsPrimary"));
    home_->setFont(kt::font(16, QFont::DemiBold));
    home_->setCursor(Qt::PointingHandCursor);
    home_->setAccessibleName(tr("Bosh sahifaga qaytish"));
    row->addWidget(back_);
    row->addSpacing(12);
    row->addWidget(home_);
    row->addStretch();
    l->addSpacing(10);
    l->addLayout(row);
    l->addStretch(2);

    connect(back_, &QPushButton::clicked, this, &KidsNotice::backRequested);
    connect(home_, &QPushButton::clicked, this, &KidsNotice::homeRequested);
}

void KidsNotice::showBlocked(const QUrl& url)
{
    kind_ = Kind::Blocked;
    logo_->setPixmap(Icons::logo(96, devicePixelRatioF()));
    title_->setText(tr("Bu sahifa Robin Kids ro'yxatida yo'q"));
    text_->setText(tr("Kattalardan uni ro'yxatga qo'shishni so'ra. Hozircha boshqa qiziq narsani tanla!"));
    site_->setText(url.host().isEmpty() ? QString() : url.host());
    site_->setVisible(!url.host().isEmpty());
    back_->setVisible(true);
    home_->setVisible(true);
    setAccessibleDescription(title_->text() + QStringLiteral(". ") + text_->text());
    home_->setFocus(Qt::OtherFocusReason); // klaviatura bilan darrov Enter bosish mumkin
}

void KidsNotice::showTimeUp()
{
    kind_ = Kind::TimeUp;
    logo_->setPixmap(Icons::logo(96, devicePixelRatioF()));
    title_->setText(tr("Bugungi vaqt tugadi"));
    text_->setText(tr("Bugun internetda yetarlicha vaqt o'tkazding. Ko'zlaringga dam ber, ertaga yana davom etamiz!"));
    site_->setText(tr("Kattalar vaqtni Robin sozlamalaridagi «Robin Kids» qismida o'zgartirishi mumkin."));
    site_->setVisible(true);
    back_->setVisible(false);
    home_->setVisible(false);
    setAccessibleDescription(title_->text() + QStringLiteral(". ") + text_->text());
}

QString KidsNotice::titleText() const
{
    return title_->text();
}

void KidsNotice::paintEvent(QPaintEvent*)
{
    paintSky(this);
}

void KidsNotice::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    fitLayout();
}

// Tor yoki past oynada: tugmalar ustma-ust, chetlar kichikroq, rasm yashirinadi.
void KidsNotice::fitLayout()
{
    // Ikki tugma yonma-yon sig'masa — ustma-ust.
    const int row = back_->sizeHint().width() + home_->sizeHint().width() + 12 + 2 * 40;
    const bool narrow = width() < row;
    buttons_->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    const bool low = height() < 500;
    logo_->setVisible(!low);
    const int side = narrow ? 16 : 40;
    body_->setContentsMargins(side, low ? 16 : 40, side, low ? 16 : 40);
}

} // namespace robin
