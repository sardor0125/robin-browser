#include "KidsTheme.h"

#include "Theme.h"

#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace robin::kidstheme {

const Colors& colors()
{
    static const Colors c = [] {
        Colors k;
        k.osmonYuqori = QColor("#D9EEFF");
        k.osmonPast = QColor("#FFF3DC");
        k.panel = QColor("#FFFFFF");
        k.chegara = QColor("#CFDDF0");
        k.matn = QColor("#16243B");          // oq fonda 15:1
        k.yordamchiMatn = QColor("#44546C");  // oq fonda 7.6:1
        k.tugma = QColor("#EAF2FF");
        k.tugmaHover = QColor("#D6E6FF");
        k.tugmaBelgi = QColor("#1D3F8F");
        k.urgu = QColor("#1754D1");           // oq matn bilan 6.4:1
        k.urguMatn = QColor("#FFFFFF");
        k.chiqish = QColor("#B5400B");        // oq matn bilan 5.6:1
        k.chiqishMatn = QColor("#FFFFFF");
        k.ogohlantirish = QColor("#FFE1C2");
        k.vaqt = QColor("#E3F6EA");
        return k;
    }();
    return c;
}

QColor tileColor(const QString& glyph, const QString& domain)
{
    // Har bir rang oq matn bilan kamida 4.5:1.
    static const QList<QPair<QString, QColor>> byGlyph = {
        {QStringLiteral("play"), QColor("#C8203A")},
        {QStringLiteral("code"), QColor("#B34D00")},
        {QStringLiteral("book"), QColor("#1C7348")},
        {QStringLiteral("star"), QColor("#6D36B5")},
        {QStringLiteral("paint"), QColor("#B02A6F")},
        {QStringLiteral("paw"), QColor("#86520F")},
        {QStringLiteral("planet"), QColor("#1D4ED8")},
        {QStringLiteral("abc"), QColor("#0B6A85")},
        {QStringLiteral("search"), QColor("#4338CA")},
    };
    for (const auto& [g, c] : byGlyph) {
        if (g == glyph) {
            return c;
        }
    }
    static const QList<QColor> extra = {QColor("#0F6E6E"), QColor("#8A3FA0"), QColor("#2F5DA8"),
                                        QColor("#A23B2A"), QColor("#3F6B12"), QColor("#7A4A12")};
    return extra.at(static_cast<int>(qHash(domain) % static_cast<size_t>(extra.size())));
}

namespace {
double g_scaleOverride = 0.0;
}

void setTextScaleOverride(double scale)
{
    g_scaleOverride = scale;
}

double textScale()
{
    if (g_scaleOverride > 0.0) {
        return qBound(1.0, g_scaleOverride, 1.75);
    }
#ifdef Q_OS_WIN
    // Windows tizim shrifti odatda 9 pt; «Matn hajmi» oshirilsa, Qt shu shriftni kattaroq oladi.
    const double pt = QGuiApplication::font().pointSizeF();
    if (pt > 0.0) {
        return qBound(1.0, pt / 9.0, 1.75);
    }
#endif
    return 1.0;
}

int scaled(int px)
{
    return qRound(px * textScale());
}

QFont font(int pixelSize, int weight)
{
    return Theme::instance().uiFont(scaled(pixelSize), weight);
}

QString styleSheet()
{
    const Colors& c = colors();
    return QStringLiteral(R"(
QWidget#KidsRoot { background: %1; }
QWidget#KidsBar { background: %2; border-bottom: 1px solid %3; }
QLabel { color: %4; background: transparent; }
QLabel[muted="true"] { color: %5; }
QToolButton#KidsNav {
    background: %6; border: 3px solid transparent; border-radius: 24px; min-width: 48px; min-height: 48px;
    max-width: 48px; max-height: 48px;
}
QToolButton#KidsNav:hover { background: %7; }
QToolButton#KidsNav:disabled { background: #F1F4F8; }
QToolButton#KidsNav:focus { border: 3px solid %8; }
QPushButton#KidsExit {
    background: %9; color: %10; border: 3px solid transparent; border-radius: 22px; padding: 7px 17px;
    font-weight: 600;
}
QPushButton#KidsExit:hover { background: #9C360A; }
QPushButton#KidsExit:focus { border: 3px solid #16243B; }
QPushButton#KidsPrimary {
    background: %8; color: %11; border: 3px solid transparent; border-radius: 22px; padding: 9px 23px; font-weight: 600;
}
QPushButton#KidsPrimary:hover { background: #1246B0; }
QPushButton#KidsPrimary:focus { border: 3px solid #16243B; }
QPushButton#KidsSecondary {
    background: %6; color: %12; border: 3px solid transparent; border-radius: 22px; padding: 9px 23px; font-weight: 600;
}
QPushButton#KidsSecondary:hover { background: %7; }
QPushButton#KidsSecondary:focus { border: 3px solid %8; }
QLabel#KidsTime { background: %13; color: #14532D; border-radius: 16px; padding: 6px 14px; font-weight: 600; }
QLabel#KidsTime[low="true"] { background: %14; color: #7A2E0B; }
QLineEdit#KidsSearch {
    background: %2; color: %4; border: 2px solid %3; border-radius: 28px; padding: 12px 22px;
    selection-background-color: %8;
}
QLineEdit#KidsSearch:focus { border: 2px solid %8; }
QLabel#KidsToast { background: #16243B; color: #FFFFFF; border-radius: 16px; padding: 10px 18px; }
)")
        .arg(c.osmonYuqori.name(), c.panel.name(), c.chegara.name(), c.matn.name(), c.yordamchiMatn.name(),
             c.tugma.name(), c.tugmaHover.name(), c.urgu.name(), c.chiqish.name(), c.chiqishMatn.name(),
             c.urguMatn.name())
        .arg(c.tugmaBelgi.name(), c.vaqt.name(), c.ogohlantirish.name());
}

// ---------------------------------------------------------------- Belgilar

namespace {

QPolygonF star(const QPointF& c, double outer, double inner)
{
    QPolygonF poly;
    for (int i = 0; i < 10; ++i) {
        const double r = (i % 2 == 0) ? outer : inner;
        const double a = -M_PI / 2 + i * M_PI / 5;
        poly << QPointF(c.x() + r * std::cos(a), c.y() + r * std::sin(a));
    }
    return poly;
}

} // namespace

void paintGlyph(QPainter& p, const QRectF& box, const QString& glyph, const QColor& color, const QString& letter)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    const double s = qMin(box.width(), box.height());
    const QRectF r(box.center().x() - s / 2, box.center().y() - s / 2, s, s);
    const QPointF c = r.center();
    QPen pen(color, s * 0.085, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);

    if (glyph == QLatin1String("play")) {
        // Televizor ichida «ijro» uchburchagi
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const QRectF tv = r.adjusted(s * 0.08, s * 0.18, -s * 0.08, -s * 0.14);
        p.drawRoundedRect(tv, s * 0.14, s * 0.14);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        QPolygonF tri;
        tri << QPointF(c.x() - s * 0.11, c.y() - s * 0.14) << QPointF(c.x() - s * 0.11, c.y() + s * 0.18)
            << QPointF(c.x() + s * 0.17, c.y() + s * 0.02);
        p.drawPolygon(tri);
    } else if (glyph == QLatin1String("code")) {
        p.setPen(pen);
        p.drawPolyline(QPolygonF({QPointF(r.left() + s * 0.32, r.top() + s * 0.28),
                                  QPointF(r.left() + s * 0.12, r.top() + s * 0.5),
                                  QPointF(r.left() + s * 0.32, r.top() + s * 0.72)}));
        p.drawPolyline(QPolygonF({QPointF(r.right() - s * 0.32, r.top() + s * 0.28),
                                  QPointF(r.right() - s * 0.12, r.top() + s * 0.5),
                                  QPointF(r.right() - s * 0.32, r.top() + s * 0.72)}));
        p.drawLine(QPointF(c.x() + s * 0.07, r.top() + s * 0.22), QPointF(c.x() - s * 0.07, r.bottom() - s * 0.22));
    } else if (glyph == QLatin1String("book")) {
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        QPainterPath left;
        left.moveTo(c.x(), r.top() + s * 0.3);
        left.quadTo(c.x() - s * 0.18, r.top() + s * 0.2, r.left() + s * 0.1, r.top() + s * 0.26);
        left.lineTo(r.left() + s * 0.1, r.bottom() - s * 0.2);
        left.quadTo(c.x() - s * 0.18, r.bottom() - s * 0.26, c.x(), r.bottom() - s * 0.16);
        p.drawPath(left);
        QPainterPath right;
        right.moveTo(c.x(), r.top() + s * 0.3);
        right.quadTo(c.x() + s * 0.18, r.top() + s * 0.2, r.right() - s * 0.1, r.top() + s * 0.26);
        right.lineTo(r.right() - s * 0.1, r.bottom() - s * 0.2);
        right.quadTo(c.x() + s * 0.18, r.bottom() - s * 0.26, c.x(), r.bottom() - s * 0.16);
        p.drawPath(right);
        p.drawLine(QPointF(c.x(), r.top() + s * 0.3), QPointF(c.x(), r.bottom() - s * 0.16));
    } else if (glyph == QLatin1String("planet")) {
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(c, s * 0.23, s * 0.23);
        p.setBrush(Qt::NoBrush);
        p.setPen(pen);
        p.translate(c);
        p.rotate(-20);
        p.drawEllipse(QPointF(0, 0), s * 0.42, s * 0.13);
    } else if (glyph == QLatin1String("search")) {
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const QPointF lc(c.x() - s * 0.07, c.y() - s * 0.07);
        p.drawEllipse(lc, s * 0.24, s * 0.24);
        QPen thick(pen);
        thick.setWidthF(s * 0.12);
        p.setPen(thick);
        p.drawLine(QPointF(lc.x() + s * 0.18, lc.y() + s * 0.18), QPointF(r.right() - s * 0.12, r.bottom() - s * 0.12));
    } else if (glyph == QLatin1String("star")) {
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(star(QPointF(c.x(), c.y() + s * 0.03), s * 0.44, s * 0.19));
    } else if (glyph == QLatin1String("paint")) {
        // Bo'yoq palitrasi: katta dumaloq ichida rangli tomchilar o'rni (teshiklar)
        QPainterPath pal;
        pal.addEllipse(r.adjusted(s * 0.1, s * 0.14, -s * 0.1, -s * 0.12));
        QPainterPath holes;
        holes.addEllipse(QPointF(c.x() - s * 0.16, c.y() - s * 0.12), s * 0.07, s * 0.07);
        holes.addEllipse(QPointF(c.x() + s * 0.04, c.y() - s * 0.2), s * 0.07, s * 0.07);
        holes.addEllipse(QPointF(c.x() + s * 0.2, c.y() - s * 0.04), s * 0.07, s * 0.07);
        holes.addEllipse(QPointF(c.x() + s * 0.08, c.y() + s * 0.18), s * 0.1, s * 0.1);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(pal.subtracted(holes));
    } else if (glyph == QLatin1String("paw")) {
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(c.x(), c.y() + s * 0.15), s * 0.2, s * 0.17);
        p.drawEllipse(QPointF(c.x() - s * 0.27, c.y() - s * 0.04), s * 0.09, s * 0.11);
        p.drawEllipse(QPointF(c.x() - s * 0.1, c.y() - s * 0.24), s * 0.09, s * 0.11);
        p.drawEllipse(QPointF(c.x() + s * 0.1, c.y() - s * 0.24), s * 0.09, s * 0.11);
        p.drawEllipse(QPointF(c.x() + s * 0.27, c.y() - s * 0.04), s * 0.09, s * 0.11);
    } else {
        QString text = letter;
        if (glyph == QLatin1String("abc")) {
            text = QStringLiteral("Abc");
        }
        if (text.isEmpty()) {
            text = QStringLiteral("?");
        }
        QFont f = font(int(s * (text.size() > 1 ? 0.42 : 0.62)), QFont::Bold);
        p.setFont(f);
        p.setPen(color);
        p.drawText(r, Qt::AlignCenter, text);
    }
    p.restore();
}

QIcon homeIcon(const QColor& color)
{
    QIcon icon;
    for (int size : {24, 48, 72}) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const double s = size / 24.0;
        QPen pen(color, 1.9 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(QPolygonF({QPointF(3 * s, 11 * s), QPointF(12 * s, 3.5 * s), QPointF(21 * s, 11 * s)}));
        p.drawPolyline(QPolygonF({QPointF(5.5 * s, 9.5 * s), QPointF(5.5 * s, 20 * s), QPointF(18.5 * s, 20 * s),
                                  QPointF(18.5 * s, 9.5 * s)}));
        p.drawRect(QRectF(10 * s, 14 * s, 4 * s, 6 * s));
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

} // namespace robin::kidstheme
