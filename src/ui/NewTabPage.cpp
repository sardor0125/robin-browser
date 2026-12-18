#include "NewTabPage.h"

#include "Notice.h"

#include "DesignPicker.h"
#include "Icons.h"
#include "LiveCards.h"
#include "Settings.h"
#include "Storage.h"
#include "Suggestions.h"
#include "Theme.h"
#include "UrlInput.h"

#include <QApplication>
#include <algorithm>
#include <cmath>
#include <QWheelEvent>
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
#include <QHash>
#include <QSpacerItem>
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

// Bitta tezkor havola. Shakli dizaynga qarab: yumaloq kvadrat (nomi pastida),
// gorizontal tugma (ikonka chapda, nom o'ngda) yoki doira (nomi pastida).
class QuickLinkTile : public QAbstractButton {
public:
    QuickLinkTile(const QString& title, const QString& url, bool isAdd, LinkShape shape, QWidget* parent)
        : QAbstractButton(parent), title_(title), url_(url), add_(isAdd), shape_(shape)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setToolTip(isAdd ? tr("Tezkor havola qo'shish") : QStringLiteral("%1\n%2").arg(title, url));
        setAccessibleName(isAdd ? tr("Tezkor havola qo'shish") : title);
        icon_ = isAdd ? QPixmap() : cachedFavicon(url);
        setAttribute(Qt::WA_Hover);
        switch (shape_) {
        case LinkShape::Kvadrat:
            setFixedSize(112, 118);
            break;
        case LinkShape::Doira:
            setFixedSize(100, 112);
            break;
        case LinkShape::Tugma: {
            const QFontMetrics fm(Theme::instance().uiFont(15, QFont::Medium));
            const int w = 14 + 26 + 10 + fm.horizontalAdvance(nom()) + 18;
            setFixedSize(std::clamp(w, 132, 236), 50);
            break;
        }
        }
    }
    QString url() const { return url_; }

protected:
    QString nom() const { return add_ ? tr("Qo'shish") : title_; }

    QColor fon() const
    {
        const NtpLook& n = Theme::instance().ntp();
        if (isDown()) {
            return n.kartaBosilgan;
        }
        return underMouse() ? n.kartaHover : n.kartaFon;
    }

    // Nom yorug' bo'lsa (to'q fon ustida), o'qilishi uchun ostiga yengil soya.
    static void drawName(QPainter& p, const QRect& r, int flags, const QString& text, const QColor& c, bool soya)
    {
        if (soya) {
            p.setPen(QColor(0, 0, 0, 120));
            p.drawText(r.translated(0, 1), flags, text);
        }
        p.setPen(c);
        p.drawText(r, flags, text);
    }

    void drawIcon(QPainter& p, const QRect& ic, const QColor& plusColor)
    {
        if (add_) {
            Icons::get(Ic::Plus, plusColor).paint(&p, ic.adjusted(4, 4, -4, -4));
        } else if (!icon_.isNull()) {
            p.drawPixmap(ic.adjusted(2, 2, -2, -2), icon_);
        } else {
            // Belgi yo'q — nomning birinchi harfi rangli kvadratchada.
            p.setPen(Qt::NoPen);
            p.setBrush(letterColor(QUrl(url_).host()));
            p.drawRoundedRect(ic, ic.width() * 0.28, ic.width() * 0.28);
            QFont f = Theme::instance().uiFont(ic.height() >= 32 ? 18 : 14, QFont::DemiBold);
            p.setFont(f);
            p.setPen(Qt::white);
            const QString harf = title_.trimmed().isEmpty() ? QStringLiteral("?") : title_.trimmed().left(1).toUpper();
            p.drawText(ic, Qt::AlignCenter, harf);
        }
    }

    static void drawSoftShadow(QPainter& p, const QRectF& r, qreal radius)
    {
        p.setPen(Qt::NoPen);
        for (int i = 3; i >= 1; --i) {
            p.setBrush(QColor(20, 34, 58, 7 + 3 * (3 - i)));
            p.drawRoundedRect(r.adjusted(-i, -i + 2, i, i + 2), radius + i, radius + i);
        }
    }

    void paintEvent(QPaintEvent*) override
    {
        const Palette& pal = Theme::instance().palette();
        const NtpLook& n = Theme::instance().ntp();
        const bool original = Theme::instance().isOriginal();
        const bool nomSoyasi = !original && n.matn.lightness() > 150;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QPen chegara(hasFocus() ? pal.urgu : n.kartaChegara, hasFocus() ? 2 : 1);

        if (shape_ == LinkShape::Tugma) {
            const QRectF r = QRectF(rect()).adjusted(3.5, 3.5, -3.5, -5.5);
            if (n.soya) {
                drawSoftShadow(p, r, n.kartaRadius);
            }
            p.setPen(chegara);
            p.setBrush(fon());
            p.drawRoundedRect(r, n.kartaRadius, n.kartaRadius);
            const QRect ic(int(r.left()) + 12, int(r.center().y()) - 12, 24, 24);
            drawIcon(p, ic, n.kartaMatn);
            QFont f = Theme::instance().uiFont(15, QFont::Medium);
            p.setFont(f);
            const QRect tr(ic.right() + 10, int(r.top()), int(r.right()) - ic.right() - 10 - 12, int(r.height()));
            p.setPen(n.kartaMatn);
            p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(nom(), Qt::ElideRight, tr.width()));
            return;
        }

        if (shape_ == LinkShape::Doira) {
            const QRectF c((width() - 68) / 2.0, 4, 68, 68);
            if (n.soya || !original) {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(60, 30, 10, 26));
                p.drawEllipse(c.adjusted(-1, 1, 1, 3));
            }
            p.setPen(chegara);
            p.setBrush(fon());
            p.drawEllipse(c.adjusted(0.5, 0.5, -0.5, -0.5));
            const QRect ic(int(c.center().x()) - 16, int(c.center().y()) - 16, 32, 32);
            drawIcon(p, ic, n.kartaMatn);
            QFont f = Theme::instance().uiFont(14, QFont::DemiBold);
            p.setFont(f);
            drawName(p, QRect(0, int(c.bottom()) + 8, width(), 22), Qt::AlignHCenter | Qt::AlignTop,
                     p.fontMetrics().elidedText(nom(), Qt::ElideRight, width() - 6), n.matn, nomSoyasi);
            return;
        }

        // Kvadrat: Original'da avvalgi o'lcham va ranglar.
        const QRect tile((width() - 84) / 2, 4, 84, 76);
        p.setPen(chegara);
        p.setBrush(fon());
        p.drawRoundedRect(QRectF(tile).adjusted(0.5, 0.5, -0.5, -0.5), n.kartaRadius, n.kartaRadius);
        const QRect ic(tile.center().x() - 18, tile.center().y() - 18, 36, 36);
        drawIcon(p, ic, n.matn);
        QFont f = Theme::instance().uiFont(15);
        p.setFont(f);
        drawName(p, QRect(0, tile.bottom() + 8, width(), 22), Qt::AlignHCenter | Qt::AlignTop,
                 p.fontMetrics().elidedText(nom(), Qt::ElideRight, width() - 8), n.matn, nomSoyasi);
    }

private:
    QString title_;
    QString url_;
    bool add_;
    LinkShape shape_;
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

// Tezkor havolalar maydoni: tugmalar qatorlarga o'raladi, markazda yoki chapda.
class QuickLinksArea : public QWidget {
public:
    explicit QuickLinksArea(QWidget* parent) : QWidget(parent)
    {
        QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
        sp.setHeightForWidth(true);
        setSizePolicy(sp);
    }

    void setTiles(const QList<QWidget*>& tiles, int hGap, int vGap)
    {
        tiles_ = tiles;
        hGap_ = hGap;
        vGap_ = vGap;
        updateGeometry();
        place();
    }
    void setLeftAligned(bool on)
    {
        if (left_ != on) {
            left_ = on;
            place();
        }
    }
    int rowCount() const { return rows(width(), false); }
    QList<QWidget*> tiles() const { return tiles_; }

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return rows(w, false) == 0 ? 0 : height(w); }
    QSize sizeHint() const override
    {
        int w = 0;
        int h = 0;
        for (QWidget* t : tiles_) {
            w += t->width() + (w ? hGap_ : 0);
            h = std::max(h, t->height());
        }
        return {w, h};
    }
    QSize minimumSizeHint() const override { return {0, 0}; }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QWidget::resizeEvent(e);
        place();
    }

private:
    // Qatorlarga bo'lish: har qatorda sig'adigan tugmalar.
    QList<QList<QWidget*>> split(int w) const
    {
        QList<QList<QWidget*>> out;
        QList<QWidget*> row;
        int x = 0;
        for (QWidget* t : tiles_) {
            const int need = (row.isEmpty() ? 0 : hGap_) + t->width();
            if (!row.isEmpty() && x + need > w) {
                out.append(row);
                row.clear();
                x = 0;
            }
            x += row.isEmpty() ? t->width() : need;
            row.append(t);
        }
        if (!row.isEmpty()) {
            out.append(row);
        }
        return out;
    }
    int rows(int w, bool) const { return split(std::max(1, w)).size(); }
    int height(int w) const
    {
        int h = 0;
        for (const auto& row : split(std::max(1, w))) {
            int rh = 0;
            for (QWidget* t : row) {
                rh = std::max(rh, t->height());
            }
            h += rh + (h ? vGap_ : 0);
        }
        return h;
    }
    void place()
    {
        int y = 0;
        for (const auto& row : split(std::max(1, width()))) {
            int rw = 0;
            int rh = 0;
            for (QWidget* t : row) {
                rw += t->width() + (rw ? hGap_ : 0);
                rh = std::max(rh, t->height());
            }
            int x = left_ ? 0 : (width() - rw) / 2;
            for (QWidget* t : row) {
                t->move(x, y + (rh - t->height()) / 2);
                t->show();
                x += t->width() + hGap_;
            }
            y += rh + vGap_;
        }
    }

    QList<QWidget*> tiles_;
    int hGap_ = 18;
    int vGap_ = 14;
    bool left_ = false;
};


namespace {

// Fon rasmlari butun dastur uchun bir marta o'qiladi (har yangi varaqda PNG qayta o'qilmasin).
// Ko'pi bilan ikkita: hozirgi va oldingi dizayn (tanlagichda oldinga-orqaga o'tganda tez bo'lsin).
// C09: to'lganda faqat eng uzoq ishlatilmagani chiqariladi (avval hammasi tozalanardi).
const QPixmap& wallpaperSource(const QString& path)
{
    static QHash<QString, QPixmap> cache;
    static QStringList order;   // oxirgi ishlatilgan boshida
    auto it = cache.find(path);
    if (it == cache.end()) {
        while (cache.size() >= 2 && !order.isEmpty()) {
            cache.remove(order.takeLast());
        }
        it = cache.insert(path, QPixmap(path));
    }
    order.removeAll(path);
    order.prepend(path);
    return it.value();
}

// Oyna o'lchamiga moslangan nusxalar ham umumiy: barcha yangi varaqlar bir xil o'lchamda.
// Kalit: rasm + haqiqiy o'lcham + DPR. Sifatli (silliq) masshtablash qimmat, shuning uchun
// o'lcham o'zgarganda avval tez chiziladi, sifatli nusxa esa o'lcham to'xtagach tayyorlanadi.
// C09: bir nechta o'lcham saqlanadi (ikki monitor, ikki xil oyna) — xotira chegarasi bilan.
struct ScaledWallpaper {
    QString key;
    QPixmap pixmap;
};

constexpr int kScaledMaxEntries = 4;
constexpr qint64 kScaledMaxBytes = 96LL * 1024 * 1024;

QList<ScaledWallpaper>& scaledCache()   // oxirgi ishlatilgan boshida
{
    static QList<ScaledWallpaper> c;
    return c;
}

int& scaleCounter()
{
    static int n = 0;
    return n;
}

const QPixmap* findScaled(const QString& key)
{
    QList<ScaledWallpaper>& c = scaledCache();
    for (int i = 0; i < c.size(); ++i) {
        if (c.at(i).key == key) {
            if (i > 0) {
                c.move(i, 0);
            }
            return &c.first().pixmap;
        }
    }
    return nullptr;
}

QString cacheKey(const QString& path, const QSize& target, qreal dpr)
{
    return QStringLiteral("%1|%2x%3|%4").arg(path).arg(target.width()).arg(target.height()).arg(dpr);
}

// «Cover» kesish: rasm cho'zilmaydi, tomonlar nisbati saqlanadi; `fokus` nuqtasi kesilmay qoladi.
QRectF coverRect(const QSizeF& src, const QSizeF& dst, const QPointF& fokus)
{
    const qreal k = std::max(dst.width() / src.width(), dst.height() / src.height());
    const QSizeF part(dst.width() / k, dst.height() / k);
    return {(src.width() - part.width()) * fokus.x(), (src.height() - part.height()) * fokus.y(), part.width(),
            part.height()};
}

void buildScaledWallpaper(const QString& path, const QPointF& fokus, const QSize& target, qreal dpr)
{
    const QString key = cacheKey(path, target, dpr);
    if (findScaled(key)) {
        return;
    }
    const QPixmap& src = wallpaperSource(path);
    if (src.isNull() || target.isEmpty()) {
        return;
    }
    const QRect from = coverRect(src.size(), target, fokus).toAlignedRect().intersected(src.rect());
    ScaledWallpaper e;
    e.pixmap = src.copy(from).scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    e.pixmap.setDevicePixelRatio(dpr);
    e.key = key;
    ++scaleCounter();
    QList<ScaledWallpaper>& c = scaledCache();
    c.prepend(e);
    auto bytes = [](const ScaledWallpaper& w) {
        return qint64(w.pixmap.width()) * w.pixmap.height() * std::max(1, w.pixmap.depth() / 8);
    };
    qint64 total = 0;
    for (const ScaledWallpaper& w : std::as_const(c)) {
        total += bytes(w);
    }
    while (c.size() > 1 && (c.size() > kScaledMaxEntries || total > kScaledMaxBytes)) {
        total -= bytes(c.last());
        c.removeLast();
    }
}

// C03 C06: och rangli havola nomlari fonning yorug' joyiga tushsa (Aurora'ning yashil nuri,
// Samarqand naqshi) ostiga yumshoq qoramtir qatlam kerak. Qancha qoraytirish kerakligi fonning
// shu qismidan bir marta hisoblanadi (o'lcham va joylashuv bo'yicha keshda): fon to'q bo'lsa
// qatlam umuman chizilmaydi va ko'rinish o'zgarmaydi.
double srgbLum(QRgb c, double k = 1.0)
{
    auto ch = [k](int v) {
        const double x = v / 255.0 * k;
        return x <= 0.03928 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * ch(qRed(c)) + 0.7152 * ch(qGreen(c)) + 0.0722 * ch(qBlue(c));
}

int nameScrimAlpha(const QString& path, const QPixmap& src, const QPointF& fokus, const QSize& page,
                   const QList<QRect>& names, const QColor& text)
{
    static QHash<QString, int> cache;
    QString key = QStringLiteral("%1|%2x%3|%4").arg(path).arg(page.width()).arg(page.height()).arg(text.rgb());
    for (const QRect& r : names) {
        key += QStringLiteral("|%1,%2,%3,%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
    }
    const auto it = cache.constFind(key);
    if (it != cache.constEnd()) {
        return *it;
    }
    if (cache.size() > 64) {
        cache.clear();
    }
    const QRectF from = coverRect(src.size(), page, fokus);
    const double k = from.width() / page.width();
    // Har nom ostidagi fon alohida: bitta yorug' joydagi nom ham hisobga kiradi.
    QList<QList<QRgb>> parts;
    for (const QRect& n : names) {
        const QRect part = QRectF(from.left() + n.left() * k, from.top() + n.top() * k, n.width() * k, n.height() * k)
                               .toAlignedRect().intersected(src.rect());
        if (part.isEmpty()) {
            continue;
        }
        const QImage img = src.copy(part).toImage().scaled(std::max(1, part.width() / 2), std::max(1, part.height() / 2));
        QList<QRgb> px;
        px.reserve(img.width() * img.height());
        for (int y = 0; y < img.height(); ++y) {
            for (int x = 0; x < img.width(); ++x) {
                px << img.pixel(x, y);
            }
        }
        parts << px;
    }
    const double lt = srgbLum(text.rgb());
    auto worst = [&](const QList<QRgb>& px, double keep) {
        QList<double> r;
        r.reserve(px.size());
        for (QRgb c : px) {
            const double lb = srgbLum(c, keep);
            r << (std::max(lt, lb) + 0.05) / (std::min(lt, lb) + 0.05);
        }
        std::sort(r.begin(), r.end());
        return r.isEmpty() ? 21.0 : r.at(r.size() / 10);
    };
    // Eng yorug' 10% piksel ustida ham har nom 4.5:1 dan kam bo'lmasin (qatlam 0.6 dan oshmaydi).
    int alpha = 0;
    for (; alpha < 150; alpha += 6) {
        const double keep = 1.0 - alpha / 255.0;
        bool ok = true;
        for (const QList<QRgb>& px : std::as_const(parts)) {
            if (worst(px, keep) < 4.5) {
                ok = false;
                break;
            }
        }
        if (ok) {
            break;
        }
    }
    cache.insert(key, alpha);
    return alpha;
}

// Tez (sifati pastroq) chizish: manba rasmdan kerakli qismini to'g'ridan-to'g'ri cho'zib chizadi.
void drawWallpaperFast(QPainter& p, const QRect& dst, const QPixmap& src, const QPointF& fokus)
{
    p.drawPixmap(QRectF(dst), src, coverRect(src.size(), dst.size(), fokus));
}

QString rgbaCss(const QColor& c)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

} // namespace

NewTabPage::NewTabPage(bool maxfiy, QWidget* parent)
    : QWidget(parent), maxfiy_(maxfiy)
{
    setObjectName(QStringLiteral("NewTabPage"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    pages().append(this);

    // Logotip, qidiruv va havolalar bitta guruhda; guruhning joyi relayout() da hisoblanadi
    // (Original — markazda, Eclipse keng oynada — chapda, yon panel ochiq bo'lsa — qolgan joyda).
    group_ = new QWidget(this);
    group_->installEventFilter(this);
    // C02: Tab bilan ko'rinmay qolgan havola yoki kartaga o'tilsa, guruh shu joyga aylanadi.
    focusConn_ = connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now) { ensureVisibleInGroup(now); });
    group_->setObjectName(QStringLiteral("NtpGroup"));
    groupLayout_ = new QVBoxLayout(group_);
    groupLayout_->setContentsMargins(0, 0, 0, 0);
    groupLayout_->setSpacing(0);

    // Logotip va so'z belgisi
    brand_ = new QWidget(group_);
    auto* brand = new QHBoxLayout(brand_);
    brand->setContentsMargins(0, 0, 0, 0);
    brand->setSpacing(18);
    logo_ = new QLabel(brand_);
    logo_->setFixedSize(100, 100);
    logo_->setAccessibleName(QStringLiteral("Robin"));
    wordmark_ = new QLabel(QStringLiteral("Robin"), brand_);
    wordmark_->setObjectName(QStringLiteral("Wordmark"));
    brand->addWidget(logo_);
    brand->addWidget(wordmark_);
    groupLayout_->addWidget(brand_, 0, Qt::AlignHCenter);
    gapBrand_ = new QSpacerItem(0, 36, QSizePolicy::Minimum, QSizePolicy::Fixed);
    groupLayout_->addItem(gapBrand_);

    // Qidiruv maydoni
    searchFrame_ = new QFrame(group_);
    searchFrame_->setObjectName(QStringLiteral("NtpSearch"));
    searchFrame_->setFixedHeight(58);
    auto* sl = new QHBoxLayout(searchFrame_);
    sl->setContentsMargins(22, 0, 16, 0);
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
    sl->addWidget(hint_, 0, Qt::AlignVCenter);
    groupLayout_->addWidget(searchFrame_, 0, Qt::AlignHCenter);
    gapSearch_ = new QSpacerItem(0, 44, QSizePolicy::Minimum, QSizePolicy::Fixed);
    groupLayout_->addItem(gapSearch_);

    suggestions_ = new Suggestions(edit_, this);
    connect(suggestions_, &Suggestions::committed, this, [this](const Suggestion& s) {
        if (s.kind == Suggestion::Kind::Varaq) {
            emit tabRequested(s.tabIndex);
        } else {
            emit openUrl(QUrl(s.url));
        }
    });

    // Tezkor havolalar yoki maxfiy oyna izohi
    links_ = new QuickLinksArea(group_);
    links_->setObjectName(QStringLiteral("QuickLinks"));
    groupLayout_->addWidget(links_);
    if (maxfiy_) {
        privateInfo_ = new QLabel(group_);
        privateInfo_->setObjectName(QStringLiteral("PrivateInfo"));
        privateInfo_->setWordWrap(true);
        privateInfo_->setMaximumWidth(600);
        privateInfo_->setAlignment(Qt::AlignHCenter);
        privateInfo_->setText(
            tr("<b>Maxfiy oyna</b><br>Bu oynadagi tarix, cookie fayllar va forma ma'lumotlari faqat xotirada "
               "turadi va oyna yopilganda o'chiriladi. Yuklab olingan fayllar va xatcho'plar diskda qoladi. "
               "IP manzilingiz va tarmoq egasi uchun faolligingiz yashirilmaydi."));
        groupLayout_->addWidget(privateInfo_, 0, Qt::AlignHCenter);
        links_->hide();
    } else {
        // Jonli bosh sahifa: foydalanuvchi o'zi qo'shgan qiymatlar (bo'lmasa — ko'rinmaydi).
        live_ = new LiveBoard(group_);
        connect(live_, &LiveBoard::openUrl, this, &NewTabPage::openUrl);
        gapLive_ = new QSpacerItem(0, 28, QSizePolicy::Minimum, QSizePolicy::Fixed);
        groupLayout_->addItem(gapLive_);
        groupLayout_->addWidget(live_, 0, Qt::AlignHCenter);
    }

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
    restyle();   // havolalarni ham dizayn shaklida quradi
    updateResume();
}

int NewTabPage::wallpaperScaleCount() { return scaleCounter(); }

bool NewTabPage::wallpaperReady() const
{
    const qreal dpr = devicePixelRatioF();
    return findScaled(cacheKey(look().wallpaper, size() * dpr, dpr)) != nullptr;
}
int NewTabPage::wallpaperCacheEntries() { return int(scaledCache().size()); }

NtpLook NewTabPage::look() const
{
    // Maxfiy oyna o'z belgisini saqlaydi: doim to'q Original ko'rinishi (binafsha fon ustida).
    return maxfiy_ ? Theme::ntpLook(QStringLiteral("original"), true) : Theme::instance().ntp();
}

void NewTabPage::setReservedRight(int px)
{
    px = std::max(0, px);
    if (px != reservedRight_) {
        reservedRight_ = px;
        relayout();
        update();
    }
}

QRect NewTabPage::groupGeometry() const
{
    return group_->geometry();
}

QRect NewTabPage::groupVisibleRect() const
{
    return overflow_ > 0 ? group_->geometry().intersected(area_) : group_->geometry();
}

void NewTabPage::placeGroup()
{
    scrollY_ = std::clamp(scrollY_, 0, overflow_);
    group_->move(group_->x(), groupY_ - scrollY_);
    if (overflow_ > 0) {
        // Ajratilgan hududdan chiqqan qismi ko'rinmaydi («Davom etish» ostiga tushmaydi).
        group_->setMask(QRegion(area_.translated(-group_->pos())));
    } else {
        group_->clearMask();
    }
    update();
}

NewTabPage::~NewTabPage()
{
    // Varaq yopilayotganda ichidagi maydon fokusni yo'qotadi va focusChanged chiqadi. Bu paytda
    // sahifa yarim o'chirilgan bo'ladi (guruh vidjetlari allaqachon yo'q) — ulanish oldinroq uziladi.
    disconnect(focusConn_);
}

void NewTabPage::ensureVisibleInGroup(QWidget* w)
{
    if (overflow_ <= 0 || !w || !group_->isAncestorOf(w)) {
        return;
    }
    const QRect r(w->mapTo(group_, QPoint(0, 0)), w->size());
    const int top = groupY_ + r.top() - scrollY_;
    const int bottom = groupY_ + r.bottom() - scrollY_;
    if (top < area_.top()) {
        scrollY_ -= area_.top() - top + 8;
    } else if (bottom > area_.bottom()) {
        scrollY_ += bottom - area_.bottom() + 8;
    }
    placeGroup();
}

void NewTabPage::wheelEvent(QWheelEvent* e)
{
    if (overflow_ <= 0) {
        QWidget::wheelEvent(e);
        return;
    }
    const int dy = e->pixelDelta().isNull() ? e->angleDelta().y() / 2 : e->pixelDelta().y();
    scrollY_ -= dy;
    placeGroup();
    e->accept();
}

QString NewTabPage::wallpaperKey() const
{
    const NtpLook n = look();
    if (maxfiy_) {
        return QStringLiteral("maxfiy");
    }
    const bool original = Theme::instance().isOriginal();
    if (n.wallpaper.isEmpty() || (original && Settings::instance().ntpBackground() == QLatin1String("gradient"))) {
        return Theme::instance().palette().qorongi ? QStringLiteral("gradient-dark") : QStringLiteral("gradient-light");
    }
    return n.wallpaper;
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
    relayout();
}

void NewTabPage::restyle()
{
    const Palette& pal = Theme::instance().palette();
    const NtpLook n = look();
    const bool original = Theme::instance().isOriginal() || maxfiy_;
    const QColor urgu = maxfiy_ ? pal.maxfiy : pal.urgu;
    const qreal dpr = devicePixelRatioF();
    const int logo = ixcham_ ? 76 : 100;
    const int wsize = ixcham_ ? 54 : 68;
    logo_->setFixedSize(logo, logo);
    logo_->setPixmap(Icons::logo(logo, dpr));
    QFont wf = Theme::instance().uiFont(wsize, QFont::DemiBold);
    wf.setLetterSpacing(QFont::PercentageSpacing, 98);
    wordmark_->setFont(wf);
    QPalette wp = wordmark_->palette();
    wp.setColor(QPalette::WindowText, n.wordmark);
    wordmark_->setPalette(wp);
    // Uslublar jadvali shriftni ham bekor qiladi, shuning uchun o'lcham shu yerda beriladi.
    wordmark_->setStyleSheet(QStringLiteral("color: %1; background: transparent; font-size: %2px; font-weight: 600;")
                                 .arg(n.wordmark.name())
                                 .arg(wsize));
    // Pearl'da qidiruv belgisi ko'k urg'u rangida (maketdagidek).
    const bool pearl = !maxfiy_ && Theme::instance().design() == QLatin1String("pearl");
    searchIcon_->setPixmap(
        Icons::get(Ic::Search, pearl ? Theme::instance().palette().urgu : n.matn).pixmap(QSize(22, 22), dpr));
    customize_->setIcon(Icons::get(Ic::Sliders, n.matn));
    resumeClose_->setIcon(Icons::get(Ic::Close, n.yordamchi));
    if (privateInfo_) {
        privateInfo_->setStyleSheet(QStringLiteral("color: #C3CCDD; font-size: 15px; background: transparent;"));
    }

    // Yangi varaqdagi elementlar ranglari shu sahifaning o'z uslubida (dizayndan).
    const QColor tugmaFon = original ? n.qidiruvFon : n.kartaFon;
    const QColor tugmaChegara = original ? n.qidiruvChegara : n.kartaChegara;
    QColor qatorFon = tugmaFon;
    qatorFon.setAlpha(std::max(qatorFon.alpha(), 222));
    QString css = QStringLiteral(
        "QFrame#NtpSearch { background: %1; border: 1px solid %2; border-radius: %3px; }"
        "QFrame#NtpSearch[focused=\"true\"] { border: 2px solid %4; }"
        "QLineEdit#NtpSearchEdit { background: transparent; border: none; font-size: 18px; color: %5;"
        " selection-background-color: %6; selection-color: %7; }"
        "QLabel#NtpHint { color: %8; font-size: 14px; background: transparent; }"
        "QToolButton#NtpCustomize { background: %9; border: 1px solid %10; border-radius: 12px; }"
        "QToolButton#NtpCustomize:hover { background: %11; }"
        "QToolButton#NtpCustomize:focus { border: 2px solid %4; }"
        "QFrame#ResumeBar { background: %12; border: 1px solid %10; border-radius: 14px; }"
        "QLabel#ResumeText { color: %5; font-size: 14px; background: transparent; }"
        "QToolButton#ResumeClose { color: %8; }")
        .arg(rgbaCss(n.qidiruvFon), n.qidiruvChegara.name(QColor::HexArgb))
        .arg(n.qidiruvRadius)
        .arg(urgu.name(), n.matn.name(), (maxfiy_ ? pal.maxfiy : pal.faolVaraq).name(), pal.faolVaraqMatn.name(),
             n.yordamchi.name(), rgbaCss(tugmaFon))
        .arg(tugmaChegara.name(QColor::HexArgb), rgbaCss(original ? n.qidiruvFon : n.kartaHover), rgbaCss(qatorFon));
    if (!original) {
        const QString d = Theme::instance().design();
        if (d == QLatin1String("eclipse")) {
            // Eclipse: kvadratroq qidiruv, pastida olovrang chiziq.
            css += QStringLiteral("QFrame#NtpSearch { border-bottom: 2px solid %1; }").arg(pal.urgu.name());
        } else if (d == QLatin1String("pearl")) {
            // Pearl: o'ngda ixcham «Ctrl + L» belgisi.
            css += QStringLiteral("QLabel#NtpHint { background: #EEF2FA; border: 1px solid #DDE3EE; border-radius: 8px;"
                                  " padding: 3px 9px; font-size: 13px; color: #566074; }");
        } else if (d == QLatin1String("aurora")) {
            css += QStringLiteral("QFrame#NtpSearch[focused=\"true\"] { border: 2px solid %1; }").arg(pal.urgu.name());
        }
    }
    if (css != styleSheet()) {
        setStyleSheet(css);
    }
    if (shape_ != static_cast<int>(n.shakl)) {
        rebuildLinks();   // shakl o'zgardi (masalan, Pearl'dan Samarqand'ga)
    } else {
        for (QWidget* t : links_->tiles()) {
            t->update();
        }
    }
    relayout();
    update();
}

void NewTabPage::rebuildLinks()
{
    const NtpLook n = look();
    shape_ = static_cast<int>(n.shakl);
    const QList<QWidget*> old = links_->tiles();
    links_->setTiles({}, 0, 0);
    qDeleteAll(old);
    if (maxfiy_) {
        return;
    }
    const bool show = Settings::instance().ntpShowLinks();
    links_->setVisible(show);
    if (!show) {
        relayout();
        return;
    }
    QList<QWidget*> tiles;
    const QList<QuickLink> links = Storage::instance().quickLinks();
    for (int i = 0; i < links.size(); ++i) {
        auto* tile = new QuickLinkTile(links[i].title, links[i].url, false, n.shakl, links_);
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
                saveLinks(l);
            } else if (a == right && i < l.size() - 1) {
                l.swapItemsAt(i, i + 1);
                saveLinks(l);
            } else if (a == del) {
                l.removeAt(i);
                saveLinks(l);
            }
        });
        tiles.append(tile);
    }
    if (links.size() < 10) {
        auto* add = new QuickLinkTile(QString(), QString(), true, n.shakl, links_);
        connect(add, &QAbstractButton::clicked, this, [this] { editLink(-1); });
        tiles.append(add);
    }
    switch (n.shakl) {
    case LinkShape::Kvadrat:
        links_->setTiles(tiles, 18, 12);
        break;
    case LinkShape::Tugma:
        links_->setTiles(tiles, 12, 12);
        break;
    case LinkShape::Doira:
        links_->setTiles(tiles, 14, 10);
        break;
    }
    // Tab tartibi: qidiruvdan keyin havolalar chapdan o'ngga.
    QWidget* prev = edit_;
    for (QWidget* t : tiles) {
        setTabOrder(prev, t);
        prev = t;
    }
    relayout();
}

QList<QWidget*> NewTabPage::linkTiles() const { return links_->tiles(); }
int NewTabPage::linkRows() const { return links_->rowCount(); }
bool NewTabPage::linksFit() const
{
    return links_->QWidget::height() >= links_->heightForWidth(links_->width())
        && links_->geometry().bottom() <= group_->height();
}

bool NewTabPage::saveLinks(const QList<QuickLink>& l)
{
    if (Storage::instance().setQuickLinks(l)) {
        return true;
    }
    notice::failed(this, tr("Tezkor havolalar saqlanmadi. Avvalgi ro'yxat o'zgarmadi."), Storage::instance().lastError());
    return false;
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
    saveLinks(l);
}

void NewTabPage::showCustomizeMenu()
{
    QMenu m(this);
    QAction* design = nullptr;
    if (!maxfiy_) {
        design = m.addAction(Icons::get(Ic::Sliders), tr("Dizaynni tanlash…"));
        m.addSeparator();
    }
    const bool original = Theme::instance().isOriginal();
    if (!original) {
        // Fon va rang rejimi faqat Robin Original'ga tegishli; tanlov saqlanadi, Original'ga qaytganda ishlaydi.
        m.addSection(tr("Robin Original uchun"));
    }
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
    QMenu* theme = m.addMenu(original ? tr("Mavzu") : tr("Mavzu (Robin Original uchun)"));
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
    m.addSeparator();
    QAction* links = m.addAction(tr("Tezkor havolalarni ko'rsatish"));
    links->setCheckable(true);
    links->setChecked(Settings::instance().ntpShowLinks());
    QAction* addLink = m.addAction(Icons::get(Ic::Plus), tr("Tezkor havola qo'shish…"));
    if (maxfiy_) {
        links->setEnabled(false);
        addLink->setEnabled(false);
    }
    QAction* a = m.exec(customize_->mapToGlobal(QPoint(customize_->width(), 0)) - QPoint(m.sizeHint().width(), m.sizeHint().height() + 8));
    if (!a) {
        return;
    }
    if (a == design) {
        DesignPicker::open(window());
    } else if (a == wp) {
        Settings::instance().setNtpBackground(QStringLiteral("wallpaper"));
    } else if (a == plain) {
        Settings::instance().setNtpBackground(QStringLiteral("gradient"));
    } else if (a == links) {
        // Settings orqali: changed() signali boshqa ochiq yangi varaqlarni ham yangilaydi.
        Settings::instance().setNtpShowLinks(links->isChecked());
    } else if (a == addLink) {
        editLink(-1);
    } else if (a->data().isValid()) {
        Settings::instance().setTheme(a->data().toString());
    }
    update();
}

bool NewTabPage::eventFilter(QObject* obj, QEvent* e)
{
    // Guruh ichidagi narsa o'lchamini o'zgartirsa (masalan, jonli kartalar keyinroq paydo bo'lsa),
    // guruh balandligi qayta hisoblanadi — havolalar nomi kesilib qolmasin.
    if (obj == group_ && e->type() == QEvent::LayoutRequest && !relayoutQueued_) {
        relayoutQueued_ = true;
        QTimer::singleShot(0, this, [this] {
            relayoutQueued_ = false;
            const int gh = group_->hasHeightForWidth() ? group_->heightForWidth(group_->width())
                                                         : group_->sizeHint().height();
            if (gh != group_->height()) {
                relayout();
            }
        });
    }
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
    relayout();
}

void NewTabPage::relayout()
{
    const NtpLook n = look();
    const int availW = std::max(320, width() - reservedRight_);
    // Eclipse: keng oynada guruh chapda (o'ngdagi quyosh tutilishi ochiq qoladi);
    // tor oynada yoki yon panel ochiq bo'lsa — bo'sh joyning markazida.
    // C05: 1100 px dan kengayganda chapga o'tadi, 1060 px dan torayganda markazga qaytadi —
    // chegarada bir-ikki piksel o'zgarish qidiruv maydonini sakratmaydi.
    const int chegara = chapda_ ? kEclipseLeftOff : kEclipseLeftOn;
    chapda_ = n.chapga && !maxfiy_ && reservedRight_ == 0 && availW >= chegara;
    links_->setLeftAligned(chapda_);
    const Qt::Alignment al = chapda_ ? Qt::AlignLeft : Qt::AlignHCenter;
    for (QWidget* w : {brand_, static_cast<QWidget*>(searchFrame_), static_cast<QWidget*>(live_),
                       static_cast<QWidget*>(privateInfo_)}) {
        if (w) {
            groupLayout_->setAlignment(w, al);
        }
    }

    int searchW = 0;
    int groupW = 0;
    int x = 0;
    if (chapda_) {
        x = static_cast<int>(availW * 0.095);
        searchW = std::clamp(static_cast<int>(availW * 0.47), 520, 820);
        groupW = std::min(availW - x - 48, std::max(searchW, static_cast<int>(availW * 0.5)));
    } else {
        // Qidiruv maydoni 560–720 px; tor oynada chetlardan 24 px qoladi.
        searchW = std::clamp(static_cast<int>(availW * 0.62), std::min(560, availW - 48), 720);
        groupW = availW - 48;
        x = 24;
    }
    searchW = std::max(280, std::min(searchW, groupW));
    searchFrame_->setFixedWidth(searchW);
    hint_->setVisible(searchW >= 460);
    if (privateInfo_) {
        const int pw = std::max(280, std::min(620, groupW - 16));
        privateInfo_->setFixedWidth(pw);
        privateInfo_->ensurePolished();
        privateInfo_->setFixedHeight(privateInfo_->heightForWidth(pw));   // matn kesilmasin
    }

    // Pastdagi «Davom etish» qatori ustiga chiqmaslik uchun joy.
    const int bottomReserve = resume_->isHidden() ? 0 : resume_->sizeHint().height() + 20;
    const int areaTop = 24;
    const int areaH = std::max(0, height() - 48 - bottomReserve);
    auto measure = [&] {
        groupLayout_->invalidate();
        return group_->hasHeightForWidth() ? group_->heightForWidth(groupW) : group_->sizeHint().height();
    };
    // Past oynada (masalan, 1024×640) logotip va oraliqlar kichrayadi.
    const bool ixcham = height() < 720;
    if (ixcham != ixcham_) {
        ixcham_ = ixcham;
        gapBrand_->changeSize(0, ixcham ? 22 : 36, QSizePolicy::Minimum, QSizePolicy::Fixed);
        gapSearch_->changeSize(0, ixcham ? 26 : 44, QSizePolicy::Minimum, QSizePolicy::Fixed);
        if (gapLive_) {
            gapLive_->changeSize(0, ixcham ? 18 : 28, QSizePolicy::Minimum, QSizePolicy::Fixed);
        }
        restyle();   // logotip o'lchami; restyle o'zi relayout() ni chaqiradi
        return;
    }
    const int gh = measure();
    const int free = std::max(0, areaH - gh);
    // C02: guruh sig'masa (past oyna, ko'p jonli karta) — yuqoridan boshlanadi va g'ildirak yoki
    // Tab bilan aylantiriladi; «Davom etish» qatori ostida hech narsa qolib ketmaydi.
    overflow_ = std::max(0, gh - areaH);
    area_ = QRect(0, areaTop, width(), areaH);
    groupY_ = areaTop + free * n.yuqoriVazn / std::max(1, n.yuqoriVazn + n.pastkiVazn);
    group_->setGeometry(x, groupY_ - std::clamp(scrollY_, 0, overflow_), groupW, gh);
    placeGroup();
    layoutOverlays();
}

void NewTabPage::layoutOverlays()
{
    customize_->move(width() - customize_->width() - 24, height() - customize_->height() - 24);
    customize_->raise();
    if (!resume_->isHidden()) {
        resume_->adjustSize();
        const int availW = std::max(320, width() - reservedRight_);
        const int rw = std::min(resume_->sizeHint().width(), availW - 140);
        resume_->resize(rw, resume_->sizeHint().height());
        resume_->move((availW - rw) / 2, height() - resume_->height() - 28);
        resume_->raise();
    }
}

void NewTabPage::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const Palette& pal = Theme::instance().palette();
    const NtpLook n = look();
    const QRectF r = rect();
    if (maxfiy_) {
        p.setRenderHint(QPainter::Antialiasing);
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
    const bool original = Theme::instance().isOriginal();
    const QString key = wallpaperKey();
    const bool useWallpaper = key != QLatin1String("gradient-dark") && key != QLatin1String("gradient-light");
    if (useWallpaper) {
        const QPixmap& src = wallpaperSource(n.wallpaper);
        if (src.isNull()) {
            // Rasm topilmadi — dizaynning oddiy rangi.
            p.fillRect(r, n.fonRang);
        } else {
            // Rasm bir marta o'qiladi va kesilgan nusxasi hamma varaqlar uchun umumiy.
            const qreal dpr = devicePixelRatioF();
            const QSize target = size() * dpr;
            if (const QPixmap* ready = findScaled(cacheKey(n.wallpaper, target, dpr))) {
                p.drawPixmap(0, 0, *ready);
            } else {
                drawWallpaperFast(p, rect(), src, n.fokus);
                if (!wallpaperTimer_) {
                    wallpaperTimer_ = new QTimer(this);
                    wallpaperTimer_->setSingleShot(true);
                    wallpaperTimer_->setInterval(180);
                    connect(wallpaperTimer_, &QTimer::timeout, this, [this] {
                        // Kutish paytida dizayn almashgan bo'lishi mumkin: hozirgisini quramiz.
                        const NtpLook cur = look();
                        if (!cur.wallpaper.isEmpty()) {
                            buildScaledWallpaper(cur.wallpaper, cur.fokus, size() * devicePixelRatioF(),
                                                 devicePixelRatioF());
                        }
                        update();
                    });
                }
                wallpaperTimer_->start();
            }
        }
        p.setRenderHint(QPainter::Antialiasing);
        if (!original) {
            // Eclipse markazga o'tganda (tor oyna yoki yon panel) matn ostida mahalliy qoramtir qatlam.
            if (n.qoplama && !chapda_) {
                const QRectF g = QRectF(group_->geometry()).adjusted(-48, -36, 48, 36);
                p.setPen(Qt::NoPen);
                for (int i = 0; i < 4; ++i) {
                    p.setBrush(QColor(6, 6, 8, 38));
                    p.drawRoundedRect(g.adjusted(i * 10, i * 8, -i * 10, -i * 8), 40, 40);
                }
            }
            // C03 C06: och havola nomlari yorug' fon ustida o'qilishi uchun (kerak bo'lsagina).
            if (links_->isVisible() && n.shakl != LinkShape::Tugma && n.matn.lightness() > 150) {
                const QPixmap& src = wallpaperSource(n.wallpaper);
                const QRect names(links_->mapTo(this, QPoint(0, 0)), links_->size());
                QList<QRect> strips;   // har havola nomi turgan joy
                for (QWidget* t : linkTiles()) {
                    const QRect tr(t->mapTo(this, QPoint(0, 0)), t->size());
                    strips << QRect(tr.left() + 4, tr.bottom() - 28, tr.width() - 8, 24);
                }
                const int a = src.isNull() ? 0 : nameScrimAlpha(n.wallpaper, src, n.fokus, size(), strips, n.matn);
                if (a > 0) {
                    QRect tiles;
                    for (QWidget* t : linkTiles()) {
                        tiles |= QRect(t->mapTo(this, QPoint(0, 0)), t->size());
                    }
                    const QRectF g = QRectF(tiles.isEmpty() ? names : tiles).adjusted(-10, -4, 10, 2);
                    p.setPen(Qt::NoPen);
                    // Olti qavat: chetlari sezilmay yo'qoladi, o'rtasi kerakli darajada qoramtir.
                    constexpr int kQavat = 6;
                    for (int i = 0; i < kQavat; ++i) {
                        const qreal e = (kQavat - 1 - i) * 7.0;
                        p.setBrush(QColor(4, 10, 8, std::min(255, a / kQavat + 2)));
                        p.drawRoundedRect(g.adjusted(-e, -e * 0.8, e, e * 0.8), 26 + e, 26 + e);
                    }
                }
            }
            // Pearl: qidiruv ostida yengil soya.
            if (n.soya) {
                const QRectF sr(searchFrame_->mapTo(this, QPoint(0, 0)), searchFrame_->size());
                p.setPen(Qt::NoPen);
                for (int i = 1; i <= 4; ++i) {
                    p.setBrush(QColor(20, 34, 58, 8));
                    p.drawRoundedRect(sr.adjusted(-i, -i + 3, i, i + 3), n.qidiruvRadius + i, n.qidiruvRadius + i);
                }
            }
        }
        return;
    }
    p.setRenderHint(QPainter::Antialiasing);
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
