#include "CommandPalette.h"

#include "Icons.h"
#include "MemoryText.h"
#include "Theme.h"

#include <QApplication>
#include <algorithm>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

namespace robin {

namespace {

constexpr int kSubRole = Qt::UserRole + 1;
constexpr int kHeaderRole = Qt::UserRole + 2;

class PaletteDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& idx) const override
    {
        return {200, idx.data(kHeaderRole).toBool() ? 30 : 48};
    }
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override
    {
        const Palette& pal = Theme::instance().palette();
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRect r = opt.rect.adjusted(6, 2, -6, -2);
        if (idx.data(kHeaderRole).toBool()) {
            QFont f = Theme::instance().uiFont(12, QFont::DemiBold);
            p->setFont(f);
            p->setPen(pal.yordamchiMatn);
            p->drawText(r.adjusted(8, 0, 0, 0), Qt::AlignLeft | Qt::AlignBottom, idx.data().toString());
            p->restore();
            return;
        }
        if (opt.state & QStyle::State_Selected) {
            p->setPen(Qt::NoPen);
            p->setBrush(pal.faolVaraq);
            p->drawRoundedRect(r, 10, 10);
        } else if (opt.state & QStyle::State_MouseOver) {
            p->setPen(Qt::NoPen);
            p->setBrush(pal.uchinchiSirt);
            p->drawRoundedRect(r, 10, 10);
        }
        const bool sel = opt.state & QStyle::State_Selected;
        const QIcon ic = idx.data(Qt::DecorationRole).value<QIcon>();
        ic.paint(p, QRect(r.left() + 12, r.center().y() - 9, 18, 18));
        const QRect tr = r.adjusted(42, 0, -12, 0);
        p->setFont(Theme::instance().uiFont(14, QFont::Medium));
        p->setPen(sel ? pal.faolVaraqMatn : pal.matn);
        const QString sub = idx.data(kSubRole).toString();
        const QFontMetrics fm(p->font());
        const int titleW = sub.isEmpty() ? tr.width() : tr.width() * 6 / 10;
        p->drawText(QRect(tr.left(), tr.top(), titleW, tr.height()), Qt::AlignVCenter | Qt::AlignLeft,
                    fm.elidedText(idx.data().toString(), Qt::ElideRight, titleW));
        if (!sub.isEmpty()) {
            p->setFont(Theme::instance().uiFont(13));
            p->setPen(sel ? QColor(255, 255, 255, 200) : pal.yordamchiMatn);
            const int sw = tr.width() - titleW - 12;
            p->drawText(QRect(tr.right() - sw, tr.top(), sw, tr.height()), Qt::AlignVCenter | Qt::AlignRight,
                        QFontMetrics(p->font()).elidedText(sub, Qt::ElideMiddle, sw));
        }
        p->restore();
    }
};

// C12: tutuq belgisining turi (O'qish / O‘qish / Oʻqish) va katta-kichik harf qidiruvga xalal bermaydi.
QString key(const QString& s)
{
    return memtext::normalize(s);
}

bool matches(const QString& title, const QString& sub, const QStringList& words)
{
    for (const QString& w : words) {
        if (!title.contains(w) && !sub.contains(w)) {
            return false;
        }
    }
    return true;
}

// Moslik darajasi: nom aynan so'rov — 3, nom so'rov bilan boshlanadi — 2, biror so'z boshidan — 1.
int score(const QString& title, const QString& q)
{
    if (q.isEmpty()) {
        return 0;
    }
    if (title == q) {
        return 3;
    }
    if (title.startsWith(q)) {
        return 2;
    }
    const int at = title.indexOf(q);
    return at > 0 && !title.at(at - 1).isLetterOrNumber() ? 1 : 0;
}

} // namespace

CommandPalette::CommandPalette(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("Palette"));
    setAttribute(Qt::WA_StyledBackground);
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(10, 10, 10, 10);
    l->setSpacing(6);
    edit_ = new QLineEdit(this);
    edit_->setObjectName(QStringLiteral("PaletteEdit"));
    edit_->setPlaceholderText(tr("Varaq, xatcho'p yoki amalni qidiring"));
    edit_->setAccessibleName(tr("Buyruqlar paneli"));
    edit_->installEventFilter(this);
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("PaletteList"));
    list_->setFrameShape(QFrame::NoFrame);
    list_->setItemDelegate(new PaletteDelegate(list_));
    list_->setMouseTracking(true);
    list_->setFocusPolicy(Qt::NoFocus);
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setStyleSheet(QStringLiteral("QListWidget { background: transparent; }"));
    l->addWidget(edit_);
    l->addWidget(list_, 1);
    connect(edit_, &QLineEdit::textChanged, this, &CommandPalette::refresh);
    connect(list_, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        list_->setCurrentItem(it);
        runCurrent();
    });
    hide();
}

QList<PaletteItem> CommandPalette::filter(const QList<PaletteItem>& all, const QString& text, int* hiddenTabs)
{
    const QString q = key(text);
    const QStringList words = q.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (hiddenTabs) {
        *hiddenTabs = 0;
    }
    struct Hit {
        int idx;
        int sc;
    };
    QList<Hit> groups[3];
    for (int i = 0; i < all.size(); ++i) {
        const PaletteItem& it = all.at(i);
        const QString t = key(it.title);
        if (!matches(t, key(it.subtitle), words)) {
            continue;
        }
        groups[int(it.kind)].append({i, score(t, q)});
    }
    int best[3] = {0, 0, 0};
    for (int g = 0; g < 3; ++g) {
        // Guruh ichida eng mos natija yuqoriga (teng bo'lsa asl tartib saqlanadi).
        std::stable_sort(groups[g].begin(), groups[g].end(), [](const Hit& a, const Hit& b) { return a.sc > b.sc; });
        best[g] = groups[g].isEmpty() ? 0 : groups[g].first().sc;
    }
    // Odatiy tartib: varaqlar, xatcho'plar, amallar. Agar amal nomi so'rovga aniqroq mos bo'lsa
    // (masalan «sozlamalar»), o'sha guruh birinchi turadi — ko'p varaq bo'lsa ham amal pastda qolib ketmaydi.
    int order[3] = {0, 1, 2};
    std::stable_sort(order, order + 3, [&](int a, int b) { return best[a] > best[b]; });
    QList<PaletteItem> out;
    for (int g : order) {
        int n = 0;
        for (const Hit& h : groups[g]) {
            // Bo'sh so'rovda xatcho'plar va varaqlar ro'yxati ko'p joy egallamasin — qolgani yozib topiladi.
            if (words.isEmpty() && g == int(PaletteItem::Kind::Xatchop) && n >= 5) {
                break;
            }
            if (words.isEmpty() && g == int(PaletteItem::Kind::Varaq) && n >= kEmptyTabLimit) {
                if (hiddenTabs) {
                    *hiddenTabs = int(groups[g].size()) - n;
                }
                break;
            }
            out.append(all.at(h.idx));
            ++n;
        }
    }
    return out;
}

void CommandPalette::open()
{
    previousFocus_ = QApplication::focusWidget();
    all_ = source_ ? source_() : QList<PaletteItem>{};
    edit_->clear();
    refresh();
    reposition();
    show();
    raise();
    edit_->setFocus(Qt::ShortcutFocusReason);
}

void CommandPalette::close()
{
    hide();
    if (previousFocus_) {
        previousFocus_->setFocus(Qt::OtherFocusReason);
    }
}

void CommandPalette::reposition()
{
    if (!parentWidget()) {
        return;
    }
    const QWidget* p = parentWidget();
    const int w = std::min(640, p->width() - 32);
    const int h = std::min(460, p->height() - 64);
    setGeometry((p->width() - w) / 2, 48, w, h);
}

void CommandPalette::refresh()
{
    int hidden = 0;
    shown_ = filter(all_, edit_->text(), &hidden);
    list_->clear();
    const Palette& pal = Theme::instance().palette();
    int lastKind = -1;
    int first = -1;
    for (int i = 0; i < shown_.size(); ++i) {
        const auto& it = shown_[i];
        if (int(it.kind) != lastKind) {
            lastKind = int(it.kind);
            const char* names[] = {QT_TR_NOOP("OCHIQ VARAQLAR"), QT_TR_NOOP("XATCHO'PLAR"), QT_TR_NOOP("AMALLAR")};
            QString name = tr(names[lastKind]);
            if (lastKind == int(PaletteItem::Kind::Varaq) && hidden > 0) {
                name = tr("%1 · yana %2 ta — nomini yozing").arg(name).arg(hidden);
            }
            auto* h = new QListWidgetItem(name, list_);
            h->setData(kHeaderRole, true);
            h->setFlags(Qt::NoItemFlags);
        }
        auto* li = new QListWidgetItem(it.icon.isNull() ? Icons::get(Ic::Globe, pal.yordamchiMatn) : it.icon, it.title, list_);
        li->setData(kSubRole, it.subtitle);
        li->setData(Qt::UserRole, i);
        li->setToolTip(it.subtitle.isEmpty() ? it.title : it.title + QLatin1Char('\n') + it.subtitle);
        if (first < 0) {
            first = list_->count() - 1;
        }
    }
    if (shown_.isEmpty()) {
        auto* h = new QListWidgetItem(tr("Hech narsa topilmadi"), list_);
        h->setData(kHeaderRole, true);
        h->setFlags(Qt::NoItemFlags);
    }
    if (first >= 0) {
        list_->setCurrentRow(first);
    }
}

void CommandPalette::runCurrent()
{
    QListWidgetItem* li = list_->currentItem();
    if (!li || !(li->flags() & Qt::ItemIsEnabled)) {
        return;
    }
    const int i = li->data(Qt::UserRole).toInt();
    if (i < 0 || i >= shown_.size()) {
        return;
    }
    auto run = shown_[i].run;
    hide();
    if (run) {
        run();
    }
}

bool CommandPalette::eventFilter(QObject* obj, QEvent* e)
{
    if (obj == edit_ && e->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(e);
        auto step = [this](int d) {
            int r = list_->currentRow();
            for (int k = 0; k < list_->count(); ++k) {
                r = (r + d + list_->count()) % list_->count();
                if (list_->item(r)->flags() & Qt::ItemIsEnabled) {
                    list_->setCurrentRow(r);
                    return;
                }
            }
        };
        switch (ke->key()) {
        case Qt::Key_Escape:
            close();
            return true;
        case Qt::Key_Down:
        case Qt::Key_Tab:
            step(1);
            return true;
        case Qt::Key_Up:
        case Qt::Key_Backtab:
            step(-1);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            runCurrent();
            return true;
        default:
            break;
        }
    }
    return QFrame::eventFilter(obj, e);
}

} // namespace robin
