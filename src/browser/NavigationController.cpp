#include "NavigationController.h"

#include <algorithm>

#include <QWebEngineHistory>
#include <QWebEnginePage>

namespace robin {

NavigationController::NavigationController(QObject* parent)
    : QObject(parent), sync_(std::make_unique<HistorySync>(model_))
{
}

void NavigationController::detach()
{
    if (page_) {
        disconnect(page_, nullptr, this, nullptr);
    }
    page_ = nullptr;
}

void NavigationController::attach(QWebEnginePage* page)
{
    page_ = page;
    // Har signal faqat «suratni qayta o'qish» uchun turtki: o'zgarish bo'lmasa model tegilmaydi.
    connect(page, &QWebEnginePage::urlChanged, this, [this] { sync(); });
    connect(page, &QWebEnginePage::titleChanged, this, [this](const QString& t) {
        sync();
        if (!t.isEmpty() && model_.sarlavhaQoy(t.toStdString())) {
            emit changed();
        }
    });
    connect(page, &QWebEnginePage::loadStarted, this, [this] { sync(); });
    connect(page, &QWebEnginePage::loadFinished, this, [this](bool ok) {
        if (!ok) {
            // Xato yoki bekor qilish: dvigatel joyida qoldi — kutilgan o'tishni unutamiz.
            sync_->bekorQilish();
        }
        sync();
    });
}

EngineSnapshot NavigationController::snapshot() const
{
    EngineSnapshot s;
    if (!page_) {
        return s;
    }
    QWebEngineHistory* h = page_->history();
    s.soni = h->count();
    s.joriy = s.soni > 0 ? h->currentItemIndex() : -1;
    s.url = s.soni > 0 ? h->currentItem().url().toString().toStdString() : std::string();
    return s;
}

SyncNatija NavigationController::sync()
{
    if (!page_) {
        return SyncNatija::OzgarishYoq;
    }
    const SyncNatija r = sync_->qabul(snapshot(), [this] {
        std::vector<std::string> urls;
        const auto items = page_->history()->items();
        urls.reserve(static_cast<std::size_t>(items.size()));
        for (const QWebEngineHistoryItem& it : items) {
            urls.push_back(it.url().toString().toStdString());
        }
        return urls;
    });
    if (r != SyncNatija::OzgarishYoq) {
        // Yangi yozuvga dvigatel sarlavhasini darhol beramiz.
        const QString t = page_->title();
        if (!t.isEmpty()) {
            model_.sarlavhaQoy(t.toStdString());
        }
        const Entry* e = model_.hozir();
        emit synced(r, e ? e->id : 0);
        emit changed();
    }
    return r;
}

void NavigationController::hint(NavHint h)
{
    sync_->ishora(h);
}

bool NavigationController::back()
{
    if (!page_ || !model_.canBack()) {
        return false;
    }
    sync();   // avval suratni yangilaymiz
    QWebEngineHistory* h = page_->history();
    const int target = h->currentItemIndex() - 1;
    if (target < 0) {
        return false;
    }
    sync_->kutish(target);
    h->goToItem(h->itemAt(target));
    return true;
}

bool NavigationController::forward()
{
    if (!page_ || !model_.canForward()) {
        return false;
    }
    sync();
    QWebEngineHistory* h = page_->history();
    const int target = h->currentItemIndex() + 1;
    if (target >= h->count()) {
        return false;
    }
    sync_->kutish(target);
    h->goToItem(h->itemAt(target));
    return true;
}

bool NavigationController::goToEntry(quint64 id)
{
    if (!page_) {
        return false;
    }
    sync();
    // Model va dvigatel bir xil tartibda: yozuvning o'rni = dvigatel indeksi.
    const auto all = model_.tarix();
    int pos = -1;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].id == id) {
            pos = static_cast<int>(i);
            break;
        }
    }
    QWebEngineHistory* h = page_->history();
    if (pos < 0 || pos >= h->count() || pos == h->currentItemIndex()) {
        return false;
    }
    sync_->kutish(pos);
    h->goToItem(h->itemAt(pos));
    return true;
}

namespace {
QVector<NavEntry> convert(const std::vector<Entry>& v)
{
    QVector<NavEntry> r;
    r.reserve(static_cast<int>(v.size()));
    for (const Entry& e : v) {
        r.push_back({e.id, QString::fromStdString(e.url), QString::fromStdString(e.title)});
    }
    return r;
}
} // namespace

QVector<NavEntry> NavigationController::backEntries(int n) const
{
    return convert(model_.oldingilar(static_cast<std::size_t>(n)));
}

QVector<NavEntry> NavigationController::forwardEntries(int n) const
{
    return convert(model_.keyingilar(static_cast<std::size_t>(n)));
}

QVector<NavEntry> NavigationController::entries() const
{
    return convert(model_.tarix());
}

int NavigationController::currentIndex() const
{
    const auto i = model_.joriyIndeks();
    return i ? static_cast<int>(*i) : -1;
}

quint64 NavigationController::currentId() const
{
    const Entry* e = model_.hozir();
    return e ? e->id : 0;
}

void NavigationController::restoreModel(const QVector<NavEntry>& entries, int current)
{
    // Varaq hali «uxlayapti» (dvigatel yaratilmagan) — model sessiyadagi yozuvlardan.
    std::vector<Entry> v;
    v.reserve(static_cast<std::size_t>(entries.size()));
    for (const NavEntry& e : entries) {
        v.push_back({0, e.url.toStdString(), e.title.toStdString()});
    }
    model_.tiklash(v, current < 0 ? 0 : static_cast<std::size_t>(current));
    emit changed();
}

void NavigationController::adoptEngine()
{
    // Dvigatel tarixi sessiyadan tiklandi: model aynan dvigatel yozuvlaridan quriladi,
    // shunda o'rinlar (indekslar) albatta mos keladi.
    if (!page_) {
        return;
    }
    QWebEngineHistory* h = page_->history();
    std::vector<Entry> v;
    const auto items = h->items();
    for (const QWebEngineHistoryItem& it : items) {
        v.push_back({0, it.url().toString().toStdString(), it.title().toStdString()});
    }
    if (v.empty()) {
        model_.tozalash();
    } else {
        model_.tiklash(v, static_cast<std::size_t>(std::max(0, h->currentItemIndex())));
    }
    sync_->suratniQayta(snapshot());
    emit changed();
}

} // namespace robin
