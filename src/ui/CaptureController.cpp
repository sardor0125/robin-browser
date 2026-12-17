#include "CaptureController.h"
#include "WebPage.h"

#include "BrowserTab.h"
#include "CaptureDialog.h"
#include "CaptureOverlay.h"
#include "CaptureRules.h"
#include "CaptureScript.h"
#include "MemoryText.h"
#include "WebView.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QWebEnginePage>
#include <QWebEngineScript>
#include <QWidget>

namespace robin {

namespace {

std::string s8(const QString& s)
{
    const QByteArray b = s.toUtf8();
    return std::string(b.constData(), std::size_t(b.size()));
}

QString q8(const std::string& s)
{
    return QString::fromUtf8(s.data(), qsizetype(s.size()));
}

} // namespace

CaptureController::CaptureController(QWidget* host, QWidget* dialogParent) : QObject(host), host_(host), dialogParent_(dialogParent) {}

QString CaptureController::refusal(const QUrl& url, bool newTab)
{
    if (newTab || url.isEmpty()) {
        return tr("Hududdan olish uchun avval sahifani oching.");
    }
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https") && scheme != QLatin1String("file")) {
        return tr("Bu sahifadan hudud olinmaydi.");
    }
    if (memtext::isSensitiveUrl(url)) {
        return tr("Kirish, parol yoki to'lov sahifasidan hech narsa olinmaydi.");
    }
    return {};
}

QString CaptureController::start(BrowserTab* tab)
{
    cancel();
    if (!tab || !tab->view() || !tab->page()) {
        return refusal({}, true);
    }
    const QString why = refusal(tab->url(), tab->isNewTab());
    if (!why.isEmpty()) {
        return why;
    }
    WebView* view = tab->view();
    if (!view->isVisible() || view->width() < 8 || view->height() < 8) {
        return tr("Sahifa hali ko'rinmayapti — bir oz kutib, qayta urinib ko'ring.");
    }
    snapshot_ = view->grab().toImage();
    if (snapshot_.isNull()) {
        return tr("Sahifa rasmini olib bo'lmadi — qayta urinib ko'ring.");
    }
    tab_ = tab;
    url_ = tab->url();
    zoom_ = tab->page()->zoomFactor();
    viewRect_ = QRect(view->mapTo(host_, QPoint(0, 0)), view->size());
    overlay_ = new CaptureOverlay(snapshot_, viewRect_, host_);
    overlay_->setGeometry(host_->rect());
    connect(overlay_, &CaptureOverlay::regionSelected, this, &CaptureController::onRegion);
    connect(overlay_, &CaptureOverlay::colorPicked, this, &CaptureController::onColor);
    connect(overlay_, &CaptureOverlay::canceled, this, &CaptureController::cancel);
    overlay_->show();
    overlay_->raise();
    overlay_->setFocus();
    // Parol maydoni bor sahifada (manzili oddiy bo'lsa ham) hudud olinmaydi — belgilashdan oldin to'xtatamiz.
    QPointer<CaptureOverlay> ov(overlay_);
    QPointer<CaptureController> self(this);
    tab->page()->runJavaScript(QStringLiteral("!!document.querySelector('input[type=password]')"), QWebEngineScript::ApplicationWorld,
                               [self, ov](const QVariant& v) {
                                   if (self && ov && self->overlay_ == ov && v.toBool()) {
                                       self->cancel();
                                       emit self->message(tr("Kirish, parol yoki to'lov sahifasidan hech narsa olinmaydi."));
                                   }
                               });
    return {};
}

void CaptureController::layout()
{
    // Oyna o'lchami o'zgarsa, muzlatilgan rasm endi sahifaga mos emas — tanlovni bekor qilamiz.
    if (overlay_ && overlay_->geometry() != host_->rect()) {
        cancel();
    }
}

void CaptureController::finishOverlay()
{
    if (overlay_) {
        overlay_->hide();
        overlay_->deleteLater();
        overlay_ = nullptr;
    }
}

void CaptureController::cancel()
{
    const bool wasActive = overlay_ != nullptr;
    finishOverlay();
    snapshot_ = QImage();
    // Klaviatura yana sahifaga qaytadi (yon paneldagi tugmaga emas).
    if (wasActive && tab_ && tab_->view() && tab_->view()->isVisible()) {
        tab_->view()->setFocus(Qt::OtherFocusReason);
    }
}

void CaptureController::onColor(const QPoint& overlayPos)
{
    if (!overlay_) {
        return;
    }
    const QColor c = overlay_->colorAt(overlayPos);
    finishOverlay();
    if (!c.isValid()) {
        return;
    }
    CaptureResult r;
    r.url = url_;
    r.colorOnly = true;
    r.colors << CaptureColor{c, 0};
    openDialog(r);
}

void CaptureController::onRegion(const QRect& overlayRect)
{
    if (!overlay_ || !tab_ || !tab_->page() || tab_->url() != url_) {
        cancel();
        return;
    }
    const QRect inView = overlayRect.translated(-viewRect_.topLeft());
    // H08: hudud kasrli masshtabda ham to'liq piksellarga yoyiladi (bir piksel siljish yoki kesilishsiz).
    const qreal dpr = snapshot_.devicePixelRatio();
    const capture::PixelRect pr = capture::pixelRect(inView.x(), inView.y(), inView.width(), inView.height(), dpr,
                                                     snapshot_.width(), snapshot_.height());
    QImage region = snapshot_.copy(QRect(pr.x, pr.y, pr.w, pr.h));
    region.setDevicePixelRatio(1.0);
    finishOverlay();
    snapshot_ = QImage();

    const double z = zoom_ > 0 ? zoom_ : 1.0;
    const QString code = capturescript::collect(inView.x() / z, inView.y() / z, inView.width() / z, inView.height() / z);
    QPointer<BrowserTab> guard(tab_);
    const QUrl url = url_;
    const QPoint origin = inView.topLeft();
    tab_->page()->runJavaScript(code, QWebEngineScript::ApplicationWorld, [this, guard, url, region, origin, z, dpr](const QVariant& v) mutable {
        if (!guard || guard->url() != url) {
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(v.toString().toUtf8()).object();
        if (o.isEmpty()) {
            emit message(tr("Bu sahifadan hududni o'qib bo'lmadi."));
            return;
        }
        if (!o.value(QStringLiteral("ok")).toBool()) {
            emit message(tr("Kirish, parol yoki to'lov sahifasidan hech narsa olinmaydi."));
            return;
        }
        CaptureResult r;
        r.url = url;
        r.title = guard->title();
        r.text = q8(capture::cleanTextBlock(s8(o.value(QStringLiteral("text")).toString())));
        r.code = o.value(QStringLiteral("code")).toBool();
        const QJsonArray latexArr = o.value(QStringLiteral("latex")).toArray();
        const QJsonArray latexFrom = o.value(QStringLiteral("latexFrom")).toArray();
        for (qsizetype i = 0; i < latexArr.size(); ++i) {
            const QString s = latexArr.at(i).toString().trimmed();
            if (!s.isEmpty() && !r.latex.contains(s)) {
                r.latex << s;
                if (latexFrom.at(i).toString() == QLatin1String("tex")) {
                    ++r.latexExact;
                } else {
                    ++r.latexApprox;
                }
            }
        }
        for (const QJsonValue& tv : o.value(QStringLiteral("tables")).toArray()) {
            capture::Table t;
            for (const QJsonValue& rv : tv.toArray()) {
                std::vector<std::string> row;
                for (const QJsonValue& cv : rv.toArray()) {
                    row.push_back(s8(cv.toString()));
                }
                t.push_back(std::move(row));
            }
            t = capture::normalizeTable(t);
            if (!t.empty()) {
                r.tables.push_back(std::move(t));
            }
        }
        const QJsonObject sk = o.value(QStringLiteral("skipped")).toObject();
        r.skippedFields = sk.value(QStringLiteral("fields")).toInt();
        r.skippedHidden = sk.value(QStringLiteral("hidden")).toInt();
        r.skippedCovered = sk.value(QStringLiteral("covered")).toInt();
        r.skippedFrames = sk.value(QStringLiteral("frames")).toInt();
        r.media = o.value(QStringLiteral("media")).toInt();

        // Maydonlar rasmda ham yopiladi: ularning rangi va matni olinmaydi.
        QList<QRect> masks;
        for (const QJsonValue& fv : o.value(QStringLiteral("fields")).toArray()) {
            const QJsonArray a = fv.toArray();
            if (a.size() != 4) {
                continue;
            }
            const QRectF css(a[0].toDouble(), a[1].toDouble(), a[2].toDouble(), a[3].toDouble());
            const QRectF view(css.x() * z - origin.x(), css.y() * z - origin.y(), css.width() * z, css.height() * z);
            masks << QRectF(view.x() * dpr, view.y() * dpr, view.width() * dpr, view.height() * dpr).toAlignedRect().adjusted(-2, -2, 2, 2);
        }
        std::vector<std::uint32_t> px;
        px.reserve(std::size_t(region.width()) * std::size_t(region.height()) / 4 + 16);
        const QImage rgb = region.convertToFormat(QImage::Format_ARGB32);
        // Katta hududda har ikkinchi pikselni olamiz — natija bir xil, tezroq.
        const int step = (rgb.width() * rgb.height() > 600000) ? 2 : 1;
        for (int y = 0; y < rgb.height(); y += step) {
            const auto* line = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
            for (int x = 0; x < rgb.width(); x += step) {
                bool masked = false;
                for (const QRect& m : masks) {
                    if (m.contains(x, y)) {
                        masked = true;
                        break;
                    }
                }
                if (!masked) {
                    px.push_back(line[x]);
                }
            }
        }
        const std::size_t total = px.size();
        for (const capture::Swatch& s : capture::dominantColors(px, 6)) {
            r.colors << CaptureColor{QColor(s.r, s.g, s.b), total ? int((s.count * 100 + total / 2) / total) : 0};
        }
        if (!masks.isEmpty()) {
            QPainter p(&region);
            for (const QRect& m : masks) {
                p.fillRect(m, Qt::white);
            }
        }
        r.image = region;
        if (r.text.trimmed().isEmpty() && r.tables.empty() && r.latex.isEmpty() && r.media == 0 && r.colors.isEmpty()) {
            emit message(tr("Tanlangan hududda olinadigan narsa topilmadi."));
            return;
        }
        openDialog(r);
    });
}

void CaptureController::openDialog(const CaptureResult& r)
{
    auto* dlg = new CaptureDialog(r, dialogParent_);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
    emit dialogOpened(dlg);
}

} // namespace robin
