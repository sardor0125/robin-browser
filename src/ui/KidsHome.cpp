#include "KidsHome.h"

#include "FlowLayout.h"

#include <algorithm>
#include "Icons.h"
#include "KidsMode.h"
#include "KidsRules.h"
#include "KidsTheme.h"

#include <QEnterEvent>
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
    setAccessibleName(name);
    setAccessibleDescription(about);
    setToolTip(domain);
    setFixedSize(sizeHint());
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

void KidsTile::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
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
        p.setPen(QPen(kt::colors().matn, 3));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(-2, -2, 2, 2), 28, 28);
    }
    // Belgi: oq doira ichida rangli
    const QPointF c(r.center().x(), r.top() + 52);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawEllipse(c, 36, 36);
    const QString letter = domain_.isEmpty() ? QString() : domain_.left(1).toUpper();
    kt::paintGlyph(p, QRectF(c.x() - 25, c.y() - 25, 50, 50), glyph_, base, letter);
    // Nom va izoh (oq matn)
    p.setPen(Qt::white);
    p.setFont(kt::font(19, QFont::Bold));
    const QRectF nameR(r.left() + 10, r.top() + 96, r.width() - 20, 28);
    p.drawText(nameR, Qt::AlignCenter, p.fontMetrics().elidedText(text(), Qt::ElideRight, int(nameR.width())));
    p.setFont(kt::font(13));
    const QRectF aboutR(r.left() + 12, r.top() + 124, r.width() - 24, 36);
    p.drawText(aboutR, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, about_);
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
    l->setContentsMargins(40, 44, 40, 40);
    l->setSpacing(14);
    scroll->setWidget(content);

    auto* hello = new QLabel(tr("Salom! Bugun nima qilamiz?"), content);
    hello->setObjectName(QStringLiteral("KidsHello"));
    hello->setFont(kt::font(34, QFont::Bold));
    hello->setAlignment(Qt::AlignHCenter);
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
    search_->setAccessibleName(tr("Bolalar uchun xavfsiz qidiruv"));
    search_->setFont(kt::font(17));
    search_->setMaximumWidth(620);
    search_->setMinimumWidth(320);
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
    const int avail = width() - 2 * 40 - 24;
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
    auto* l = new QVBoxLayout(this);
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

    auto* row = new QHBoxLayout();
    row->addStretch();
    back_ = new QPushButton(tr("Orqaga qaytish"), this);
    back_->setObjectName(QStringLiteral("KidsSecondary"));
    back_->setFont(kt::font(16, QFont::DemiBold));
    back_->setCursor(Qt::PointingHandCursor);
    home_ = new QPushButton(tr("Bosh sahifa"), this);
    home_->setObjectName(QStringLiteral("KidsPrimary"));
    home_->setFont(kt::font(16, QFont::DemiBold));
    home_->setCursor(Qt::PointingHandCursor);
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
    title_->setText(tr("Bu sahifa bolalar ro'yxatida yo'q"));
    text_->setText(tr("Kattalardan uni ro'yxatga qo'shishni so'ra. Hozircha boshqa qiziq narsani tanla!"));
    site_->setText(url.host().isEmpty() ? QString() : url.host());
    site_->setVisible(!url.host().isEmpty());
    back_->setVisible(true);
    home_->setVisible(true);
}

void KidsNotice::showTimeUp()
{
    kind_ = Kind::TimeUp;
    logo_->setPixmap(Icons::logo(96, devicePixelRatioF()));
    title_->setText(tr("Bugungi vaqt tugadi"));
    text_->setText(tr("Bugun internetda yetarlicha vaqt o'tkazding. Ko'zlaringga dam ber, ertaga yana davom etamiz!"));
    site_->setText(tr("Kattalar vaqtni Robin sozlamalaridagi «Bolalar bo'limi» qismida o'zgartirishi mumkin."));
    site_->setVisible(true);
    back_->setVisible(false);
    home_->setVisible(false);
}

QString KidsNotice::titleText() const
{
    return title_->text();
}

void KidsNotice::paintEvent(QPaintEvent*)
{
    paintSky(this);
}

} // namespace robin
