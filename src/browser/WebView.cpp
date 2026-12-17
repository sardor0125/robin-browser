#include "WebView.h"

#include "DictionaryStore.h"

#include <QAction>
#include <QChildEvent>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPointer>
#include <QWebEngineContextMenuRequest>
#include <QWebEnginePage>

namespace robin {

WebView::WebView(QWidget* parent)
    : QWebEngineView(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
}

void WebView::localizeActions()
{
    QWebEnginePage* p = page();
    if (!p) {
        return;
    }
    struct Nom {
        QWebEnginePage::WebAction a;
        const char* matn;
    };
    static const Nom nomlar[] = {
        {QWebEnginePage::Back, QT_TR_NOOP("Orqaga")},
        {QWebEnginePage::Forward, QT_TR_NOOP("Oldinga")},
        {QWebEnginePage::Reload, QT_TR_NOOP("Qayta yuklash")},
        {QWebEnginePage::Stop, QT_TR_NOOP("To'xtatish")},
        {QWebEnginePage::Cut, QT_TR_NOOP("Kesib olish")},
        {QWebEnginePage::Copy, QT_TR_NOOP("Nusxalash")},
        {QWebEnginePage::Paste, QT_TR_NOOP("Qo'yish")},
        {QWebEnginePage::PasteAndMatchStyle, QT_TR_NOOP("Formatsiz qo'yish")},
        {QWebEnginePage::Undo, QT_TR_NOOP("Bekor qilish")},
        {QWebEnginePage::Redo, QT_TR_NOOP("Qaytarish")},
        {QWebEnginePage::SelectAll, QT_TR_NOOP("Hammasini belgilash")},
        {QWebEnginePage::OpenLinkInThisWindow, QT_TR_NOOP("Havolani shu varaqda ochish")},
        {QWebEnginePage::OpenLinkInNewTab, QT_TR_NOOP("Havolani yangi varaqda ochish")},
        {QWebEnginePage::OpenLinkInNewWindow, QT_TR_NOOP("Havolani yangi oynada ochish")},
        {QWebEnginePage::OpenLinkInNewBackgroundTab, QT_TR_NOOP("Havolani orqa varaqda ochish")},
        {QWebEnginePage::CopyLinkToClipboard, QT_TR_NOOP("Havola manzilini nusxalash")},
        {QWebEnginePage::DownloadLinkToDisk, QT_TR_NOOP("Havolani yuklab olish")},
        {QWebEnginePage::CopyImageToClipboard, QT_TR_NOOP("Rasmni nusxalash")},
        {QWebEnginePage::CopyImageUrlToClipboard, QT_TR_NOOP("Rasm manzilini nusxalash")},
        {QWebEnginePage::DownloadImageToDisk, QT_TR_NOOP("Rasmni saqlash")},
        {QWebEnginePage::CopyMediaUrlToClipboard, QT_TR_NOOP("Media manzilini nusxalash")},
        {QWebEnginePage::DownloadMediaToDisk, QT_TR_NOOP("Mediani saqlash")},
        {QWebEnginePage::ToggleMediaControls, QT_TR_NOOP("Boshqaruvni ko'rsatish")},
        {QWebEnginePage::ToggleMediaLoop, QT_TR_NOOP("Takrorlash")},
        {QWebEnginePage::ToggleMediaPlayPause, QT_TR_NOOP("Ijro / Pauza")},
        {QWebEnginePage::ToggleMediaMute, QT_TR_NOOP("Ovozni o'chirish")},
        {QWebEnginePage::SavePage, QT_TR_NOOP("Sahifani saqlash")},
        {QWebEnginePage::ViewSource, QT_TR_NOOP("Sahifa manbasi")},
        {QWebEnginePage::InspectElement, QT_TR_NOOP("Elementni tekshirish")},
    };
    for (const Nom& n : nomlar) {
        if (QAction* a = p->action(n.a)) {
            a->setText(tr(n.matn));
        }
    }
}

void WebView::contextMenuEvent(QContextMenuEvent* e)
{
    localizeActions();
    QMenu* menu = createStandardContextMenu();
    // Dasturchi vositalari ulanmagan — «Elementni tekshirish» bandini yashiramiz.
    if (QAction* insp = page()->action(QWebEnginePage::InspectElement)) {
        menu->removeAction(insp);
    }
    // «Yangi oynada» varag'i bizda yangi varaqqa ochiladi — chalkashlik bo'lmasin.
    if (QAction* w = page()->action(QWebEnginePage::OpenLinkInNewWindow)) {
        menu->removeAction(w);
    }
    // Internet sahifasidagi qiymatni yangi varaqdagi «Jonli bosh sahifa»ga qo'shish.
    const QString scheme = page()->url().scheme().toLower();
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
        menu->addSeparator();
        QAction* live = menu->addAction(tr("Bosh sahifaga qo'shish (qiymatni kuzatish)…"));
        live->setObjectName(QStringLiteral("LiveAddAction"));
        QPointer<WebView> self(this);
        connect(live, &QAction::triggered, this, [self] {
            if (self) {
                emit self->liveAddRequested();
            }
        });
        QAction* edit = menu->addAction(tr("Saytni moslash (yashirish, rang, eslatma)…"));
        edit->setObjectName(QStringLiteral("SiteEditAction"));
        connect(edit, &QAction::triggered, this, [self] {
            if (self) {
                emit self->siteEditRequested();
            }
        });
        // Belgilangan so'zni shaxsiy lug'atga qo'shish. Kiritish maydonidagi matn olinmaydi.
        const QWebEngineContextMenuRequest* req = lastContextMenuRequest();
        const QString sel = req ? req->selectedText().simplified() : QString();
        if (req && !req->isContentEditable() && !sel.isEmpty()) {
            const QString shown = sel.size() > 32 ? sel.left(31) + QChar(0x2026) : sel;
            const bool known = DictionaryStore::instance().find(DictionaryStore::cleanWord(sel)).has_value();
            QAction* dict = menu->addAction(known ? tr("Lug'atda bor: «%1» — ko'rish…").arg(shown)
                                                  : tr("Lug'atga qo'shish: «%1»…").arg(shown));
            dict->setObjectName(QStringLiteral("DictAddAction"));
            connect(dict, &QAction::triggered, this, [self, sel] {
                if (self) {
                    emit self->dictAddRequested(sel);
                }
            });
        }
    }
    // Ko'rinadigan hududdan matn, kod, formula, jadval va rang olish (internet yoki fayl sahifasi).
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https") || scheme == QLatin1String("file")) {
        if (scheme == QLatin1String("file")) {
            menu->addSeparator();
        }
        QAction* cap = menu->addAction(tr("Hududdan olish (matn, rang, jadval)…  Alt+C"));
        cap->setObjectName(QStringLiteral("CaptureAction"));
        QPointer<WebView> me(this);
        connect(cap, &QAction::triggered, this, [me] {
            if (me) {
                emit me->captureRequested();
            }
        });
    }
    menu->setAttribute(Qt::WA_DeleteOnClose, true);
    menu->popup(e->globalPos());
}

void WebView::childEvent(QChildEvent* e)
{
    QWebEngineView::childEvent(e);
    // Chromium kontentni ichki bola vidjetda chizadi: sichqoncha voqealari o'shanga keladi.
    if (e->type() == QEvent::ChildAdded && e->child()->isWidgetType()) {
        e->child()->installEventFilter(this);
    }
}

bool WebView::eventFilter(QObject* obj, QEvent* e)
{
    if (e->type() == QEvent::MouseButtonPress) {
        auto* me = static_cast<QMouseEvent*>(e);
        if (me->button() == Qt::BackButton) {
            emit backRequested();
            return true;
        }
        if (me->button() == Qt::ForwardButton) {
            emit forwardRequested();
            return true;
        }
    }
    if (e->type() == QEvent::MouseButtonRelease) {
        auto* me = static_cast<QMouseEvent*>(e);
        if (me->button() == Qt::BackButton || me->button() == Qt::ForwardButton) {
            return true;
        }
    }
    return QWebEngineView::eventFilter(obj, e);
}

} // namespace robin
