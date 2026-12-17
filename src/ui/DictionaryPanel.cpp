#include "DictionaryPanel.h"

#include "DictDialog.h"
#include "DictReview.h"
#include "FlowLayout.h"
#include "Icons.h"
#include "Theme.h"

#include <QButtonGroup>
#include <functional>
#include <QContextMenuEvent>
#include <QDate>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace robin {

namespace {

class Card : public QFrame {
public:
    Card(std::function<void()> open, std::function<void(QWidget*, const QPoint&)> menu, QWidget* parent)
        : QFrame(parent), open_(std::move(open)), menu_(std::move(menu))
    {
        setObjectName(QStringLiteral("MemoryCard"));
        setAttribute(Qt::WA_StyledBackground);
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
    }

protected:
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint()) && open_) {
            open_();
            return;
        }
        QFrame::mouseReleaseEvent(e);
    }
    void keyPressEvent(QKeyEvent* e) override
    {
        if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) && open_) {
            open_();
            return;
        }
        if (e->key() == Qt::Key_Menu && menu_) {
            menu_(this, mapToGlobal(QPoint(12, height() / 2)));
            return;
        }
        QFrame::keyPressEvent(e);
    }
    void contextMenuEvent(QContextMenuEvent* e) override
    {
        if (menu_) {
            menu_(this, e->globalPos());
        }
    }

private:
    std::function<void()> open_;
    std::function<void(QWidget*, const QPoint&)> menu_;
};

QString when(const QDateTime& d)
{
    if (!d.isValid()) {
        return {};
    }
    const QDate today = QDate::currentDate();
    if (d.date() == today) {
        return QObject::tr("bugun");
    }
    if (d.date() == today.addDays(-1)) {
        return QObject::tr("kecha");
    }
    return d.toString(QStringLiteral("dd.MM.yyyy"));
}

// Kontekstda so'zni qalin qilib ko'rsatish (HTML qochirilgan).
QString contextHtml(const QString& context, const QString& word)
{
    const qsizetype i = context.indexOf(word, 0, Qt::CaseInsensitive);
    if (i < 0 || word.isEmpty()) {
        return context.toHtmlEscaped();
    }
    return context.left(i).toHtmlEscaped() + QStringLiteral("<b>") + context.mid(i, word.size()).toHtmlEscaped()
           + QStringLiteral("</b>") + context.mid(i + word.size()).toHtmlEscaped();
}

} // namespace

DictionaryPage::DictionaryPage(bool maxfiy, QWidget* parent) : QWidget(parent), maxfiy_(maxfiy)
{
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(8);

    // --- Bu sahifada
    pageBox_ = new QFrame(this);
    pageBox_->setObjectName(QStringLiteral("MemorySite"));
    pageBox_->setAttribute(Qt::WA_StyledBackground);
    auto* pl = new QVBoxLayout(pageBox_);
    pl->setContentsMargins(12, 10, 12, 10);
    pl->setSpacing(8);
    auto* pageCap = new QLabel(tr("BU SAHIFADA"), pageBox_);
    pageCap->setObjectName(QStringLiteral("SectionLabel"));
    pl->addWidget(pageCap);
    pageText_ = new QLabel(pageBox_);
    pageText_->setObjectName(QStringLiteral("DictPageText"));
    pageText_->setWordWrap(true);
    pl->addWidget(pageText_);
    chipsHolder_ = new QWidget(pageBox_);
    chipsHolder_->setObjectName(QStringLiteral("DictChips"));
    new FlowLayout(chipsHolder_);
    pl->addWidget(chipsHolder_);
    l->addWidget(pageBox_);

    // --- Takrorlash
    auto* rr = new QHBoxLayout();
    rr->setSpacing(8);
    reviewInfo_ = new QLabel(this);
    reviewInfo_->setObjectName(QStringLiteral("DictReviewInfo"));
    reviewInfo_->setWordWrap(true);
    review_ = new QPushButton(tr("Takrorlash"), this);
    review_->setObjectName(QStringLiteral("Primary"));
    review_->setProperty("role", QStringLiteral("DictReview"));
    review_->setAccessibleName(tr("So'zlarni takrorlash"));
    review_->setCursor(Qt::PointingHandCursor);
    rr->addWidget(reviewInfo_, 1);
    rr->addWidget(review_, 0, Qt::AlignVCenter);
    l->addLayout(rr);

    // --- Qidiruv va daraja
    search_ = new QLineEdit(this);
    search_->setObjectName(QStringLiteral("DictSearch"));
    search_->setPlaceholderText(tr("Lug'atdan qidirish"));
    search_->setAccessibleName(tr("Lug'atdan qidirish"));
    search_->setClearButtonEnabled(true);
    l->addWidget(search_);
    auto* filters = new QWidget(this);
    filters->setObjectName(QStringLiteral("DictFilters"));
    auto* ff = new FlowLayout(filters);
    ff->setContentsMargins(0, 0, 0, 0);
    levels_ = new QButtonGroup(this);
    levels_->setExclusive(true);
    for (int lv = -1; lv < 3; ++lv) {
        auto* b = new QPushButton(filters);
        b->setObjectName(QStringLiteral("DictFilter"));
        b->setProperty("level", lv);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setChecked(lv == -1);
        levels_->addButton(b, lv + 1);
        ff->addWidget(b);
    }
    l->addWidget(filters);

    auto* scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    listHolder_ = new QWidget(scroll);
    listHolder_->setObjectName(QStringLiteral("PanelHolder"));
    list_ = new QVBoxLayout(listHolder_);
    list_->setContentsMargins(0, 0, 6, 0);
    list_->setSpacing(2);
    list_->addStretch(1);
    scroll->setWidget(listHolder_);
    l->addWidget(scroll, 1);
    empty_ = new QLabel(this);
    empty_->setObjectName(QStringLiteral("Muted"));
    empty_->setWordWrap(true);
    empty_->setAlignment(Qt::AlignCenter);
    empty_->setMinimumHeight(90);
    l->addWidget(empty_);

    // Tarjima ishlatilmaydi (o'z tanlovingiz) — buni bir qatorda aytamiz.
    auto* noTr = new QLabel(tr("Tarjima ishlatilmaydi — sahifa matni hech qayerga yuborilmaydi."), this);
    noTr->setObjectName(QStringLiteral("DictNoTranslate"));
    noTr->setWordWrap(true);
    noTr->setToolTip(tr("Tarjima va ikki tilli subtitr tarjima xizmatini talab qiladi. Siz hozircha tarjimasiz "
                        "ishlashni tanlagansiz. Keyinroq yoqilsa, qaysi xizmat ishlatilishi aytilib, alohida ruxsat "
                        "so'raladi."));
    l->addWidget(noTr);

    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(200);
    connect(search_, &QLineEdit::textChanged, timer, qOverload<>(&QTimer::start));
    connect(timer, &QTimer::timeout, this, &DictionaryPage::reload);
    connect(levels_, &QButtonGroup::idClicked, this, &DictionaryPage::reload);
    connect(review_, &QPushButton::clicked, this, &DictionaryPage::openReview);
    connect(&DictionaryStore::instance(), &DictionaryStore::changed, this, [this] {
        if (isVisible()) {
            QTimer::singleShot(0, this, &DictionaryPage::reload);
        }
    });
    setPageMatches({}, false);
}

void DictionaryPage::focusSearch()
{
    search_->setFocus();
}

void DictionaryPage::setPageMatches(const QList<DictMatch>& matches, bool hasPage, const QString& why, bool partial)
{
    auto* flow = chipsHolder_->layout();
    while (QLayoutItem* it = flow->takeAt(0)) {
        if (QWidget* w = it->widget()) {
            w->deleteLater();
        }
        delete it;
    }
    chips_ = 0;
    QString text;
    if (!hasPage) {
        text = why.isEmpty() ? tr("Sahifa ochilganda, undagi lug'at so'zlaringiz shu yerda ko'rinadi.") : why;
    } else if (matches.isEmpty()) {
        text = tr("Bu sahifada lug'atingizdagi so'zlar uchramadi.");
    } else {
        int total = 0;
        for (const DictMatch& m : matches) {
            total += m.count;
        }
        text = tr("Bu sahifada lug'atingizdagi %1 ta so'z bor (jami %2 marta). Bosing — sahifada ko'rsatiladi.")
                   .arg(matches.size())
                   .arg(total);
    }
    if (hasPage && partial) {
        // H01: juda uzun sahifada matnning faqat boshi tekshiriladi — buni ochiq aytamiz.
        text += QStringLiteral("\n") + tr("Sahifa juda uzun: faqat boshidagi taxminan 1 mln belgi tekshirildi — "
                                           "oxiridagi so'zlar bu ro'yxatda bo'lmasligi mumkin.");
    }
    if (maxfiy_) {
        text += QStringLiteral("\n") + tr("Maxfiy oyna: bu yerda lug'atga yangi so'z qo'shilmaydi.");
    }
    pageText_->setText(text);
    for (const DictMatch& m : matches) {
        auto* b = new QPushButton(m.count > 1 ? QStringLiteral("%1 ×%2").arg(m.entry.word).arg(m.count) : m.entry.word,
                                  chipsHolder_);
        b->setObjectName(QStringLiteral("DictChip"));
        b->setProperty("level", m.entry.level);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(m.entry.note.isEmpty() ? tr("Sahifada topish") : m.entry.note.left(200));
        b->setAccessibleName(tr("%1, sahifada %2 marta").arg(m.entry.word).arg(m.count));
        const QString w = m.entry.word;
        connect(b, &QPushButton::clicked, this, [this, w] { emit findInPage(w); });
        flow->addWidget(b);
        ++chips_;
    }
    chipsHolder_->setVisible(chips_ > 0);
    chipsHolder_->updateGeometry();
}

void DictionaryPage::clearList()
{
    while (list_->count() > 1) {
        QLayoutItem* it = list_->takeAt(0);
        if (QWidget* w = it->widget()) {
            w->deleteLater();
        }
        delete it;
    }
    cards_ = 0;
}

void DictionaryPage::reload()
{
    DictionaryStore& ds = DictionaryStore::instance();
    clearList();
    const QString q = search_->text().trimmed();
    const int level = levels_->checkedId() - 1;
    const QList<DictEntry> items = ds.list(q, level, 300);
    for (const DictEntry& e : items) {
        const qint64 id = e.id;
        auto* c = new Card([this, id] { editEntry(id); },
                           [this, e](QWidget* w, const QPoint& pos) { entryMenu(e, w, pos); }, listHolder_);
        auto* v = new QVBoxLayout(c);
        v->setContentsMargins(10, 8, 10, 8);
        v->setSpacing(3);
        auto* top = new QHBoxLayout();
        top->setSpacing(8);
        auto* w = new QLabel(c);
        w->setTextFormat(Qt::PlainText);
        w->setText(e.word);
        w->setWordWrap(true);
        w->setFont(Theme::instance().uiFont(15, QFont::DemiBold));
        w->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto* badge = new QLabel(DictionaryStore::levelName(e.level), c);
        badge->setObjectName(QStringLiteral("DictLevelBadge"));
        badge->setProperty("level", e.level);
        badge->setAttribute(Qt::WA_TransparentForMouseEvents);
        top->addWidget(w, 1);
        top->addWidget(badge, 0, Qt::AlignTop);
        v->addLayout(top);
        if (!e.note.isEmpty()) {
            auto* n = new QLabel(c);
            n->setTextFormat(Qt::PlainText);
            n->setText(e.note);
            n->setWordWrap(true);
            n->setAttribute(Qt::WA_TransparentForMouseEvents);
            v->addWidget(n);
        }
        if (!e.context.isEmpty()) {
            auto* cx = new QLabel(c);
            cx->setObjectName(QStringLiteral("DictContextText"));
            cx->setTextFormat(Qt::RichText);
            cx->setText(QStringLiteral("<i>%1</i>").arg(contextHtml(e.context, e.word)));
            cx->setWordWrap(true);
            cx->setAttribute(Qt::WA_TransparentForMouseEvents);
            v->addWidget(cx);
        }
        QStringList meta;
        if (!e.source.isEmpty()) {
            meta << QUrl(e.source).host();
        }
        if (!e.lang.isEmpty()) {
            meta << e.lang;
        }
        meta << when(e.added);
        auto* m = new QLabel(meta.join(QStringLiteral(" · ")), c);
        m->setObjectName(QStringLiteral("Muted"));
        m->setAttribute(Qt::WA_TransparentForMouseEvents);
        v->addWidget(m);
        c->setAccessibleName(e.word);
        c->setAccessibleDescription(e.note);
        list_->insertWidget(list_->count() - 1, c);
        ++cards_;
    }
    const int total = ds.count();
    if (total == 0) {
        empty_->setText(maxfiy_ ? tr("Lug'at bo'sh.")
                                : tr("Lug'at bo'sh. Sahifada so'zni belgilang, o'ng tugma → «Lug'atga qo'shish» "
                                     "(yoki Ctrl+Shift+Y)."));
    } else {
        empty_->setText(tr("Hech narsa topilmadi."));
    }
    empty_->setVisible(cards_ == 0);
    // Daraja tugmalari soni bilan.
    for (QAbstractButton* b : levels_->buttons()) {
        const int lv = b->property("level").toInt();
        const QString name = lv < 0 ? tr("Hammasi") : DictionaryStore::levelName(lv);
        b->setText(QStringLiteral("%1  %2").arg(name).arg(ds.count(lv)));
    }
    const int due = ds.count(0) + ds.count(1);
    review_->setEnabled(due > 0 && !maxfiy_);
    review_->setVisible(!maxfiy_);
    if (total == 0) {
        reviewInfo_->setText(maxfiy_ ? QString() : tr("So'z qo'shganingizdan keyin shu yerda takrorlaysiz."));
    } else if (due == 0) {
        reviewInfo_->setText(tr("Hamma so'zni bilasiz — takrorlash uchun so'z yo'q."));
    } else {
        reviewInfo_->setText(tr("%1 ta so'z takrorlashni kutyapti.").arg(due));
    }
    reviewInfo_->setVisible(!maxfiy_ || total > 0);
}

void DictionaryPage::openReview()
{
    auto* dlg = new DictReviewDialog(window());
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->open();
}

void DictionaryPage::editEntry(qint64 id)
{
    const auto e = DictionaryStore::instance().entry(id);
    if (!e) {
        reload();
        return;
    }
    auto* dlg = new DictDialog(*e, window());
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    connect(dlg, &QDialog::accepted, this, [this, dlg] { emit message(tr("«%1» saqlandi").arg(dlg->entry().word)); });
    dlg->open();
}

void DictionaryPage::entryMenu(const DictEntry& e, QWidget* w, const QPoint& pos)
{
    QMenu m(w);
    QAction* edit = m.addAction(Icons::get(Ic::Edit), tr("Tahrirlash…"));
    QMenu* lv = m.addMenu(tr("Daraja"));
    for (int i = 0; i < 3; ++i) {
        QAction* a = lv->addAction(DictionaryStore::levelName(i));
        a->setCheckable(true);
        a->setChecked(e.level == i);
        a->setData(i);
    }
    QAction* find = m.addAction(Icons::get(Ic::Search), tr("Ochiq sahifada topish"));
    QAction* src = nullptr;
    if (!e.source.isEmpty()) {
        src = m.addAction(Icons::get(Ic::Globe), tr("Manbani ochish (%1)").arg(QUrl(e.source).host()));
    }
    m.addSeparator();
    QAction* del = m.addAction(Icons::get(Ic::Trash), tr("Lug'atdan o'chirish"));
    QAction* a = m.exec(pos);
    if (!a) {
        return;
    }
    if (a == edit) {
        editEntry(e.id);
    } else if (a == find) {
        emit findInPage(e.word);
    } else if (src && a == src) {
        emit openUrl(QUrl(e.source));
    } else if (a == del) {
        if (DictionaryStore::instance().remove(e.id)) {
            emit removed(e);
        }
    } else if (a->parent() == lv) {
        DictionaryStore::instance().setLevel(e.id, a->data().toInt());
    }
}

} // namespace robin
