#include "MemoryPanel.h"

#include "Icons.h"
#include "MemoryStore.h"
#include "MemoryText.h"
#include "Notice.h"
#include "Settings.h"
#include "Theme.h"

#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace robin {

namespace {

// Bosiladigan natija kartasi (sichqoncha, Enter/Probel va o'ng tugma menyusi).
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
        return QObject::tr("bugun %1").arg(d.toString(QStringLiteral("HH:mm")));
    }
    if (d.date() == today.addDays(-1)) {
        return QObject::tr("kecha %1").arg(d.toString(QStringLiteral("HH:mm")));
    }
    return d.toString(QStringLiteral("dd.MM.yyyy"));
}

QString locText(MemoryKind kind, qint64 loc)
{
    if (kind == MemoryKind::Pdf && loc > 0) {
        return QObject::tr("PDF, %1-bet").arg(loc);
    }
    if (kind == MemoryKind::Video && loc >= 0) {
        return QObject::tr("Video, %1").arg(memtext::formatSeconds(loc));
    }
    return memoryKindName(kind);
}

QString snippetHtml(const QString& text, int start, int length)
{
    if (start < 0 || length <= 0 || start + length > text.size()) {
        return text.toHtmlEscaped();
    }
    return text.left(start).toHtmlEscaped() + QStringLiteral("<b>") + text.mid(start, length).toHtmlEscaped()
           + QStringLiteral("</b>") + text.mid(start + length).toHtmlEscaped();
}

QString mb(qint64 bytes)
{
    return QString::number(double(bytes) / (1024.0 * 1024.0), 'f', bytes < 10 * 1024 * 1024 ? 1 : 0);
}

} // namespace

MemoryPage::MemoryPage(bool maxfiy, QWidget* parent)
    : QWidget(parent), maxfiy_(maxfiy)
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    stack_ = new QStackedWidget(this);
    outer->addWidget(stack_);

    // --- Xotira o'chiq
    auto* off = new QWidget(stack_);
    auto* ol = new QVBoxLayout(off);
    ol->setContentsMargins(0, 0, 0, 0);
    ol->setSpacing(10);
    auto* expl = new QLabel(tr("Brauzer xotirasi siz tanlagan saytlardagi sahifalarni, PDF va video subtitrlarini "
                               "eslab qoladi. Keyin ularni so'z bilan qidirib, o'qishni to'xtagan joyingizdan davom "
                               "ettirasiz.\n\n"
                               "• Hammasi faqat shu kompyuterda saqlanadi, hech qayerga yuborilmaydi.\n"
                               "• Faqat siz ruxsat bergan saytlar eslab qolinadi.\n"
                               "• Maxfiy oyna, kirish, to'lov va parol bor sahifalar hech qachon yozilmaydi.\n"
                               "• Saqlash muddati va hajmini Sozlamalarda belgilaysiz, istalgan payt hammasini o'chirasiz."),
                            off);
    expl->setWordWrap(true);
    expl->setObjectName(QStringLiteral("Muted"));
    auto* enable = new QPushButton(tr("Brauzer xotirasini yoqish"), off);
    enable->setObjectName(QStringLiteral("Primary"));
    enable->setAccessibleName(tr("Brauzer xotirasini yoqish"));
    ol->addWidget(expl);
    ol->addWidget(enable);
    ol->addStretch(1);
    stack_->addWidget(off);
    connect(enable, &QPushButton::clicked, this, [this] {
        Settings::instance().setMemoryEnabled(true);
        if (!MemoryStore::instance().isOpen() && !MemoryStore::instance().open()) {
            emit message(tr("Xotira bazasini ochib bo'lmadi: %1").arg(MemoryStore::instance().lastError()));
        }
        reload();
    });

    // --- Xotira yoqilgan
    auto* on = new QWidget(stack_);
    auto* l = new QVBoxLayout(on);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(8);
    auto* site = new QFrame(on);
    site->setObjectName(QStringLiteral("MemorySite"));
    site->setAttribute(Qt::WA_StyledBackground);
    auto* sl = new QVBoxLayout(site);
    sl->setContentsMargins(12, 10, 12, 10);
    sl->setSpacing(8);
    siteText_ = new QLabel(site);
    siteText_->setWordWrap(true);
    siteText_->setObjectName(QStringLiteral("MemorySiteText"));
    siteBtn_ = new QPushButton(site);
    siteBtn_->setObjectName(QStringLiteral("MemorySiteButton"));
    pageBtn_ = new QPushButton(tr("Faqat shu sahifani"), site);
    pageBtn_->setObjectName(QStringLiteral("MemoryPageButton"));
    pageBtn_->setToolTip(tr("Saytga ruxsat bermasdan, faqat ochiq turgan sahifani eslab qolish"));
    auto* br = new QHBoxLayout();
    br->setSpacing(8);
    br->addWidget(siteBtn_, 1);
    br->addWidget(pageBtn_);
    sl->addWidget(siteText_);
    sl->addLayout(br);
    l->addWidget(site);
    if (maxfiy_) {
        siteBtn_->hide();
        pageBtn_->hide();
    }
    connect(siteBtn_, &QPushButton::clicked, this, [this] {
        const QString key = memtext::siteKey(url_);
        if (MemoryStore::instance().isSiteAllowed(key)) {
            QMessageBox mb(QMessageBox::Question, tr("Saytni xotiradan chiqarish"),
                           tr("%1 dan eslab qolingan barcha sahifalar o'chiriladi.").arg(key), QMessageBox::NoButton, this);
            QPushButton* y = mb.addButton(tr("Chiqarish"), QMessageBox::AcceptRole);
            QPushButton* n = mb.addButton(tr("Bekor qilish"), QMessageBox::RejectRole);
            y->setObjectName(QStringLiteral("Danger"));
            mb.setDefaultButton(n);
            mb.exec();
            if (mb.clickedButton() == y) {
                emit forgetSite();
            }
        } else {
            emit rememberSite();
        }
    });
    connect(pageBtn_, &QPushButton::clicked, this, &MemoryPage::rememberPage);

    search_ = new QLineEdit(on);
    search_->setObjectName(QStringLiteral("MemorySearch"));
    search_->setPlaceholderText(tr("Xotiradan qidirish, masalan: interfeys ranglari"));
    search_->setAccessibleName(tr("Xotiradan qidirish"));
    search_->setClearButtonEnabled(true);
    l->addWidget(search_);

    auto* scroll = new QScrollArea(on);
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
    empty_ = new QLabel(on);
    empty_->setObjectName(QStringLiteral("Muted"));
    empty_->setWordWrap(true);
    empty_->setAlignment(Qt::AlignCenter);
    empty_->setMinimumHeight(90);
    l->addWidget(empty_);

    auto* foot = new QHBoxLayout();
    status_ = new QLabel(on);
    status_->setObjectName(QStringLiteral("Muted"));
    status_->setWordWrap(true);
    auto* sites = new QPushButton(tr("Saytlar…"), on);
    sites->setToolTip(tr("Xotiraga ruxsat berilgan saytlar"));
    foot->addWidget(status_, 1);
    foot->addWidget(sites, 0, Qt::AlignTop);
    l->addLayout(foot);
    connect(sites, &QPushButton::clicked, this, &MemoryPage::sitesMenu);
    stack_->addWidget(on);

    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(220);
    connect(search_, &QLineEdit::textChanged, timer, qOverload<>(&QTimer::start));
    connect(timer, &QTimer::timeout, this, &MemoryPage::reload);
    connect(&MemoryStore::instance(), &MemoryStore::changed, this, [this] {
        if (isVisible()) {
            QTimer::singleShot(0, this, &MemoryPage::reload);
        }
    });
}

void MemoryPage::setCurrentUrl(const QUrl& url)
{
    url_ = url;
    rebuildSite();
}

void MemoryPage::focusSearch()
{
    if (stack_->currentIndex() == 1) {
        search_->setFocus();
    }
}

void MemoryPage::rebuildSite()
{
    MemoryStore& ms = MemoryStore::instance();
    const bool web = url_.isValid() && (url_.scheme() == QLatin1String("http") || url_.scheme() == QLatin1String("https")
                                        || url_.isLocalFile());
    if (maxfiy_) {
        siteText_->setText(tr("Bu maxfiy oyna: bu yerdagi sahifalar xotiraga yozilmaydi. Qidirish mumkin."));
        return;
    }
    if (!web) {
        siteText_->setText(tr("Sayt ochilganda bu yerda uni xotiraga qo'shish mumkin bo'ladi."));
        siteBtn_->setEnabled(false);
        siteBtn_->setText(tr("Bu saytni eslab qolish"));
        pageBtn_->setEnabled(false);
        return;
    }
    const QString key = memtext::siteKey(url_);
    if (memtext::isSensitiveUrl(url_)) {
        siteText_->setText(tr("%1 — kirish, hisob yoki to'lov sahifasi. Bunday sahifalar eslab qolinmaydi.").arg(key));
        siteBtn_->setEnabled(false);
        siteBtn_->setText(tr("Bu saytni eslab qolish"));
        pageBtn_->setEnabled(false);
        return;
    }
    const bool allowed = ms.isOpen() && ms.isSiteAllowed(key);
    const bool has = ms.isOpen() && ms.hasPage(memtext::cleanUrl(url_).toString());
    siteText_->setText(allowed ? tr("%1 — xotirada. Bu saytda ochgan sahifalaringiz o'zi eslab qolinadi.").arg(key)
                               : tr("%1 — xotirada emas.%2")
                                     .arg(key, has ? tr(" Shu sahifa alohida eslab qolingan.") : QString()));
    siteBtn_->setEnabled(true);
    siteBtn_->setText(allowed ? tr("Saytni xotiradan chiqarish") : tr("Bu saytni eslab qolish"));
    siteBtn_->setObjectName(allowed ? QStringLiteral("Danger") : QStringLiteral("Primary"));
    siteBtn_->style()->unpolish(siteBtn_);
    siteBtn_->style()->polish(siteBtn_);
    // Sayt butunlay ruxsat etilgan bo'lsa «faqat shu sahifa» tugmasi kerak emas.
    pageBtn_->setVisible(!allowed && !maxfiy_);
    pageBtn_->setText(has && !allowed ? tr("Sahifani yangilash") : tr("Faqat shu sahifani"));
}

void MemoryPage::clearList()
{
    while (list_->count() > 1) {
        QLayoutItem* it = list_->takeAt(0);
        if (QWidget* w = it->widget()) {
            w->deleteLater();
        }
        delete it;
    }
    results_ = 0;
}

void MemoryPage::addHeader(const QString& text)
{
    auto* lab = new QLabel(text, listHolder_);
    lab->setObjectName(QStringLiteral("SectionLabel"));
    lab->setContentsMargins(4, 8, 0, 2);
    list_->insertWidget(list_->count() - 1, lab);
}

QWidget* MemoryPage::addCard(const QString& title, const QString& meta, const QString& snippet,
                             std::function<void()> open, std::function<void(QWidget*, const QPoint&)> menu)
{
    auto* c = new Card(std::move(open), std::move(menu), listHolder_);
    auto* v = new QVBoxLayout(c);
    v->setContentsMargins(10, 8, 10, 8);
    v->setSpacing(3);
    auto* t = new QLabel(c);
    t->setTextFormat(Qt::PlainText);
    t->setText(title);
    t->setWordWrap(true);
    t->setFont(Theme::instance().uiFont(14, QFont::DemiBold));
    t->setAttribute(Qt::WA_TransparentForMouseEvents);
    v->addWidget(t);
    if (!meta.isEmpty()) {
        auto* m = new QLabel(c);
        m->setTextFormat(Qt::PlainText);
        m->setText(meta);
        m->setObjectName(QStringLiteral("Muted"));
        m->setWordWrap(true);
        m->setAttribute(Qt::WA_TransparentForMouseEvents);
        v->addWidget(m);
    }
    if (!snippet.isEmpty()) {
        auto* s = new QLabel(c);
        s->setTextFormat(Qt::RichText);
        s->setText(snippet);
        s->setWordWrap(true);
        s->setAttribute(Qt::WA_TransparentForMouseEvents);
        v->addWidget(s);
    }
    c->setAccessibleName(title);
    c->setAccessibleDescription(meta);
    list_->insertWidget(list_->count() - 1, c);
    ++results_;
    return c;
}

std::function<void(QWidget*, const QPoint&)> MemoryPage::pageMenu(qint64 id, const MemoryTarget& target)
{
    return [this, id, target](QWidget* w, const QPoint& pos) {
        QMenu m(w);
        QAction* here = m.addAction(tr("Shu varaqda ochish"));
        QAction* nt = m.addAction(tr("Yangi varaqda ochish"));
        m.addSeparator();
        QAction* del = m.addAction(Icons::get(Ic::Trash), tr("Xotiradan o'chirish"));
        QAction* a = m.exec(pos);
        if (a == here) {
            emit openTarget(target, false);
        } else if (a == nt) {
            emit openTarget(target, true);
        } else if (a == del) {
            if (!MemoryStore::instance().removePage(id)) {
                notice::failed(this, tr("Sahifa xotiradan o'chirilmadi."), MemoryStore::instance().lastError());
            }
        }
    };
}

void MemoryPage::showHits(const QString& q, const QList<MemoryHit>& hits)
{
    for (const MemoryHit& h : hits) {
        MemoryTarget tg;
        tg.url = h.url;
        tg.kind = h.kind;
        tg.loc = h.loc;
        tg.anchor = h.body.left(200);
        const QString meta = QStringLiteral("%1 • %2 • %3").arg(h.site, locText(h.kind, h.loc), when(h.saved));
        addCard(h.title.isEmpty() ? h.url : h.title, meta, snippetHtml(h.snippet, h.hitStart, h.hitLength),
                [this, tg] { emit openTarget(tg, true); }, pageMenu(h.pageId, tg));
    }
    MemoryStore& ms = MemoryStore::instance();
    empty_->setText(ms.pageCount() == 0 ? tr("Xotira hali bo'sh. Saytga ruxsat bering yoki sahifani eslab qoling.")
                                        : tr("«%1» bo'yicha hech narsa topilmadi.").arg(q));
    empty_->setVisible(hits.isEmpty());
}

void MemoryPage::reload()
{
    Settings& st = Settings::instance();
    MemoryStore& ms = MemoryStore::instance();
    if (!st.memoryEnabled()) {
        stack_->setCurrentIndex(0);
        return;
    }
    if (!ms.isOpen() && !ms.open()) {
        stack_->setCurrentIndex(0);
        emit message(tr("Xotira bazasini ochib bo'lmadi: %1").arg(ms.lastError()));
        return;
    }
    stack_->setCurrentIndex(1);
    rebuildSite();

    const QString q = search_->text().trimmed();
    if (!q.isEmpty()) {
        // F06: qidiruv fonda; faqat eng so'nggi so'rov javobi chiziladi, eski kartalar shu paytgacha turadi.
        const quint64 seq = ++searchSeq_;
        ms.searchAsync(q, 40, this, [this, seq, q](const QList<MemoryHit>& hits) {
            if (seq != searchSeq_ || search_->text().trimmed() != q) {
                return;
            }
            clearList();
            showHits(q, hits);
        });
        return;
    }
    ++searchSeq_;
    clearList();
    {
        const QList<MemoryPageInfo> pages = ms.pages(60);
        bool head = false;
        int shown = 0;
        for (const MemoryPageInfo& p : pages) {
            if (!p.place || shown >= 8) {
                continue;
            }
            const MemoryPlace& pl = *p.place;
            const bool meaningful = pl.loc > 0 || pl.fraction > 0.05;
            if (!meaningful) {
                continue;
            }
            if (!head) {
                addHeader(tr("DAVOM ETISH"));
                head = true;
            }
            MemoryTarget tg;
            tg.url = p.url;
            tg.kind = p.kind;
            tg.anchor = pl.anchor;
            tg.loc = pl.loc;
            tg.fraction = pl.fraction;
            QString where;
            if (p.kind == MemoryKind::Pdf && pl.loc > 0) {
                where = tr("%1-betda to'xtagansiz").arg(pl.loc);
            } else if (pl.loc >= 0 && p.kind == MemoryKind::Video) {
                where = tr("%1 da to'xtagansiz").arg(memtext::formatSeconds(pl.loc));
            } else {
                where = tr("%1% o'qilgan").arg(qRound(pl.fraction * 100));
            }
            addCard(p.title.isEmpty() ? p.url : p.title, QStringLiteral("%1 • %2 • %3").arg(p.site, where, when(pl.when)),
                    pl.anchor.isEmpty() ? QString() : (pl.anchor.left(140) + QStringLiteral("…")).toHtmlEscaped(),
                    [this, tg] { emit openTarget(tg, true); }, pageMenu(p.id, tg));
            ++shown;
        }
        const QList<MemoryGroup> groups = ms.groups();
        if (!groups.isEmpty()) {
            addHeader(tr("ISH GURUHLARI"));
        }
        for (const MemoryGroup& g : groups) {
            QStringList names;
            for (const MemoryGroupTab& t : g.tabs) {
                names << (t.title.isEmpty() ? t.url : t.title);
            }
            const qint64 gid = g.id;
            addCard(g.name, tr("%1 ta varaq • %2").arg(g.tabs.size()).arg(when(g.saved)),
                    names.mid(0, 4).join(QStringLiteral(" · ")).toHtmlEscaped(),
                    [this, g] { emit restoreGroup(g); },
                    [this, g, gid](QWidget* w, const QPoint& pos) {
                        QMenu m(w);
                        QAction* open = m.addAction(tr("Guruhni ochish"));
                        QAction* del = m.addAction(Icons::get(Ic::Trash), tr("Guruhni o'chirish"));
                        QAction* a = m.exec(pos);
                        if (a == open) {
                            emit restoreGroup(g);
                        } else if (a == del) {
                            MemoryStore::instance().removeGroup(gid);
                        }
                    });
        }
        if (!pages.isEmpty()) {
            addHeader(tr("YAQINDA ESLAB QOLINGAN"));
        }
        for (int i = 0; i < pages.size() && i < 12; ++i) {
            const MemoryPageInfo& p = pages[i];
            MemoryTarget tg;
            tg.url = p.url;
            tg.kind = p.kind;
            addCard(p.title.isEmpty() ? p.url : p.title,
                    QStringLiteral("%1 • %2 • %3").arg(p.site, memoryKindName(p.kind), when(p.saved)), QString(),
                    [this, tg] { emit openTarget(tg, true); }, pageMenu(p.id, tg));
        }
        empty_->setText(tr("Xotira hali bo'sh. Yuqoridagi tugma bilan saytga ruxsat bering — "
                           "shu saytda o'qigan sahifalaringiz shu yerda qidiriladi."));
        empty_->setVisible(pages.isEmpty() && groups.isEmpty());
    }
    status_->setText(tr("%1 ta sahifa, %2 MB, %3")
                         .arg(ms.pageCount())
                         .arg(mb(ms.sizeBytes()))
                         .arg(ms.hasFullText() ? tr("tezkor qidiruv") : tr("oddiy qidiruv")));
}

void MemoryPage::sitesMenu()
{
    MemoryStore& ms = MemoryStore::instance();
    QMenu m(this);
    const QStringList sites = ms.sites();
    if (sites.isEmpty()) {
        m.addAction(tr("Hali birorta sayt qo'shilmagan"))->setEnabled(false);
    }
    for (const QString& s : sites) {
        QMenu* sub = m.addMenu(s);
        sub->addAction(Icons::get(Ic::Trash), tr("Xotiradan chiqarish (sahifalari ham o'chadi)"), this,
                       [this, s] {
                           if (!MemoryStore::instance().removeSite(s)) {
                               notice::failed(this, tr("Sayt xotiradan chiqarilmadi."), MemoryStore::instance().lastError());
                           }
                       });
    }
    m.exec(QCursor::pos());
    rebuildSite();
}

} // namespace robin
