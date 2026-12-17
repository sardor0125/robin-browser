#include "FocusPopup.h"

#include "FocusController.h"

#include <QWebEnginePage>
#include "Icons.h"
#include "SettingsKit.h"
#include "Theme.h"

#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace robin {

namespace {

QLabel* iconTile(QWidget* parent, const QColor& color)
{
    auto* ic = new QLabel(parent);
    ic->setObjectName(QStringLiteral("CardIcon"));
    ic->setProperty("tone", QStringLiteral("blue"));
    ic->setFixedSize(36, 36);
    ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(Icons::get(Ic::Filter, color).pixmap(20, 20));
    return ic;
}

QHBoxLayout* header(QWidget* parent, const QString& subtitle, QWidget* right)
{
    const Palette& pal = Theme::instance().palette();
    auto* head = new QHBoxLayout();
    head->setSpacing(12);
    head->addWidget(iconTile(parent, pal.urgu), 0, Qt::AlignTop);
    auto* texts = new QVBoxLayout();
    texts->setSpacing(2);
    auto* title = new QLabel(QStringLiteral("Robin Focus"), parent);
    title->setObjectName(QStringLiteral("CardTitle"));
    auto* sub = new QLabel(subtitle, parent);
    sub->setObjectName(QStringLiteral("CardSubtitle"));
    sub->setWordWrap(true);
    texts->addWidget(title);
    texts->addWidget(sub);
    head->addLayout(texts, 1);
    if (right) {
        head->addWidget(right, 0, Qt::AlignVCenter);
    }
    return head;
}

} // namespace

FocusPopup::FocusPopup(FocusController* fc, const QUrl& url, QWidget* parent, QWebEnginePage* page)
    : QFrame(parent, Qt::Popup), fc_(fc), url_(url), page_(page)
{
    setObjectName(QStringLiteral("FocusPopup"));
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_StyledBackground);
    setFixedWidth(372);
    lay_ = new QVBoxLayout(this);
    lay_->setContentsMargins(18, 16, 18, 14);
    lay_->setSpacing(12);

    if (const FocusSite* site = fc_->siteFor(url_)) {
        buildSite(*site);
    } else {
        buildUnsupported();
    }
    fitHeight();
}

void FocusPopup::fitHeight()
{
    // O'raladigan matnlarga aniq kenglik beriladi — shunda balandlik to'g'ri hisoblanadi.
    const int full = width() - lay_->contentsMargins().left() - lay_->contentsMargins().right();
    for (QLabel* l : findChildren<QLabel*>()) {
        if (!l->wordWrap()) {
            continue;
        }
        if (l->objectName() == QLatin1String("FocusHint")) {
            // Ro'yxat ichki chetlari (12+12), son joyi (28), o'tkazgich va ular orasidagi bo'shliqlar.
            const int toggleW = rows_.isEmpty() ? 50 : rows_.first().toggle->sizeHint().width();
            l->setFixedWidth(full - 24 - 28 - toggleW - 20);
        } else if (l->objectName() == QLatin1String("CardSubtitle")) {
            continue;
        } else {
            l->setFixedWidth(full);
        }
    }
    adjustSize();
}

void FocusPopup::buildUnsupported()
{
    lay_->addLayout(header(this, tr("Bu saytda hozircha ishlamaydi"), nullptr));

    auto* info = new QLabel(tr("Robin Focus quyidagi saytlarda tavsiyalar, Shorts va reklama kabi "
                               "chalg'ituvchi bloklarni bir bosishda yashiradi:"),
                            this);
    info->setObjectName(QStringLiteral("SettingDesc"));
    info->setWordWrap(true);
    lay_->addWidget(info);

    // Saytlar nishonlari qator bo'ylab teriladi, sig'masa keyingi qatorga o'tadi.
    auto* chips = new QVBoxLayout();
    chips->setSpacing(6);
    QHBoxLayout* line = nullptr;
    int used = 0;
    const int maxW = width() - lay_->contentsMargins().left() - lay_->contentsMargins().right();
    for (const FocusSite& s : fc_->sites()) {
        QLabel* b = makeBadge(s.name, this);
        const int w = b->sizeHint().width();
        if (!line || used + w > maxW) {
            if (line) {
                line->addStretch(1);
            }
            line = new QHBoxLayout();
            line->setSpacing(6);
            chips->addLayout(line);
            used = 0;
        }
        line->addWidget(b);
        used += w + 6;
    }
    if (line) {
        line->addStretch(1);
    } else {
        auto* none = new QLabel(tr("Qoidalar fayli yuklanmadi."), this);
        none->setObjectName(QStringLiteral("SettingDesc"));
        chips->addWidget(none);
    }
    lay_->addLayout(chips);

    auto* hint = new QLabel(tr("Bu sahifa o'zgarmaydi. Shu saytdagi keraksiz blokni o'zingiz yashirmoqchi "
                               "bo'lsangiz, «Saytni moslash»dan foydalaning."),
                            this);
    hint->setObjectName(QStringLiteral("CardNote"));
    hint->setWordWrap(true);
    lay_->addWidget(hint);

    auto* bl = new QHBoxLayout();
    auto* all = new QPushButton(tr("Sozlamalar"), this);
    all->setObjectName(QStringLiteral("FocusAllSites"));
    connect(all, &QPushButton::clicked, this, [this] {
        emit openSettingsRequested();
        close();
    });
    auto* edit = new QPushButton(tr("Saytni moslash"), this);
    edit->setObjectName(QStringLiteral("FocusSiteEdit"));
    edit->setDefault(true);
    connect(edit, &QPushButton::clicked, this, [this] {
        emit siteEditRequested();
        close();
    });
    bl->addWidget(all);
    bl->addStretch(1);
    bl->addWidget(edit);
    lay_->addLayout(bl);
}

void FocusPopup::buildSite(const FocusSite& site)
{
    siteId_ = site.id;
    siteToggle_ = new ToggleSwitch(this);
    siteToggle_->setObjectName(QStringLiteral("FocusSiteSwitch"));
    siteToggle_->setAccessibleName(tr("Robin Focus shu saytda"));
    siteToggle_->setChecked(fc_->isEnabled(url_));
    lay_->addLayout(header(this, QStringLiteral("%1 · %2").arg(site.name, fc_->ruleDomain(url_)), siteToggle_));

    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("FocusStatus"));
    status_->setWordWrap(true);
    lay_->addWidget(status_);

    auto* sec = new QLabel(tr("NIMALAR YASHIRILADI"), this);
    sec->setObjectName(QStringLiteral("SectionLabel"));
    lay_->addWidget(sec);

    auto* list = new QFrame(this);
    list->setObjectName(QStringLiteral("FocusOptions"));
    list->setAttribute(Qt::WA_StyledBackground);
    auto* ll = new QVBoxLayout(list);
    ll->setContentsMargins(12, 2, 12, 2);
    ll->setSpacing(0);
    bool first = true;
    for (const FocusOption& o : site.options) {
        if (!o.available) {
            continue;
        }
        OptionRow r;
        r.key = o.key;
        auto* row = new QFrame(list);
        row->setObjectName(QStringLiteral("FocusOptionRow"));
        row->setAttribute(Qt::WA_StyledBackground);
        row->setProperty("first", first);
        first = false;
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 10, 0, 10);
        rl->setSpacing(10);
        auto* texts = new QVBoxLayout();
        texts->setSpacing(2);
        auto* title = new QLabel(o.label, row);
        title->setObjectName(QStringLiteral("SettingTitle"));
        texts->addWidget(title);
        if (!o.hint.isEmpty()) {
            auto* h = new QLabel(o.hint, row);
            h->setObjectName(QStringLiteral("FocusHint"));
            h->setWordWrap(true);
            texts->addWidget(h);
        }
        rl->addLayout(texts, 1);
        r.count = new QLabel(row);
        r.count->setObjectName(QStringLiteral("FocusCount"));
        r.count->setAlignment(Qt::AlignCenter);
        r.count->setFixedHeight(20);
        r.count->setFixedWidth(28);
        // Son chiqqanda matn qayta o'ralmasin — joy oldindan ajratiladi.
        QSizePolicy sp = r.count->sizePolicy();
        sp.setRetainSizeWhenHidden(true);
        r.count->setSizePolicy(sp);
        r.count->hide();
        rl->addWidget(r.count, 0, Qt::AlignVCenter);
        r.toggle = new ToggleSwitch(row);
        r.toggle->setObjectName(QStringLiteral("FocusOption_") + o.key);
        r.toggle->setAccessibleName(o.label);
        r.toggle->setChecked(fc_->option(site.id, o.key));
        rl->addWidget(r.toggle, 0, Qt::AlignVCenter);
        r.row = row;
        const QString sid = site.id;
        const QString key = o.key;
        connect(r.toggle, &QCheckBox::toggled, this, [this, sid, key](bool v) {
            fc_->setOption(sid, key, v);
            refresh();
        });
        ll->addWidget(row);
        rows_ << r;
    }
    lay_->addWidget(list);

    auto* note = new QLabel(tr("Sahifa qayta yuklanmaydi. Hech narsa o'chirilmaydi — faqat yashiriladi va "
                               "bir bosishda qaytadi."),
                            this);
    note->setObjectName(QStringLiteral("CardNote"));
    note->setWordWrap(true);
    lay_->addWidget(note);

    auto* bl = new QHBoxLayout();
    auto* reset = new QPushButton(tr("Asliga qaytarish"), this);
    reset->setObjectName(QStringLiteral("FocusReset"));
    reset->setToolTip(tr("Shu saytda Robin Focus'ni o'chiradi va tanlovlarni boshlang'ich holatga qaytaradi"));
    connect(reset, &QPushButton::clicked, this, [this] {
        fc_->resetOptions(siteId_);
        fc_->setEnabled(url_, false);
        const QSignalBlocker b(siteToggle_);
        siteToggle_->setChecked(false);
        for (OptionRow& r : rows_) {
            const QSignalBlocker rb(r.toggle);
            r.toggle->setChecked(fc_->option(siteId_, r.key));
        }
        refresh();
    });
    auto* all = new QPushButton(tr("Barcha saytlar"), this);
    all->setObjectName(QStringLiteral("FocusAllSites"));
    all->setToolTip(tr("Sozlamalardagi Robin Focus bo'limi"));
    connect(all, &QPushButton::clicked, this, [this] {
        emit openSettingsRequested();
        close();
    });
    bl->addWidget(reset);
    bl->addStretch(1);
    bl->addWidget(all);
    lay_->addLayout(bl);

    connect(siteToggle_, &QCheckBox::toggled, this, [this](bool v) {
        fc_->setEnabled(url_, v);
        refresh();
    });
    refresh();
    recount();
}

void FocusPopup::recount()
{
    if (!page_ || siteId_.isEmpty()) {
        return;
    }
    QPointer<FocusPopup> self(this);
    fc_->countBlocks(page_, siteId_, [self](const QHash<QString, int>& c) {
        if (!self) {
            return;
        }
        self->counts_ = c;
        self->counted_ = true;
        self->refresh();
    });
}

void FocusPopup::refresh()
{
    if (!siteToggle_) {
        return;
    }
    const bool on = siteToggle_->isChecked();
    int total = 0;
    for (OptionRow& r : rows_) {
        r.row->setEnabled(on);
        const bool picked = r.toggle->isChecked();
        const int n = counts_.value(r.key);
        if (picked) {
            total += n;
        }
        r.count->setVisible(counted_ && n > 0 && picked);
        r.count->setText(QString::number(n));
        r.count->setToolTip(on ? tr("Shu sahifada %1 ta blok yashirildi").arg(n)
                               : tr("Shu sahifada %1 ta blok topildi").arg(n));
    }
    QString text;
    if (!counted_) {
        text = on ? tr("Yoqilgan: shu saytda chalg'ituvchi bloklar yashiriladi.")
                  : tr("O'chiq: sayt odatdagidek ko'rinadi.");
    } else if (on) {
        text = total > 0 ? tr("Shu sahifada %n ta chalg'ituvchi blok yashirildi.", nullptr, total)
                         : tr("Shu sahifada qoidalarga mos blok topilmadi. Chalg'ituvchi bloklar baribir ko'rinib "
                              "tursa, sayt o'z tuzilishini o'zgartirgan bo'lishi mumkin — bu qoidalar keyingi "
                              "yangilanishda tuzatiladi. Sayt yangi bloklar qo'shsa, ular darhol yashiriladi.");
    } else {
        text = total > 0 ? tr("O'chiq. Yoqsangiz, shu sahifada %n ta blok yashiriladi.", nullptr, total)
                         : tr("O'chiq: sayt odatdagidek ko'rinadi.");
    }
    status_->setText(text);
    status_->setProperty("on", on);
    status_->style()->unpolish(status_);
    status_->style()->polish(status_);
    // Yoqib-o'chirgandan keyin uslub sahifaga qo'llanadi — sonlar ko'rinish holatiga bog'liq emas,
    // lekin sayt bloklarni keyin qo'shgan bo'lishi mumkin, shuning uchun qisqa kutib qayta sanaladi.
    if (counted_) {
        QPointer<FocusPopup> self(this);
        QTimer::singleShot(400, this, [self] {
            if (self && self->isVisible()) {
                QPointer<QWebEnginePage> p = self->page_;
                if (p) {
                    self->fc_->countBlocks(p, self->siteId_, [self](const QHash<QString, int>& c) {
                        if (self && c != self->counts_) {
                            self->counts_ = c;
                            self->refresh();
                        }
                    });
                }
            }
        });
    }
}

void FocusPopup::popupUnder(QWidget* anchor)
{
    fitHeight();
    QPoint p = anchor->mapToGlobal(QPoint(anchor->width() - width(), anchor->height() + 6));
    if (QScreen* s = anchor->screen()) {
        const QRect g = s->availableGeometry();
        p.setX(std::clamp(p.x(), g.left() + 8, g.right() - width() - 8));
    }
    move(p);
    show();
}

} // namespace robin
