#include "NewTabPage.h"

#include "Icons.h"
#include "LiveCards.h"
#include "Settings.h"
#include "Storage.h"
#include "Suggestions.h"
#include "Theme.h"
#include "UrlInput.h"

#include <QStyle>
#include <QAbstractButton>
#include <QAction>
#include <QActionGroup>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QTimer>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace robin {

namespace {

struct ResumeInfo {
    QString label;
    int count = 0;
};
ResumeInfo& resumeInfo()
{
    static ResumeInfo r;
    return r;
}
QList<QPointer<NewTabPage>>& pages()
{
    static QList<QPointer<NewTabPage>> p;
    return p;
}

QColor letterColor(const QString& key)
{
    static const QColor ranglar[] = {QColor("#2F6BFF"), QColor("#E5484D"), QColor("#2E9E6A"),
                                     QColor("#8E5CF7"), QColor("#E5762E"), QColor("#1F9CB8")};
    const uint h = qHash(key.toLower());
    return ranglar[h % 6];
}

QPixmap cachedFavicon(const QString& url)
{
    const QString host = QUrl(url).host();
    if (host.isEmpty()) {
        return {};
    }
    const QString path = QDir(Settings::profileDir()).filePath(QStringLiteral("favicons/") + host + QStringLiteral(".png"));
    QPixmap px;
    if (QFile::exists(path)) {
        px.load(path);
    }
    return px;
}

// Bitta tezkor havola: yumaloq kvadrat ichida belgi, ostida nom.
class QuickLinkTile : public QAbstractButton {
public:
    QuickLinkTile(const QString& title, const QString& url, bool isAdd, QWidget* parent)
        : QAbstractButton(parent), title_(title), url_(url), add_(isAdd)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setFixedSize(112, 118);
        setToolTip(isAdd ? tr("Tezkor havola qo'shish") : QStringLiteral("%1\n%2").arg(title, url));
        setAccessibleName(isAdd ? tr("Tezkor havola qo'shish") : title);
        icon_ = isAdd ? QPixmap() : cachedFavicon(url);
        setAttribute(Qt::WA_Hover);
    }
    QString url() const { return url_; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const Palette& pal = Theme::instance().palette();
        const bool d = pal.qorongi;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRect tile((width() - 84) / 2, 4, 84, 76);
        QColor bg = d ? QColor(23, 29, 44, 220) : QColor(255, 255, 255, 235);
        if (underMouse()) {
            bg = d ? QColor(38, 47, 69, 235) : QColor(233, 238, 247, 245);
        }
        if (isDown()) {
            bg = d ? QColor(45, 56, 82, 240) : QColor(220, 228, 242, 250);
        }
        p.setPen(QPen(hasFocus() ? pal.urgu : (d ? QColor("#3A4560") : pal.chegara), hasFocus() ? 2 : 1));
        p.setBrush(bg);
        p.drawRoundedRect(QRectF(tile).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);

        const QRect ic(tile.center().x() - 18, tile.center().y() - 18, 36, 36);
        if (add_) {
            Icons::get(Ic::Plus, d ? QColor("#F4F7FF") : pal.matn).paint(&p, ic.adjusted(4, 4, -4, -4));
        } else if (!icon_.isNull()) {
            p.drawPixmap(ic.adjusted(2, 2, -2, -2), icon_);
        } else {
            // Belgi yo'q — nomning birinchi harfi rangli doirada.
            p.setPen(Qt::NoPen);
            p.setBrush(letterColor(QUrl(url_).host()));
            p.drawRoundedRect(ic, 10, 10);
            QFont f = Theme::instance().uiFont(18, QFont::DemiBold);
            p.setFont(f);
            p.setPen(Qt::white);
            const QString harf = title_.trimmed().isEmpty() ? QStringLiteral("?") : title_.trimmed().left(1).toUpper();
            p.drawText(ic, Qt::AlignCenter, harf);
        }
        QFont f = Theme::instance().uiFont(15);
        p.setFont(f);
        p.setPen(d ? QColor("#F4F7FF") : pal.matn);
        const QString nom = add_ ? tr("Qo'shish") : title_;
        p.drawText(QRect(0, tile.bottom() + 8, width(), 22), Qt::AlignHCenter | Qt::AlignTop,
                   p.fontMetrics().elidedText(nom, Qt::ElideRight, width() - 8));
    }

private:
    QString title_;
    QString url_;
    bool add_;
    QPixmap icon_;
};

bool linkDialog(QWidget* parent, const QString& heading, QString& title, QString& url)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(heading);
    dlg.setMinimumWidth(420);
    auto* form = new QFormLayout(&dlg);
    form->setContentsMargins(20, 20, 20, 16);
    form->setSpacing(12);
    auto* t = new QLineEdit(title, &dlg);
    auto* u = new QLineEdit(url, &dlg);
    t->setPlaceholderText(QObject::tr("Masalan: Kun.uz"));
    u->setPlaceholderText(QObject::tr("Masalan: kun.uz"));
    form->addRow(QObject::tr("Nomi"), t);
    form->addRow(QObject::tr("Manzil"), u);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    bb->button(QDialogButtonBox::Ok)->setText(QObject::tr("Saqlash"));
    bb->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("Primary"));
    bb->button(QDialogButtonBox::Cancel)->setText(QObject::tr("Bekor qilish"));
    form->addRow(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    u->setFocus();
    if (dlg.exec() != QDialog::Accepted) {
        return false;
    }
    const auto r = UrlInput::resolve(u->text(), QString());
    if (r.kind != UrlInputResult::Kind::Manzil) {
        return false;
    }
    url = r.url.toString();
    title = t->text().trimmed().isEmpty() ? r.url.host() : t->text().trimmed();
    return true;
}

} // namespace

// ------------------------------------------------------------------

namespace {

// Fon rasmi butun dastur uchun bir marta o'qiladi (har yangi varaqda 1.4 MB PNG qayta o'qilmasin).
const QPixmap& wallpaperSource()
{
    static const QPixmap px(QStringLiteral(":/robin/assets/Robin_Wallpaper.png"));
    return px;
}

// Oyna o'lchamiga moslangan nusxa ham umumiy: barcha yangi varaqlar bir xil o'lchamda.
// Sifatli (silliq) masshtablash qimmat, shuning uchun o'lcham o'zgarganda avval tez chiziladi,
// sifatli nusxa esa o'lcham to'xtagach tayyorlanadi.
struct ScaledWallpaper {
    QPixmap pixmap;
    QSize forSize;
};

ScaledWallpaper& scaledCache()
{
    static ScaledWallpaper c;
    return c;
}

const QPixmap* scaledWallpaper(const QSize& target)
{
    return scaledCache().forSize == target ? &scaledCache().pixmap : nullptr;
}

void buildScaledWallpaper(const QSize& target, qreal dpr)
{
    ScaledWallpaper& c = scaledCache();
    if (c.forSize == target) {
        return;
    }
    const QPixmap s = wallpaperSource().scaled(target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QRect crop((s.width() - target.width()) / 2, (s.height() - target.height()) / 2, target.width(),
                     target.height());
    c.pixmap = s.copy(crop);
    c.pixmap.setDevicePixelRatio(dpr);
    c.forSize = target;
}

// Tez (sifati pastroq) chizish: manba rasmdan kerakli qismini to'g'ridan-to'g'ri cho'zib chizadi.
void drawWallpaperFast(QPainter& p, const QRect& dst)
{
    const QPixmap& src = wallpaperSource();
    const qreal k = std::max(qreal(dst.width()) / src.width(), qreal(dst.height()) / src.height());
    const QSizeF part(dst.width() / k, dst.height() / k);
    const QRectF from((src.width() - part.width()) / 2, (src.height() - part.height()) / 2, part.width(), part.height());
    p.drawPixmap(QRectF(dst), src, from);
}

} // namespace

NewTabPage::NewTabPage(bool maxfiy, QWidget* parent)
    : QWidget(parent), maxfiy_(maxfiy)
{
    setObjectName(QStringLiteral("NewTabPage"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    pages().append(this);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(24, 24, 24, 24);
    outer->setSpacing(0);
    outer->addStretch(5);

    // Logotip va so'z belgisi
    auto* brand = new QHBoxLayout();
    brand->setSpacing(18);
    brand->addStretch(1);
    logo_ = new QLabel(this);
    logo_->setFixedSize(100, 100);
    logo_->setAccessibleName(QStringLiteral("Robin"));
    wordmark_ = new QLabel(QStringLiteral("Robin"), this);
    wordmark_->setObjectName(QStringLiteral("Wordmark"));
    brand->addWidget(logo_);
    brand->addWidget(wordmark_);
    brand->addStretch(1);
    outer->addLayout(brand);
    outer->addSpacing(36);

    // Qidiruv maydoni
    searchFrame_ = new QFrame(this);
    searchFrame_->setObjectName(QStringLiteral("NtpSearch"));
    searchFrame_->setFixedHeight(58);
    auto* sl = new QHBoxLayout(searchFrame_);
    sl->setContentsMargins(22, 0, 22, 0);
    sl->setSpacing(14);
    searchIcon_ = new QLabel(searchFrame_);
    searchIcon_->setFixedSize(22, 22);
    edit_ = new QLineEdit(searchFrame_);
    edit_->setObjectName(QStringLiteral("NtpSearchEdit"));
    edit_->setPlaceholderText(tr("Qidiruv yoki manzil kiriting"));
    edit_->setAccessibleName(tr("Qidiruv yoki manzil"));
    edit_->installEventFilter(this);
    hint_ = new QLabel(QStringLiteral("Ctrl + L"), searchFrame_);
    hint_->setObjectName(QStringLiteral("NtpHint"));
    sl->addWidget(searchIcon_);
    sl->addWidget(edit_, 1);
    sl->addWidget(hint_);
    auto* sh = new QHBoxLayout();
    sh->addStretch(1);
    sh->addWidget(searchFrame_, 0);
    sh->addStretch(1);
    outer->addLayout(sh);
    outer->addSpacing(44);

    suggestions_ = new Suggestions(edit_, this);
    connect(suggestions_, &Suggestions::committed, this, [this](const Suggestion& s) {
        if (s.kind == Suggestion::Kind::Varaq) {
            emit tabRequested(s.tabIndex);
        } else {
            emit openUrl(QUrl(s.url));
        }
    });

    // Tezkor havolalar yoki maxfiy oyna izohi
    linksRow_ = new QWidget(this);
    linksLayout_ = new QHBoxLayout(linksRow_);
    linksLayout_->setContentsMargins(0, 0, 0, 0);
    linksLayout_->setSpacing(18);
    auto* lh = new QHBoxLayout();
    lh->addStretch(1);
    lh->addWidget(linksRow_);
    lh->addStretch(1);
    outer->addLayout(lh);
    if (maxfiy_) {
        privateInfo_ = new QLabel(this);
        privateInfo_->setObjectName(QStringLiteral("PrivateInfo"));
        privateInfo_->setWordWrap(true);
        privateInfo_->setMaximumWidth(600);
        privateInfo_->setAlignment(Qt::AlignHCenter);
        privateInfo_->setText(
            tr("<b>Maxfiy oyna</b><br>Bu oynadagi tarix, cookie fayllar va forma ma'lumotlari faqat xotirada "
               "turadi va oyna yopilganda o'chiriladi. Yuklab olingan fayllar va xatcho'plar diskda qoladi. "
               "IP manzilingiz va tarmoq egasi uchun faolligingiz yashirilmaydi."));
        auto* ph = new QHBoxLayout();
        ph->addStretch(1);
        ph->addWidget(privateInfo_);
        ph->addStretch(1);
        outer->addLayout(ph);
        linksRow_->hide();
    } else {
        // Jonli bosh sahifa: foydalanuvchi o'zi qo'shgan qiymatlar (bo'lmasa — ko'rinmaydi).
        live_ = new LiveBoard(this);
        connect(live_, &LiveBoard::openUrl, this, &NewTabPage::openUrl);
        outer->addSpacing(28);
        outer->addWidget(live_, 0, Qt::AlignHCenter);
    }
    outer->addStretch(7);

    // Pastki o'ng burchakdagi sozlash tugmasi
    customize_ = new QToolButton(this);
    customize_->setObjectName(QStringLiteral("NtpCustomize"));
    customize_->setFixedSize(44, 44);
    customize_->setIconSize(QSize(20, 20));
    customize_->setToolTip(tr("Yangi varaqni sozlash"));
    customize_->setAccessibleName(tr("Yangi varaqni sozlash"));
    customize_->setCursor(Qt::PointingHandCursor);
    connect(customize_, &QToolButton::clicked, this, &NewTabPage::showCustomizeMenu);

    // «Davom etish» qatori
    resume_ = new QFrame(this);
    resume_->setObjectName(QStringLiteral("ResumeBar"));
    auto* rl = new QHBoxLayout(resume_);
    rl->setContentsMargins(16, 8, 8, 8);
    rl->setSpacing(12);
    resumeText_ = new QLabel(resume_);
    resumeText_->setObjectName(QStringLiteral("ResumeText"));
    resumeButton_ = new QPushButton(tr("Davom etish"), resume_);
    resumeButton_->setObjectName(QStringLiteral("ResumeButton"));
    resumeButton_->setCursor(Qt::PointingHandCursor);
    resumeClose_ = new QToolButton(resume_);
    resumeClose_->setObjectName(QStringLiteral("ResumeClose"));
    resumeClose_->setToolTip(tr("Yopish"));
    resumeClose_->setAccessibleName(tr("Davom etish taklifini yopish"));
    rl->addWidget(resumeText_);
    rl->addWidget(resumeButton_);
    rl->addWidget(resumeClose_);
    connect(resumeButton_, &QPushButton::clicked, this, &NewTabPage::resumeRequested);
    connect(resumeClose_, &QToolButton::clicked, this, &NewTabPage::resumeDismissed);

    connect(&Theme::instance(), &Theme::changed, this, &NewTabPage::restyle);
    connect(&Storage::instance(), &Storage::quickLinksChanged, this, &NewTabPage::rebuildLinks);
    connect(&Settings::instance(), &Settings::changed, this, [this](const QString& key) {
        if (key == QLatin1String("ui/ntpBackground") || key.startsWith(QLatin1String("ntp/"))) {
            rebuildLinks();
            update();
        }
    });
    rebuildLinks();
    restyle();
    updateResume();
}

void NewTabPage::focusSearch()
{
    edit_->setFocus(Qt::ShortcutFocusReason);
    edit_->selectAll();
}

void NewTabPage::setResumeInfo(const QString& label, int tabCount)
{
    resumeInfo() = {label, tabCount};
    for (const auto& p : pages()) {
        if (p) {
            p->updateResume();
        }
    }
}

void NewTabPage::clearResumeInfo()
{
    setResumeInfo(QString(), 0);
}

void NewTabPage::updateResume()
{
    const ResumeInfo& r = resumeInfo();
    const bool show = !maxfiy_ && r.count > 0;
    if (show) {
        resumeText_->setText(tr("%1 · %2 ta varaq").arg(r.label).arg(r.count));
    }
    resume_->setVisible(show);
    layoutOverlays();
}

void NewTabPage::restyle()
{
    const Palette& pal = Theme::instance().palette();
    const qreal dpr = devicePixelRatioF();
    logo_->setPixmap(Icons::logo(100, dpr));
    const bool qorongiFon = pal.qorongi || maxfiy_;
    QFont wf = Theme::instance().uiFont(68, QFont::DemiBold);
    wf.setLetterSpacing(QFont::PercentageSpacing, 98);
    wordmark_->setFont(wf);
    QPalette wp = wordmark_->palette();
    wp.setColor(QPalette::WindowText, qorongiFon ? QColor("#FFFFFF") : pal.matn);
    wordmark_->setPalette(wp);
    // Uslublar jadvali shriftni ham bekor qiladi, shuning uchun o'lcham shu yerda beriladi.
    wordmark_->setStyleSheet(QStringLiteral("color: %1; background: transparent; font-size: 68px; font-weight: 600;")
                                 .arg(qorongiFon ? QStringLiteral("#FFFFFF") : pal.matn.name()));
    searchIcon_->setPixmap(Icons::get(Ic::Search, qorongiFon ? QColor("#F4F7FF") : pal.matn).pixmap(QSize(22, 22), dpr));
    customize_->setIcon(Icons::get(Ic::Sliders, qorongiFon ? QColor("#F4F7FF") : pal.matn));
    resumeClose_->setIcon(Icons::get(Ic::Close, pal.yordamchiMatn));
    if (privateInfo_) {
        privateInfo_->setStyleSheet(QStringLiteral("color: #C3CCDD; font-size: 15px; background: transparent;"));
    }
    update();
}

void NewTabPage::rebuildLinks()
{
    while (QLayoutItem* it = linksLayout_->takeAt(0)) {
        delete it->widget();
        delete it;
    }
    if (maxfiy_) {
        return;
    }
    const bool show = Settings::instance().raw().value(QStringLiteral("ntp/showLinks"), true).toBool();
    linksRow_->setVisible(show);
    if (!show) {
        return;
    }
    const QList<QuickLink> links = Storage::instance().quickLinks();
    for (int i = 0; i < links.size(); ++i) {
        auto* tile = new QuickLinkTile(links[i].title, links[i].url, false, linksRow_);
        const QUrl u(links[i].url);
        connect(tile, &QAbstractButton::clicked, this, [this, u] { emit openUrl(u); });
        tile->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(tile, &QWidget::customContextMenuRequested, this, [this, i, tile, n = links.size()](const QPoint& pos) {
            QMenu m(this);
            QAction* open = m.addAction(tr("Ochish"));
            QAction* edit = m.addAction(Icons::get(Ic::Edit), tr("Tahrirlash…"));
            m.addSeparator();
            QAction* left = m.addAction(tr("Chapga surish"));
            QAction* right = m.addAction(tr("O'ngga surish"));
            left->setEnabled(i > 0);
            right->setEnabled(i < n - 1);
            m.addSeparator();
            QAction* del = m.addAction(Icons::get(Ic::Trash), tr("O'chirish"));
            QAction* a = m.exec(tile->mapToGlobal(pos));
            QList<QuickLink> l = Storage::instance().quickLinks();
            if (a == open) {
                emit openUrl(QUrl(l.value(i).url));
            } else if (a == edit) {
                editLink(i);
            } else if (a == left && i > 0) {
                l.swapItemsAt(i, i - 1);
                Storage::instance().setQuickLinks(l);
            } else if (a == right && i < l.size() - 1) {
                l.swapItemsAt(i, i + 1);
                Storage::instance().setQuickLinks(l);
            } else if (a == del) {
                l.removeAt(i);
                Storage::instance().setQuickLinks(l);
            }
        });
        linksLayout_->addWidget(tile);
    }
    if (links.size() < 10) {
        auto* add = new QuickLinkTile(QString(), QString(), true, linksRow_);
        connect(add, &QAbstractButton::clicked, this, [this] { editLink(-1); });
        linksLayout_->addWidget(add);
    }
}

void NewTabPage::editLink(int index)
{
    QList<QuickLink> l = Storage::instance().quickLinks();
    QString title = index >= 0 ? l.value(index).title : QString();
    QString url = index >= 0 ? l.value(index).url : QString();
    if (!linkDialog(this, index >= 0 ? tr("Tezkor havolani tahrirlash") : tr("Tezkor havola qo'shish"), title, url)) {
        return;
    }
    if (index >= 0 && index < l.size()) {
        l[index] = {title, url};
    } else {
        l.append({title, url});
    }
    Storage::instance().setQuickLinks(l);
}

void NewTabPage::showCustomizeMenu()
{
    QMenu m(this);
    auto* bgGroup = new QActionGroup(&m);
    QAction* wp = m.addAction(tr("Fon: Robin rasmi"));
    QAction* plain = m.addAction(tr("Fon: oddiy"));
    wp->setCheckable(true);
    plain->setCheckable(true);
    bgGroup->addAction(wp);
    bgGroup->addAction(plain);
    const bool isWp = Settings::instance().ntpBackground() != QLatin1String("gradient");
    wp->setChecked(isWp);
    plain->setChecked(!isWp);
    m.addSeparator();
    QAction* links = m.addAction(tr("Tezkor havolalarni ko'rsatish"));
    links->setCheckable(true);
    links->setChecked(Settings::instance().raw().value(QStringLiteral("ntp/showLinks"), true).toBool());
    QAction* addLink = m.addAction(Icons::get(Ic::Plus), tr("Tezkor havola qo'shish…"));
    m.addSeparator();
    QMenu* theme = m.addMenu(tr("Mavzu"));
    auto* tg = new QActionGroup(theme);
    const QString cur = Settings::instance().theme();
    for (const auto& [key, name] : {std::pair{QStringLiteral("system"), tr("Tizim bo'yicha")},
                                    std::pair{QStringLiteral("light"), tr("Yorug'")},
                                    std::pair{QStringLiteral("dark"), tr("Qorong'i")}}) {
        QAction* a = theme->addAction(name);
        a->setCheckable(true);
        a->setChecked(cur == key);
        a->setData(key);
        tg->addAction(a);
    }
    if (maxfiy_) {
        links->setEnabled(false);
        addLink->setEnabled(false);
    }
    QAction* a = m.exec(customize_->mapToGlobal(QPoint(customize_->width(), 0)) - QPoint(m.sizeHint().width(), m.sizeHint().height() + 8));
    if (!a) {
        return;
    }
    if (a == wp) {
        Settings::instance().setNtpBackground(QStringLiteral("wallpaper"));
    } else if (a == plain) {
        Settings::instance().setNtpBackground(QStringLiteral("gradient"));
    } else if (a == links) {
        Settings::instance().raw().setValue(QStringLiteral("ntp/showLinks"), links->isChecked());
        rebuildLinks();
    } else if (a == addLink) {
        editLink(-1);
    } else if (a->data().isValid()) {
        Settings::instance().setTheme(a->data().toString());
    }
    update();
}

bool NewTabPage::eventFilter(QObject* obj, QEvent* e)
{
    if (obj == edit_) {
        if (e->type() == QEvent::FocusIn || e->type() == QEvent::FocusOut) {
            searchFrame_->setProperty("focused", e->type() == QEvent::FocusIn);
            searchFrame_->style()->unpolish(searchFrame_);
            searchFrame_->style()->polish(searchFrame_);
        }
    }
    return QWidget::eventFilter(obj, e);
}

void NewTabPage::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    // Qidiruv maydoni 560–720 px; tor oynada chetlardan 24 px qoladi.
    const int w = std::clamp(static_cast<int>(width() * 0.62), std::min(560, width() - 48), 720);
    searchFrame_->setFixedWidth(std::max(280, w));
    hint_->setVisible(w >= 460);
    if (privateInfo_) {
        privateInfo_->setFixedWidth(std::max(280, std::min(620, width() - 64)));
    }
    layoutOverlays();
}

void NewTabPage::layoutOverlays()
{
    customize_->move(width() - customize_->width() - 24, height() - customize_->height() - 24);
    customize_->raise();
    if (!resume_->isHidden()) {
        resume_->adjustSize();
        const int rw = std::min(resume_->sizeHint().width(), width() - 140);
        resume_->resize(rw, resume_->sizeHint().height());
        resume_->move((width() - rw) / 2, height() - resume_->height() - 28);
        resume_->raise();
    }
}

void NewTabPage::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const Palette& pal = Theme::instance().palette();
    const bool useWallpaper = !maxfiy_ && pal.qorongi && Settings::instance().ntpBackground() != QLatin1String("gradient")
                              && !wallpaperSource().isNull();
    if (useWallpaper) {
        // «Cover» kesish: rasm cho'zilmaydi va takrorlanmaydi, markaz saqlanadi.
        // Rasm bir marta o'qiladi va kesilgan nusxasi hamma varaqlar uchun umumiy.
        const qreal dpr = devicePixelRatioF();
        const QSize target = size() * dpr;
        if (const QPixmap* ready = scaledWallpaper(target)) {
            p.drawPixmap(0, 0, *ready);
            return;
        }
        drawWallpaperFast(p, rect());
        if (!wallpaperTimer_) {
            wallpaperTimer_ = new QTimer(this);
            wallpaperTimer_->setSingleShot(true);
            wallpaperTimer_->setInterval(180);
            connect(wallpaperTimer_, &QTimer::timeout, this, [this] {
                buildScaledWallpaper(size() * devicePixelRatioF(), devicePixelRatioF());
                update();
            });
        }
        wallpaperTimer_->start();
        return;
    }
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = rect();
    if (maxfiy_) {
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0, QColor("#0B0E16"));
        g.setColorAt(1, QColor("#1A1330"));
        p.fillRect(r, g);
        QRadialGradient rg(QPointF(r.width() * 0.8, r.height() * 1.05), r.width() * 0.7);
        rg.setColorAt(0, QColor(181, 140, 255, 70));
        rg.setColorAt(1, QColor(181, 140, 255, 0));
        p.fillRect(r, rg);
        return;
    }
    if (pal.qorongi) {
        QLinearGradient g(r.topLeft(), r.bottomLeft());
        g.setColorAt(0, QColor("#0B0E16"));
        g.setColorAt(1, QColor("#0E1426"));
        p.fillRect(r, g);
        QRadialGradient rg(QPointF(r.width() * 0.75, r.height() * 1.1), r.width() * 0.75);
        rg.setColorAt(0, QColor(31, 85, 214, 90));
        rg.setColorAt(1, QColor(31, 85, 214, 0));
        p.fillRect(r, rg);
        return;
    }
    // Yorug' mavzu: och fon, pastda yumshoq kobalt va iliq nur.
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    g.setColorAt(0, QColor("#F6F8FC"));
    g.setColorAt(1, QColor("#E8EEF9"));
    p.fillRect(r, g);
    QRadialGradient blue(QPointF(r.width() * 0.82, r.height() * 1.08), r.width() * 0.6);
    blue.setColorAt(0, QColor(23, 84, 209, 55));
    blue.setColorAt(1, QColor(23, 84, 209, 0));
    p.fillRect(r, blue);
    QRadialGradient warm(QPointF(r.width() * 0.12, r.height() * 1.12), r.width() * 0.45);
    warm.setColorAt(0, QColor(226, 83, 26, 32));
    warm.setColorAt(1, QColor(226, 83, 26, 0));
    p.fillRect(r, warm);
}

} // namespace robin
