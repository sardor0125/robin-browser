#include "DesignPicker.h"

#include <algorithm>

#include "Settings.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QGridLayout>
#include <QScreen>
#include <QHBoxLayout>
#include <QHash>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>

namespace robin {

namespace {

QPointer<DesignPicker>& instancePtr()
{
    static QPointer<DesignPicker> p;
    return p;
}

// Kartadagi kichik namuna: fon rasmining kichraytirilgan nusxasi (bir marta tayyorlanadi).
QPixmap thumbnail(const QString& path, const QSize& size, qreal dpr)
{
    static QHash<QString, QPixmap> cache;
    const QString key = QStringLiteral("%1|%2x%3|%4").arg(path).arg(size.width()).arg(size.height()).arg(dpr);
    auto it = cache.find(key);
    if (it != cache.end()) {
        return it.value();
    }
    QPixmap out;
    const QImage src(path);
    if (!src.isNull()) {
        const QSize target = size * dpr;
        out = QPixmap::fromImage(
            src.scaled(target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
                .copy(QRect(QPoint(0, 0), target)));
        out.setDevicePixelRatio(dpr);
    }
    cache.insert(key, out);
    return out;
}

} // namespace

// Bitta dizayn kartasi: namuna, nomi, asosiy ranglar. Faol karta — chegara va belgi bilan.
class DesignCard : public QAbstractButton {
public:
    DesignCard(const DesignInfo& info, QWidget* parent) : QAbstractButton(parent), info_(info)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        setFixedSize(168, 172);
        setObjectName(QStringLiteral("DesignCard"));
        setAccessibleName(info.nom);
        setAccessibleDescription(info.tavsif);
        setToolTip(info.tavsif);
    }
    QString id() const { return info_.id; }

protected:
    void keyPressEvent(QKeyEvent* e) override
    {
        // Strelkalar dialogning o'ziga: kartalar orasida yurish.
        if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right || e->key() == Qt::Key_Up || e->key() == Qt::Key_Down) {
            e->ignore();
            return;
        }
        QAbstractButton::keyPressEvent(e);
    }

    void paintEvent(QPaintEvent*) override
    {
        const Palette& pal = Theme::instance().palette();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF card = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.setPen(QPen(isChecked() ? pal.urgu : pal.chegara, isChecked() ? 2.5 : 1));
        p.setBrush(underMouse() && !isChecked() ? pal.uchinchiSirt : pal.ikkinchiSirt);
        p.drawRoundedRect(card, 14, 14);
        if (hasFocus() && !isChecked()) {
            // Klaviatura fokusi: tanlovdan farqli, ingichka uzuq chiziq.
            QPen fp(pal.urgu, 1.5, Qt::DashLine);
            p.setPen(fp);
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(card.adjusted(3, 3, -3, -3), 11, 11);
        }

        // Namuna
        const QRect th(10, 10, width() - 20, 86);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(th), 9, 9);
        p.save();
        p.setClipPath(clip);
        const QPixmap px = thumbnail(info_.thumb, th.size(), devicePixelRatioF());
        if (!px.isNull()) {
            p.drawPixmap(th.topLeft(), px);
        } else {
            p.fillRect(th, Theme::swatches(info_.id, true).value(0));
        }
        p.restore();

        if (isChecked()) {
            // Belgi: urg'u rangidagi doirada ✓
            const QRectF b(th.right() - 28, th.top() + 6, 22, 22);
            p.setPen(QPen(pal.ikkinchiSirt, 2));
            p.setBrush(pal.faolVaraq);
            p.drawEllipse(b);
            QPen tick(pal.faolVaraqMatn, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(tick);
            QPainterPath t;
            t.moveTo(b.left() + 6, b.center().y() + 0.5);
            t.lineTo(b.left() + 9.5, b.center().y() + 4);
            t.lineTo(b.right() - 5.5, b.top() + 7);
            p.setBrush(Qt::NoBrush);
            p.drawPath(t);
        }

        // Nomi
        QFont f = Theme::instance().uiFont(14, QFont::DemiBold);
        p.setFont(f);
        p.setPen(pal.matn);
        // Saqlangan (hozir ishlayotgan) dizayn kichik «hozirgi» yozuvi bilan belgilanadi.
        const bool saqlangan = Settings::instance().design() == info_.id;
        int nameW = width() - 24;
        if (saqlangan) {
            QFont sf = Theme::instance().uiFont(11);
            p.setFont(sf);
            p.setPen(pal.yordamchiMatn);
            const QString t = tr("hozirgi");
            const int tw = p.fontMetrics().horizontalAdvance(t);
            p.drawText(QRect(width() - 12 - tw, th.bottom() + 8, tw, 22), Qt::AlignRight | Qt::AlignVCenter, t);
            nameW -= tw + 6;
            p.setFont(f);
            p.setPen(pal.matn);
        }
        p.drawText(QRect(12, th.bottom() + 8, nameW, 22), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(info_.nom, Qt::ElideRight, nameW));

        // Asosiy ranglar
        const QList<QColor> sw = Theme::swatches(info_.id, Settings::instance().theme() != QLatin1String("light"));
        int x = 12;
        const int y = th.bottom() + 36;
        for (const QColor& c : sw) {
            p.setPen(QPen(pal.chegara, 1));
            p.setBrush(c);
            p.drawEllipse(QRectF(x, y, 18, 18));
            x += 24;
        }
    }

private:
    DesignInfo info_;
};

DesignPicker* DesignPicker::open(QWidget* parent)
{
    DesignPicker* d = instancePtr();
    if (!d) {
        d = new DesignPicker(parent);
        instancePtr() = d;
    }
    d->show();
    d->raise();
    d->activateWindow();
    for (DesignCard* c : d->cards_) {
        if (c->isChecked()) {
            c->setFocus(Qt::OtherFocusReason);
        }
    }
    return d;
}

DesignPicker* DesignPicker::current()
{
    return instancePtr();
}

DesignPicker::DesignPicker(QWidget* parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("DesignPicker"));
    setWindowTitle(tr("Dizaynni tanlash"));
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowModality(Qt::WindowModal);
    saved_ = Settings::instance().design();
    selected_ = Theme::instance().design();

    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(22, 18, 22, 18);
    v->setSpacing(12);
    auto* title = new QLabel(tr("Dizaynni tanlash"), this);
    title->setObjectName(QStringLiteral("PickerTitle"));
    title->setFont(Theme::instance().uiFont(18, QFont::DemiBold));
    v->addWidget(title);
    auto* hint = new QLabel(tr("Tanlaganingiz darrov ko'rinadi. Saqlash uchun «Qo'llash»ni bosing."), this);
    hint->setObjectName(QStringLiteral("SettingDesc"));
    v->addWidget(hint);

    grid_ = new QGridLayout();
    grid_->setHorizontalSpacing(10);
    grid_->setVerticalSpacing(10);
    for (const DesignInfo& info : Theme::designs()) {
        auto* c = new DesignCard(info, this);
        connect(c, &QAbstractButton::clicked, this, [this, id = info.id] { select(id); });
        cards_.append(c);
    }
    v->addLayout(grid_);
    layoutCards();

    about_ = new QLabel(this);
    about_->setObjectName(QStringLiteral("SettingDesc"));
    about_->setWordWrap(true);
    v->addWidget(about_);

    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    original_ = new QPushButton(tr("Original'ga qaytish"), this);
    original_->setAutoDefault(false);
    auto* cancel = new QPushButton(tr("Bekor qilish"), this);
    cancel->setAutoDefault(false);
    apply_ = new QPushButton(tr("Qo'llash"), this);
    apply_->setObjectName(QStringLiteral("Primary"));
    apply_->setDefault(true);
    for (QPushButton* b : {original_, cancel, apply_}) {
        b->setMinimumHeight(36);
        b->setCursor(Qt::PointingHandCursor);
    }
    buttons->addWidget(original_);
    buttons->addStretch(1);
    buttons->addWidget(cancel);
    buttons->addWidget(apply_);
    v->addLayout(buttons);

    connect(original_, &QPushButton::clicked, this, &DesignPicker::returnToOriginal);
    connect(cancel, &QPushButton::clicked, this, &DesignPicker::reject);
    connect(apply_, &QPushButton::clicked, this, &DesignPicker::apply);
    connect(&Theme::instance(), &Theme::changed, this, [this] {
        for (DesignCard* c : cards_) {
            c->update();
        }
    });
    refresh();
}

DesignPicker::~DesignPicker()
{
    // Oyna boshqa yo'l bilan yopilsa ham (masalan, asosiy oyna yopildi) ko'rinish saqlangan holatga qaytadi.
    if (!done_) {
        Theme::instance().setDesign(Settings::instance().design());
    }
}

namespace {
constexpr int kCardW = 168;
constexpr int kCardGap = 10;
constexpr int kSideMargins = 2 * 22 + 24;   // dialog chetlari va ramka uchun zaxira
}

int DesignPicker::columnsFor(int availableWidth)
{
    auto kerak = [](int n) { return n * kCardW + (n - 1) * kCardGap + kSideMargins; };
    if (availableWidth >= kerak(5)) {
        return 5;
    }
    if (availableWidth >= kerak(3)) {
        return 3;   // 3 + 2
    }
    return 2;       // 2 + 2 + 1
}

void DesignPicker::layoutCards()
{
    int w = 0;
    if (QWidget* p = parentWidget()) {
        w = p->window()->width();
    }
    QScreen* sc = parentWidget() ? parentWidget()->screen() : screen();
    if (sc) {
        const int ekran = sc->availableGeometry().width();
        w = w > 0 ? std::min(w, ekran) : ekran;
    }
    const int cols = columnsFor(w > 0 ? w : 1280);
    if (cols == columns_) {
        return;
    }
    columns_ = cols;
    for (DesignCard* c : cards_) {
        grid_->removeWidget(c);
    }
    for (int i = 0; i < cards_.size(); ++i) {
        grid_->addWidget(cards_[i], i / cols, i % cols, Qt::AlignLeft | Qt::AlignTop);
    }
    // Tab tartibi ham qator bo'yicha.
    for (int i = 1; i < cards_.size(); ++i) {
        setTabOrder(cards_[i - 1], cards_[i]);
    }
    adjustSize();
}

void DesignPicker::showEvent(QShowEvent* e)
{
    layoutCards();
    QDialog::showEvent(e);
}

void DesignPicker::select(const QString& id)
{
    selected_ = Theme::designInfo(id).id;
    Theme::instance().setDesign(selected_);   // ko'rinish darrov; saqlanmaydi
    refresh();
}

void DesignPicker::refresh()
{
    bool kartadaFokus = false;
    for (DesignCard* c : cards_) {
        kartadaFokus = kartadaFokus || c->hasFocus();
    }
    for (DesignCard* c : cards_) {
        c->setChecked(c->id() == selected_);
        if (kartadaFokus && c->id() == selected_) {
            c->setFocus();   // fokus va tanlov bir kartada bo'lsin
        }
    }
    const DesignInfo info = Theme::designInfo(selected_);
    QString text = QStringLiteral("<b>%1</b> — %2").arg(info.nom.toHtmlEscaped(), info.tavsif.toHtmlEscaped());
    if (info.id == QLatin1String("original")) {
        text += QStringLiteral("<br>") + tr("Rang rejimi (tizim, yorug', qorong'i) va fon tanlovingiz shu dizaynda ishlaydi.");
    } else {
        text += QStringLiteral("<br>") + tr("Bu dizaynning o'z ranglari va foni bor. Robin Original sozlamalaringiz saqlanib qoladi.");
    }
    about_->setText(text);
    original_->setEnabled(selected_ != QLatin1String("original"));
    apply_->setEnabled(selected_ != saved_);
}

void DesignPicker::apply()
{
    done_ = true;
    Settings::instance().setDesign(selected_);
    Theme::instance().setDesign(selected_);
    accept();
}

void DesignPicker::returnToOriginal()
{
    select(QStringLiteral("original"));
    for (DesignCard* c : cards_) {
        if (c->isChecked()) {
            c->setFocus(Qt::OtherFocusReason);
        }
    }
}

void DesignPicker::reject()
{
    done_ = true;
    Theme::instance().setDesign(saved_);
    QDialog::reject();
}

void DesignPicker::keyPressEvent(QKeyEvent* e)
{
    // Chap/o'ng — ketma-ket (aylanadi); yuqori/past — qatorlar bo'yicha (bir qatorli joylashuvda
    // avvalgidek ketma-ket).
    const int cols = std::max(1, columns_);
    const bool birQator = cols >= cards_.size();
    int step = 0;
    bool qatorBoylab = false;
    if (e->key() == Qt::Key_Left) {
        step = -1;
    } else if (e->key() == Qt::Key_Right) {
        step = 1;
    } else if (e->key() == Qt::Key_Up) {
        step = birQator ? -1 : -cols;
        qatorBoylab = !birQator;
    } else if (e->key() == Qt::Key_Down) {
        step = birQator ? 1 : cols;
        qatorBoylab = !birQator;
    }
    if (step != 0 && !cards_.isEmpty()) {
        int i = 0;
        for (int k = 0; k < cards_.size(); ++k) {
            if (cards_[k]->id() == selected_) {
                i = k;
            }
        }
        if (qatorBoylab) {
            const int j = i + step;
            if (j < 0 || j >= cards_.size()) {
                return;   // birinchi/oxirgi qatordan tashqariga chiqmaydi
            }
            i = j;
        } else {
            i = (i + step + static_cast<int>(cards_.size())) % static_cast<int>(cards_.size());
        }
        select(cards_[i]->id());
        cards_[i]->setFocus(Qt::TabFocusReason);
        return;
    }
    QDialog::keyPressEvent(e);
}

} // namespace robin
