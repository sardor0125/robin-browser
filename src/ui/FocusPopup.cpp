#include "FocusPopup.h"

#include "FocusController.h"
#include "Icons.h"
#include "Theme.h"

#include <QCheckBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

namespace robin {

FocusPopup::FocusPopup(FocusController* fc, const QUrl& url, QWidget* parent)
    : QFrame(parent, Qt::Popup), fc_(fc), url_(url)
{
    setObjectName(QStringLiteral("FocusPopup"));
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_StyledBackground);
    setFixedWidth(340);
    lay_ = new QVBoxLayout(this);
    lay_->setContentsMargins(18, 16, 18, 16);
    lay_->setSpacing(10);
    rebuild();
}

void FocusPopup::rebuild()
{
    while (QLayoutItem* it = lay_->takeAt(0)) {
        if (it->widget()) {
            it->widget()->deleteLater();
        }
        delete it;
    }
    const Palette& pal = Theme::instance().palette();
    setStyleSheet(QStringLiteral("QFrame#FocusPopup { background: %1; border: 1px solid %2; border-radius: 14px; }")
                      .arg(pal.ikkinchiSirt.name(), pal.chegara.name()));

    auto* head = new QHBoxLayout();
    auto* ic = new QLabel(this);
    ic->setPixmap(Icons::get(Ic::Filter, pal.urgu).pixmap(20, 20));
    auto* title = new QLabel(tr("Faqat keraklisi"), this);
    title->setObjectName(QStringLiteral("PanelTitle"));
    head->addWidget(ic);
    head->addWidget(title, 1);
    lay_->addLayout(head);

    const FocusSite* site = fc_->siteFor(url_);
    if (!site) {
        auto* none = new QLabel(tr("Bu sahifa uchun qoida yo'q."), this);
        none->setStyleSheet(QStringLiteral("font-weight: 600;"));
        auto* info = new QLabel(this);
        info->setObjectName(QStringLiteral("Muted"));
        info->setWordWrap(true);
        QStringList names;
        for (const auto& s : fc_->sites()) {
            names << s.name;
        }
        info->setText(names.isEmpty()
                          ? tr("Qoidalar fayli yuklanmadi. Boshqa sahifalar o'zgarmaydi.")
                          : tr("Hozircha qoidalar bor saytlar: %1. Boshqa sahifalar o'zgarmaydi.")
                                .arg(names.join(QStringLiteral(", "))));
        lay_->addWidget(none);
        lay_->addWidget(info);
        adjustSize();
        return;
    }

    const bool on = fc_->isEnabled(url_);
    auto* domain = new QLabel(QStringLiteral("%1 · %2").arg(site->name, fc_->ruleDomain(url_)), this);
    domain->setObjectName(QStringLiteral("Muted"));
    lay_->addWidget(domain);

    auto* toggle = new QCheckBox(tr("Shu saytda yoqilgan"), this);
    toggle->setChecked(on);
    toggle->setStyleSheet(QStringLiteral("font-weight: 600;"));
    connect(toggle, &QCheckBox::toggled, this, [this](bool v) {
        fc_->setEnabled(url_, v);
        rebuild();
    });
    lay_->addWidget(toggle);

    auto* sec = new QLabel(tr("YASHIRILADI"), this);
    sec->setObjectName(QStringLiteral("SectionLabel"));
    lay_->addWidget(sec);
    for (const FocusOption& o : site->options) {
        auto* cb = new QCheckBox(o.label, this);
        cb->setChecked(o.available && fc_->option(site->id, o.key));
        cb->setEnabled(on && o.available);
        if (!o.hint.isEmpty()) {
            cb->setToolTip(o.hint);
        }
        const QString sid = site->id;
        const QString key = o.key;
        connect(cb, &QCheckBox::toggled, this, [this, sid, key](bool v) { fc_->setOption(sid, key, v); });
        lay_->addWidget(cb);
        if (!o.available && !o.hint.isEmpty()) {
            auto* h = new QLabel(o.hint, this);
            h->setObjectName(QStringLiteral("Muted"));
            h->setWordWrap(true);
            h->setContentsMargins(26, 0, 0, 0);
            lay_->addWidget(h);
        }
    }

    auto* note = new QLabel(tr("Sahifa qayta yuklanmaydi. Elementlar o'chirilmaydi, faqat yashiriladi."), this);
    note->setObjectName(QStringLiteral("Muted"));
    note->setWordWrap(true);
    lay_->addSpacing(4);
    lay_->addWidget(note);

    auto* reset = new QPushButton(tr("Asliga qaytarish"), this);
    reset->setToolTip(tr("Shu saytda rejimni o'chiradi va variantlarni standart holatga qaytaradi"));
    connect(reset, &QPushButton::clicked, this, [this, sid = site->id] {
        fc_->resetOptions(sid);
        fc_->setEnabled(url_, false);
        rebuild();
    });
    auto* bl = new QHBoxLayout();
    bl->addStretch(1);
    bl->addWidget(reset);
    lay_->addLayout(bl);
    adjustSize();
}

void FocusPopup::popupUnder(QWidget* anchor)
{
    adjustSize();
    QPoint p = anchor->mapToGlobal(QPoint(anchor->width() - width(), anchor->height() + 6));
    if (QScreen* s = anchor->screen()) {
        const QRect g = s->availableGeometry();
        p.setX(std::clamp(p.x(), g.left() + 8, g.right() - width() - 8));
    }
    move(p);
    show();
}

} // namespace robin
