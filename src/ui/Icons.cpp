#include "Icons.h"

#include "Theme.h"

#include <QHash>
#include <QIconEngine>
#include <QPainter>
#include <QPixmap>
#include <QPixmapCache>
#include <QSvgRenderer>
#include <QtMath>

namespace robin {

namespace {

QString gearPath()
{
    // Tishli g'ildirak: 8 ta tish, tashqi radius 9.4, ichki 7.3 (24×24 markazida).
    QString d;
    const int tishlar = 8;
    const double tashqi = 9.4;
    const double ichki = 7.3;
    const double qadam = 2 * M_PI / tishlar;
    for (int i = 0; i < tishlar; ++i) {
        const double a = i * qadam - M_PI / 2;
        const double nuqtalar[4] = {a - qadam * 0.30, a - qadam * 0.16, a + qadam * 0.16, a + qadam * 0.30};
        const double radiuslar[4] = {ichki, tashqi, tashqi, ichki};
        for (int k = 0; k < 4; ++k) {
            const double x = 12 + radiuslar[k] * std::cos(nuqtalar[k]);
            const double y = 12 + radiuslar[k] * std::sin(nuqtalar[k]);
            d += QStringLiteral("%1%2 %3 ").arg(i == 0 && k == 0 ? "M" : "L").arg(x, 0, 'f', 2).arg(y, 0, 'f', 2);
        }
    }
    d += QLatin1String("Z");
    return QStringLiteral("<path d=\"%1\"/><circle cx=\"12\" cy=\"12\" r=\"3\"/>").arg(d);
}

QString body(Ic nom)
{
    switch (nom) {
    case Ic::Back: return QStringLiteral(R"(<path d="M19 12H5M11 6l-6 6 6 6"/>)");
    case Ic::Forward: return QStringLiteral(R"(<path d="M5 12h14M13 6l6 6-6 6"/>)");
    case Ic::Reload: return QStringLiteral(R"(<path d="M19.5 12a7.5 7.5 0 1 1-2.2-5.3"/><path d="M19.6 4.2v4.6H15"/>)");
    case Ic::Reopen: return QStringLiteral(R"(<path d="M4.5 12a7.5 7.5 0 1 0 2.2-5.3"/><path d="M4.4 4.2v4.6H9"/>)");
    case Ic::Stop:
    case Ic::Close: return QStringLiteral(R"(<path d="M6.5 6.5l11 11M17.5 6.5l-11 11"/>)");
    case Ic::Plus: return QStringLiteral(R"(<path d="M12 5v14M5 12h14"/>)");
    case Ic::Globe:
        return QStringLiteral(R"(<circle cx="12" cy="12" r="8.6"/><path d="M3.6 12h16.8"/><path d="M12 3.4c2.4 2.5 3.6 5.4 3.6 8.6s-1.2 6.1-3.6 8.6c-2.4-2.5-3.6-5.4-3.6-8.6S9.6 5.9 12 3.4z"/>)");
    case Ic::Lock:
        return QStringLiteral(R"(<rect x="5.5" y="10.5" width="13" height="9.5" rx="2.2"/><path d="M8.6 10.5V8.2a3.4 3.4 0 0 1 6.8 0v2.3"/>)");
    case Ic::Warning:
        return QStringLiteral(R"(<path d="M12 4.2l8.6 15H3.4z"/><path d="M12 10v4.2"/><circle cx="12" cy="16.9" r="0.4" fill="currentColor"/>)");
    case Ic::Star:
        return QStringLiteral(R"(<path d="M12 3.8l2.5 5.1 5.6.8-4.05 3.95.95 5.6L12 16.6l-5 2.65.95-5.6L3.9 9.7l5.6-.8z"/>)");
    case Ic::StarFilled:
        return QStringLiteral(R"(<path fill="currentColor" d="M12 3.8l2.5 5.1 5.6.8-4.05 3.95.95 5.6L12 16.6l-5 2.65.95-5.6L3.9 9.7l5.6-.8z"/>)");
    case Ic::Filter: return QStringLiteral(R"(<path d="M4 5h16l-6.2 7.3V18l-3.6 2v-7.7z"/>)");
    case Ic::FilterActive:
        return QStringLiteral(R"(<path fill="currentColor" d="M4 5h16l-6.2 7.3V18l-3.6 2v-7.7z"/>)");
    case Ic::More:
        return QStringLiteral(R"(<circle cx="5.5" cy="12" r="1.5" fill="currentColor" stroke="none"/><circle cx="12" cy="12" r="1.5" fill="currentColor" stroke="none"/><circle cx="18.5" cy="12" r="1.5" fill="currentColor" stroke="none"/>)");
    case Ic::SidebarCollapse: return QStringLiteral(R"(<path d="M5.5 5v14"/><path d="M17.5 6.5L12 12l5.5 5.5"/>)");
    case Ic::SidebarExpand: return QStringLiteral(R"(<path d="M5.5 5v14"/><path d="M11 6.5l5.5 5.5-5.5 5.5"/>)");
    case Ic::History: return QStringLiteral(R"(<circle cx="12" cy="12" r="8.6"/><path d="M12 7.2V12l3.4 2.1"/>)");
    case Ic::Bookmark: return QStringLiteral(R"(<path d="M7.2 3.8h9.6a.9.9 0 0 1 .9.9v15.5L12 16.5l-5.7 3.7V4.7a.9.9 0 0 1 .9-.9z"/>)");
    case Ic::Download: return QStringLiteral(R"(<path d="M12 4v11M7.2 10.4L12 15.2l4.8-4.8M5 19.6h14"/>)");
    case Ic::Settings: return gearPath();
    case Ic::Search: return QStringLiteral(R"(<circle cx="10.8" cy="10.8" r="6.3"/><path d="M15.5 15.5l4.6 4.6"/>)");
    case Ic::Sliders:
        return QStringLiteral(R"(<path d="M4 7h9.5M17.5 7H20M4 12h3M11 12h9M4 17h11M19 17h1"/><circle cx="15.5" cy="7" r="2"/><circle cx="9" cy="12" r="2"/><circle cx="17" cy="17" r="2"/>)");
    case Ic::Speaker:
        return QStringLiteral(R"(<path d="M4.5 9.5h3L12 6v12l-4.5-3.5h-3z"/><path d="M15.6 9.2a4 4 0 0 1 0 5.6M18 7a7 7 0 0 1 0 10"/>)");
    case Ic::SpeakerMuted:
        return QStringLiteral(R"(<path d="M4.5 9.5h3L12 6v12l-4.5-3.5h-3z"/><path d="M15.5 9.5l5 5M20.5 9.5l-5 5"/>)");
    case Ic::Pin: return QStringLiteral(R"(<path d="M9.2 4h5.6l-.9 5 3 2.9v1.6H7.1v-1.6l3-2.9z"/><path d="M12 13.5V20"/>)");
    case Ic::Minimize: return QStringLiteral(R"(<path d="M6 12h12"/>)");
    case Ic::Maximize: return QStringLiteral(R"(<rect x="6.5" y="6.5" width="11" height="11" rx="1.2"/>)");
    case Ic::Restore:
        return QStringLiteral(R"(<rect x="6" y="8.5" width="9.5" height="9.5" rx="1.2"/><path d="M8.5 6h8.3a1.2 1.2 0 0 1 1.2 1.2v8.3"/>)");
    case Ic::Folder:
        return QStringLiteral(R"(<path d="M3.6 7a1.9 1.9 0 0 1 1.9-1.9h3.8l2 2h7.2a1.9 1.9 0 0 1 1.9 1.9v8.6a1.9 1.9 0 0 1-1.9 1.9h-13a1.9 1.9 0 0 1-1.9-1.9z"/>)");
    case Ic::Trash: return QStringLiteral(R"(<path d="M5 7h14M10 7V5h4v2M7 7l.9 12.5h8.2L17 7M10.2 10.5v5.5M13.8 10.5v5.5"/>)");
    case Ic::Edit: return QStringLiteral(R"(<path d="M5 19l.9-3.9L15.8 5.2l3 3-9.9 9.9z"/><path d="M13.6 7.4l3 3"/>)");
    case Ic::Private:
        return QStringLiteral(R"(<path d="M3.5 11.5h17"/><path d="M6.3 11.5L8 5.5h8l1.7 6"/><circle cx="8" cy="16" r="2.6"/><circle cx="16" cy="16" r="2.6"/><path d="M10.6 16h2.8"/>)");
    case Ic::Pause: return QStringLiteral(R"(<path d="M9 6.5v11M15 6.5v11"/>)");
    case Ic::Play: return QStringLiteral(R"(<path d="M8 5.8l10.5 6.2L8 18.2z"/>)");
    case Ic::Check: return QStringLiteral(R"(<path d="M5 12.5l4.5 4.5L19 7.5"/>)");
    case Ic::Duplicate:
        return QStringLiteral(R"(<rect x="8.5" y="8.5" width="11" height="11" rx="2"/><path d="M15.5 8.5V6.4a1.9 1.9 0 0 0-1.9-1.9H6.4a1.9 1.9 0 0 0-1.9 1.9v7.2a1.9 1.9 0 0 0 1.9 1.9h2.1"/>)");
    case Ic::Info: return QStringLiteral(R"(<circle cx="12" cy="12" r="8.6"/><path d="M12 11v5.2"/><circle cx="12" cy="7.9" r="0.4" fill="currentColor"/>)");
    case Ic::Fullscreen: return QStringLiteral(R"(<path d="M4.5 9V4.5H9M15 4.5h4.5V9M19.5 15v4.5H15M9 19.5H4.5V15"/>)");
    case Ic::File: return QStringLiteral(R"(<path d="M6.5 3.5h7l4 4v13h-11z"/><path d="M13.5 3.5v4h4"/>)");
    case Ic::Memory:
        return QStringLiteral(R"(<path d="M3.8 5.6c3-1.1 5.6-.8 8.2 1.1 2.6-1.9 5.2-2.2 8.2-1.1v13.6c-3-1.1-5.6-.8-8.2 1.1-2.6-1.9-5.2-2.2-8.2-1.1z"/><path d="M12 6.7v13.6"/>)");
    case Ic::Dictionary:
        return QStringLiteral(R"(<path d="M3.5 18 8 6h1.2l4.5 12"/><path d="M5.2 14h6.6"/><path d="M16 9.5h4.5M16 13.5h4.5M16 17.5h4.5"/>)");
    case Ic::Palette:
        return QStringLiteral(R"(<path d="M12 3.8a8.2 8.2 0 1 0 0 16.4c1.2 0 1.8-.8 1.8-1.7 0-1.3-1.2-1.6-1.2-2.8 0-1 .8-1.7 1.8-1.7h2a3.8 3.8 0 0 0 3.8-3.8c0-3.5-3.7-6.4-8.2-6.4z"/><circle cx="7.8" cy="11" r="1"/><circle cx="10.4" cy="7.4" r="1"/><circle cx="14.6" cy="7.6" r="1"/>)");
    case Ic::Gauge:
        return QStringLiteral(R"(<path d="M4.6 17.5a8.4 8.4 0 1 1 14.8 0"/><path d="M12 13.4l4-4.3"/><circle cx="12" cy="14" r="1.4"/>)");
    case Ic::Pulse:
        return QStringLiteral(R"(<path d="M3.5 12.5h3.6l2.2-5.5 4 10.5 2.4-5H20.5"/>)");
    case Ic::Kids:
        return QStringLiteral(R"(<circle cx="12" cy="12" r="8.3"/><path d="M8.6 14.2c.9 1.3 2 1.9 3.4 1.9s2.5-.6 3.4-1.9"/><path d="M9.3 9.8v.6M14.7 9.8v.6"/>)");
    case Ic::Shield:
        return QStringLiteral(R"(<path d="M12 3.6 5 6.2v5.3c0 4.3 2.9 7.6 7 8.9 4.1-1.3 7-4.6 7-8.9V6.2z"/><path d="m9.2 12 2 2 3.8-4"/>)");
    case Ic::Focus:
        return QStringLiteral(R"(<path d="M4 8.5V5.5A1.5 1.5 0 0 1 5.5 4h3M15.5 4h3A1.5 1.5 0 0 1 20 5.5v3M20 15.5v3a1.5 1.5 0 0 1-1.5 1.5h-3M8.5 20h-3A1.5 1.5 0 0 1 4 18.5v-3"/><circle cx="12" cy="12" r="3.2"/>)");
    case Ic::Brush:
        return QStringLiteral(R"(<path d="M14.5 4.5 19.5 9.5 11 18l-5-5z"/><path d="M6 13c-2 .4-2.5 2-2.5 3.3 0 1.4-.6 2.2-1 2.7 2.7.6 5.6.2 6.8-2.3"/>)");
    case Ic::Download2:
        return QStringLiteral(R"(<path d="M12 4.5v10M7.8 10.6 12 14.8l4.2-4.2"/><path d="M5 16.5v2A1.5 1.5 0 0 0 6.5 20h11a1.5 1.5 0 0 0 1.5-1.5v-2"/>)");
    case Ic::Puzzle:
        return QStringLiteral(R"(<path d="M5 8.5h3.2a2.2 2.2 0 1 1 4.4 0H16v3.4a2.2 2.2 0 1 1 0 4.4V19.5H5z"/>)");
    }
    return {};
}

class SvgEngine : public QIconEngine {
public:
    SvgEngine(Ic nom, QColor oddiy, QColor faol) : nom_(nom), oddiy_(std::move(oddiy)), faol_(std::move(faol)) {}

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
    {
        // SVG har chizishda qayta tahlil qilinmasin: tayyor rasm keshdan olinadi.
        const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
        painter->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, dpr));
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State, qreal scale) override
    {
        const QColor rang = rangi(mode);
        const QString kalit = QStringLiteral("robin-ic-%1-%2x%3-%4-%5")
                                  .arg(static_cast<int>(nom_)).arg(size.width()).arg(size.height())
                                  .arg(scale).arg(rang.name(QColor::HexArgb));
        QPixmap pm;
        if (QPixmapCache::find(kalit, &pm)) {
            return pm;
        }
        pm = QPixmap(size * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        QSvgRenderer r(Icons::svg(nom_, rang).toUtf8());
        r.render(&p, QRectF(0, 0, size.width(), size.height()));
        p.end();
        QPixmapCache::insert(kalit, pm);
        return pm;
    }

    QIconEngine* clone() const override { return new SvgEngine(nom_, oddiy_, faol_); }

private:
    QColor rangi(QIcon::Mode mode) const
    {
        const auto& p = Theme::instance().palette();
        if (mode == QIcon::Disabled) {
            return p.ochiqMatn;
        }
        if ((mode == QIcon::Active || mode == QIcon::Selected) && faol_.isValid()) {
            return faol_;
        }
        return oddiy_.isValid() ? oddiy_ : p.matn;
    }

    Ic nom_;
    QColor oddiy_;
    QColor faol_;
};

} // namespace

QString Icons::svg(Ic nom, const QColor& rang)
{
    const qreal chiziq = (nom == Ic::Minimize || nom == Ic::Maximize || nom == Ic::Restore) ? 1.4 : 1.8;
    QString b = body(nom);
    b.replace(QLatin1String("currentColor"), rang.name());
    return QStringLiteral(
               "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"%1\" "
               "stroke-width=\"%2\" stroke-linecap=\"round\" stroke-linejoin=\"round\">%3</svg>")
        .arg(rang.name()).arg(chiziq).arg(b);
}

QIcon Icons::get(Ic nom, const QColor& rang, const QColor& faolRang)
{
    return QIcon(new SvgEngine(nom, rang, faolRang));
}

QPixmap Icons::logo(int logicalSize, qreal dpr)
{
    const QString kalit = QStringLiteral("robin-logo-%1-%2").arg(logicalSize).arg(dpr);
    QPixmap pm;
    if (QPixmapCache::find(kalit, &pm)) {
        return pm;
    }
    static const QImage asl(QStringLiteral(":/robin/assets/Robin.png"));
    if (asl.isNull()) {
        // Zaxira: rasm topilmasa, oddiy doira chiziladi (build buzilmaydi).
        pm = QPixmap(QSize(logicalSize, logicalSize) * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(QColor("#2F6BFF"));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QRectF(0, 0, logicalSize, logicalSize).adjusted(2, 2, -2, -2));
        return pm;
    }
    const int px = qRound(logicalSize * dpr);
    QImage img = asl.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(dpr);
    QPixmapCache::insert(kalit, pm);
    return pm;
}

} // namespace robin
