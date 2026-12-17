#include "Suggestions.h"

#include "Icons.h"
#include "Settings.h"
#include "Storage.h"
#include "Theme.h"
#include "UrlInput.h"

#include <QAbstractItemView>
#include <QLineEdit>
#include <QPainter>
#include <QSet>
#include <QStandardItemModel>
#include <QStyledItemDelegate>

namespace robin {

namespace {

constexpr int kUrlRole = Qt::UserRole + 1;
constexpr int kKindRole = Qt::UserRole + 2;
constexpr int kIndexRole = Qt::UserRole + 3;

// Ikki qatorli ko'rinish: sarlavha va kulrang manzil.
class SuggestionDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {200, 48}; }
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override
    {
        const Palette& pal = Theme::instance().palette();
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRect r = opt.rect.adjusted(4, 2, -4, -2);
        if (opt.state & (QStyle::State_Selected | QStyle::State_MouseOver)) {
            p->setPen(Qt::NoPen);
            p->setBrush(pal.uchinchiSirt);
            p->drawRoundedRect(r, 8, 8);
        }
        const auto kind = static_cast<Suggestion::Kind>(idx.data(kKindRole).toInt());
        Ic ic = Ic::History;
        switch (kind) {
        case Suggestion::Kind::Varaq: ic = Ic::Duplicate; break;
        case Suggestion::Kind::Xatchop: ic = Ic::Star; break;
        case Suggestion::Kind::Qidiruv: ic = Ic::Search; break;
        case Suggestion::Kind::Manzil: ic = Ic::Globe; break;
        case Suggestion::Kind::Tarix: ic = Ic::History; break;
        }
        Icons::get(ic, pal.yordamchiMatn).paint(p, QRect(r.left() + 10, r.center().y() - 9, 18, 18));
        const int x = r.left() + 40;
        const int w = r.width() - 50;
        QFont f = Theme::instance().uiFont(14);
        p->setFont(f);
        p->setPen(pal.matn);
        const QString title = idx.data(Qt::DisplayRole).toString();
        p->drawText(QRect(x, r.top() + 5, w, 20), Qt::AlignLeft | Qt::AlignVCenter,
                    p->fontMetrics().elidedText(title, Qt::ElideRight, w));
        f.setPixelSize(12);
        p->setFont(f);
        p->setPen(pal.yordamchiMatn);
        QString sub = idx.data(kUrlRole).toString();
        if (kind == Suggestion::Kind::Varaq) {
            sub = QObject::tr("Ochiq varaqqa o'tish · %1").arg(sub);
        }
        p->drawText(QRect(x, r.top() + 24, w, 18), Qt::AlignLeft | Qt::AlignVCenter,
                    p->fontMetrics().elidedText(sub, Qt::ElideMiddle, w));
        p->restore();
    }
};

bool matches(const QString& text, const QString& title, const QString& url)
{
    return title.contains(text, Qt::CaseInsensitive) || url.contains(text, Qt::CaseInsensitive);
}

// B07: bir xil sahifani turli yozilishda ham bitta deb bilish uchun kalit
// ("https://Example.com/" va "https://example.com" — bitta sahifa).
QString urlKey(const QString& s)
{
    QUrl u(s);
    if (!u.isValid() || u.scheme().isEmpty()) {
        return s;
    }
    u.setHost(u.host().toLower());
    QString k = u.adjusted(QUrl::RemoveFragment | QUrl::StripTrailingSlash | QUrl::NormalizePathSegments).toString();
    if (k.startsWith(QLatin1String("http://"))) {
        k.remove(0, 7);
    } else if (k.startsWith(QLatin1String("https://"))) {
        k.remove(0, 8);
    }
    if (k.startsWith(QLatin1String("www."))) {
        k.remove(0, 4);
    }
    return k;
}

} // namespace

Suggestions::Suggestions(QLineEdit* edit, QObject* parent)
    : QObject(parent), edit_(edit)
{
    model_ = new QStandardItemModel(this);
    completer_ = new QCompleter(model_, this);
    completer_->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    completer_->setCaseSensitivity(Qt::CaseInsensitive);
    completer_->setCompletionRole(kUrlRole);
    completer_->setMaxVisibleItems(8);
    completer_->popup()->setItemDelegate(new SuggestionDelegate(completer_->popup()));
    completer_->popup()->setObjectName(QStringLiteral("SuggestionPopup"));
    edit_->setCompleter(completer_);

    connect(edit_, &QLineEdit::textEdited, this, &Suggestions::refresh);
    connect(edit_, &QLineEdit::returnPressed, this, &Suggestions::schedule);
    connect(completer_, qOverload<const QModelIndex&>(&QCompleter::activated), this, [this](const QModelIndex& idx) {
        const int i = idx.row();
        if (i >= 0 && i < current_.size()) {
            pending_ = current_.at(i);
        }
        schedule();
    });
}

QList<Suggestion> Suggestions::build(const QString& textIn, const QList<Suggestion>& tabs, int limit)
{
    QList<Suggestion> out;
    const QString text = textIn.trimmed();
    if (text.isEmpty()) {
        return out;
    }
    QSet<QString> seen;
    QSet<QString> typed;   // yozilgan manzilning o'zi — ochiq varaq bilan bir qatorda turishi mumkin
    auto full = [&] { return out.size() >= limit; };
    auto add = [&](const Suggestion& s) {
        if (full()) {
            return;
        }
        const QString key = urlKey(s.url);
        if (seen.contains(key)) {
            return;
        }
        if (s.kind == Suggestion::Kind::Manzil) {
            // B07: yozilgan manzil ochiq varaqdagi bilan bir xil bo'lsa ham, keyin «Ochiq varaqqa o'tish»
            // qatori yo'qolmasin — Manzil faqat o'zini belgilaydi.
            typed.insert(key);
        } else {
            seen.insert(key);
        }
        if (s.kind != Suggestion::Kind::Manzil && s.kind != Suggestion::Kind::Varaq && typed.contains(key)) {
            return;   // tarix/xatcho'p yozilgan manzilni takrorlamasin
        }
        out << s;
    };
    // 1. Yozilgan matnning o'zi: manzil yoki qidiruv.
    const auto r = UrlInput::resolve(text, Settings::instance().searchEngine().urlTemplate);
    if (r.kind == UrlInputResult::Kind::Manzil) {
        add({Suggestion::Kind::Manzil, r.url.toDisplayString(), r.url.toString(), -1});
    } else if (r.kind == UrlInputResult::Kind::Qidiruv) {
        add({Suggestion::Kind::Qidiruv, QObject::tr("«%1» — %2 da qidirish").arg(text, Settings::instance().searchEngine().name),
             r.url.toString(), -1});
        // B04: "example.design" — sayt ham, so'z ham bo'lishi mumkin: manzilni ochish ham taklif qilinadi.
        const QUrl alt = UrlInput::addressAlternative(text);
        if (alt.isValid()) {
            add({Suggestion::Kind::Manzil, QObject::tr("Manzilni ochish: %1").arg(alt.host()), alt.toString(), -1});
        }
    }
    // 2. Ochiq varaqlar: yozilgan manzilga aynan mos varaq birinchi turadi.
    QList<Suggestion> exact;
    QList<Suggestion> rest;
    for (const Suggestion& t : tabs) {
        if (typed.contains(urlKey(t.url))) {
            exact << t;
        } else if (matches(text, t.title, t.url)) {
            rest << t;
        }
    }
    for (const Suggestion& t : exact) {
        add(t);
    }
    for (const Suggestion& t : rest) {
        add(t);
    }
    // 3. Xatcho'plar, 4. tarix — ro'yxat to'lsa bazadan ortiqcha o'qilmaydi.
    if (!full()) {
        for (const Bookmark& b : Storage::instance().bookmarks(text)) {
            add({Suggestion::Kind::Xatchop, b.title, b.url, -1});
            if (full()) {
                break;
            }
        }
    }
    if (!full()) {
        for (const Visit& v : Storage::instance().suggestions(text, limit)) {
            add({Suggestion::Kind::Tarix, v.title.isEmpty() ? v.url : v.title, v.url, -1});
            if (full()) {
                break;
            }
        }
    }
    return out;
}

void Suggestions::schedule()
{
    // Enter ham, taklif tanlash ham bir hodisada kelishi mumkin — bitta harakatga birlashtiramiz.
    if (scheduled_) {
        return;
    }
    scheduled_ = true;
    QMetaObject::invokeMethod(this, &Suggestions::commit, Qt::QueuedConnection);
}

void Suggestions::commit()
{
    scheduled_ = false;
    hidePopup();
    Suggestion s;
    if (pending_) {
        s = *pending_;
        pending_.reset();
    } else {
        const QString text = edit_->text().trimmed();
        if (text.isEmpty()) {
            return;
        }
        const auto r = UrlInput::resolve(text, Settings::instance().searchEngine().urlTemplate);
        s.kind = r.kind == UrlInputResult::Kind::Manzil ? Suggestion::Kind::Manzil : Suggestion::Kind::Qidiruv;
        s.title = text;
        s.url = r.url.toString();
    }
    emit committed(s);
}

void Suggestions::hidePopup()
{
    completer_->popup()->hide();
}

void Suggestions::refresh(const QString& text)
{
    current_ = build(text, tabs_ ? tabs_() : QList<Suggestion>());
    model_->clear();
    for (const Suggestion& s : current_) {
        auto* it = new QStandardItem(s.title);
        it->setData(s.url, kUrlRole);
        it->setData(static_cast<int>(s.kind), kKindRole);
        it->setData(s.tabIndex, kIndexRole);
        model_->appendRow(it);
    }
    if (current_.isEmpty()) {
        completer_->popup()->hide();
        return;
    }
    completer_->setCompletionPrefix(QString());
    completer_->complete();
    // Birinchi qatorni belgilamaymiz: Enter yozilgan matnning o'zini ochadi.
    completer_->popup()->setCurrentIndex(QModelIndex());
}

} // namespace robin
