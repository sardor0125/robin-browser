#include "BrowserWindow.h"

#include "DesignPicker.h"

#include "CaptureController.h"
#include "CaptureOverlay.h"
#include "CommandPalette.h"
#include "DownloadManager.h"
#include "FocusController.h"
#include "FocusPopup.h"
#include "DictDialog.h"
#include "DictHighlight.h"
#include "DictScript.h"
#include "DictionaryPanel.h"
#include "DictionaryStore.h"
#include "Icons.h"
#include "KidsWindow.h"
#include "LiveDialog.h"
#include "LivePicker.h"
#include "SiteEditBar.h"
#include "SiteEditor.h"
#include "SiteStyleController.h"
#include "LiveStore.h"
#include "MemoryPanel.h"
#include "MemoryStore.h"
#include "MemoryText.h"
#include "NewTabPage.h"
#include "Overlays.h"
#include "Panels.h"
#include "ProcessStats.h"
#include "ProfileManager.h"
#include "SessionKeeper.h"
#include "Settings.h"
#include "Sidebar.h"
#include "Storage.h"
#include "Suggestions.h"
#include "Theme.h"
#include "Toolbar.h"
#include "UrlInput.h"
#include "WebPage.h"
#include "WebView.h"

#include <algorithm>

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QClipboard>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPointer>
#include <QDateTime>
#include <QEventLoop>
#include <memory>
#include <QMessageBox>
#include <QPushButton>
#include <QMouseEvent>
#include <QScreen>
#include <QStackedLayout>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWebEngineFindTextResult>
#include <QWebEngineFullScreenRequest>
#include <QWebEngineNewWindowRequest>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWidgetAction>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

namespace robin {

namespace {

QList<BrowserWindow*>& allWindows()
{
    static QList<BrowserWindow*> w;
    return w;
}

constexpr int kResizeMargin = 6;

std::function<bool(const QString&, const QString&)>& confirmHook()
{
    static std::function<bool(const QString&, const QString&)> h;
    return h;
}

} // namespace

void BrowserWindow::setConfirmHook(std::function<bool(const QString&, const QString&)> hook)
{
    confirmHook() = std::move(hook);
}

bool BrowserWindow::hookedConfirm(const QString& title, const QString& text, bool* answer)
{
    if (!confirmHook()) {
        return false;
    }
    *answer = confirmHook()(title, text);
    return true;
}

bool BrowserWindow::confirm(const QString& title, const QString& text, const QString& yes)
{
    if (confirmHook()) {
        return confirmHook()(title, text);
    }
    QMessageBox mb(QMessageBox::Question, title, text, QMessageBox::NoButton, this);
    QPushButton* ok = mb.addButton(yes, QMessageBox::AcceptRole);
    QPushButton* no = mb.addButton(tr("Bekor qilish"), QMessageBox::RejectRole);
    mb.setDefaultButton(no);
    mb.exec();
    return mb.clickedButton() == ok;
}

int BrowserWindow::unsavedTabCount(const QList<BrowserTab*>& tabs, int timeoutMs) const
{
    // Har varaqdan asinxron javob olinadi va qisqa kutiladi. Javob kelmagan varaq — ehtiyotdan «bor».
    struct Holat {
        int kutilmoqda = 0;
        int bor = 0;
    };
    auto h = std::make_shared<Holat>();
    QEventLoop loop;
    QPointer<QEventLoop> lp(&loop);
    for (BrowserTab* t : tabs) {
        if (!t || t->isDormant() || t->isNewTab() || !t->page()) {
            continue;
        }
        ++h->kutilmoqda;
        t->hasUnsavedInput([h, lp](bool u) {
            h->bor += u ? 1 : 0;
            if (--h->kutilmoqda == 0 && lp) {
                lp->quit();
            }
        });
    }
    if (h->kutilmoqda > 0) {
        QTimer::singleShot(timeoutMs, &loop, &QEventLoop::quit);
        loop.exec(QEventLoop::ExcludeUserInputEvents);
    }
    return h->bor + std::max(0, h->kutilmoqda);
}

bool BrowserWindow::requestCloseTabs(const QList<BrowserTab*>& tabs)
{
    QList<QPointer<BrowserTab>> list;
    for (BrowserTab* t : tabs) {
        if (t && tabs_.contains(t)) {
            list.append(t);
        }
    }
    if (list.isEmpty()) {
        return false;
    }
    const int n = unsavedTabCount(tabs);
    if (n > 0) {
        const QString text = tabs.size() == 1
            ? tr("Bu varaqda yozilgan, hali yuborilmagan matn bor. Varaq yopilsa, u yo'qoladi.")
            : tr("%1 ta varaqda yozilgan, hali yuborilmagan matn bor. Varaqlar yopilsa, u yo'qoladi.").arg(n);
        if (!confirm(tr("Yozilgan matn yo'qoladi"), text, tabs.size() == 1 ? tr("Varaqni yopish") : tr("Varaqlarni yopish"))) {
            return false;
        }
    }
    for (const QPointer<BrowserTab>& p : list) {
        if (p && tabs_.contains(p.data())) {
            closeTab(tabs_.indexOf(p.data()));
        }
    }
    return true;
}

QList<BrowserWindow*> BrowserWindow::windows()
{
    return allWindows();
}

BrowserWindow::BrowserWindow(bool maxfiy, QWidget* parent)
    : QMainWindow(parent), maxfiy_(maxfiy)
{
    allWindows().append(this);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowIcon(QIcon(QStringLiteral(":/robin/assets/Robin.ico")));
    setMinimumSize(800, 560);
    focus_ = ProfileManager::instance().focus(maxfiy_);
    downloads_ = ProfileManager::instance().downloads(maxfiy_);
    ProfileManager::instance().siteStyle(maxfiy_);   // saqlangan sayt moslamalari sahifalarga qo'llanadi
    // Tejamkorlik: har daqiqada bir marta — juda yengil tekshiruv.
    sleepTimer_ = new QTimer(this);
    sleepTimer_->setInterval(60 * 1000);
    connect(sleepTimer_, &QTimer::timeout, this, [this] { sleepIdleTabs(QDateTime::currentMSecsSinceEpoch()); });
    sleepTimer_->start();
    // Brauzer xotirasi: o'qilgan joy har 30 soniyada (faqat eslab qolingan sahifa uchun) saqlanadi.
    memory_ = new MemoryCapture(this);
    if (!maxfiy_) {
        placeTimer_ = new QTimer(this);
        placeTimer_->setInterval(30 * 1000);
        connect(placeTimer_, &QTimer::timeout, this, [this] { saveMemoryPlace(currentTab()); });
        placeTimer_->start();
    }
    compact_ = Settings::instance().compactTitleBar();
    if (compact_) {
        setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    }
    buildUi();
    buildActions();
    updateFrameMode();

    connect(focus_, &FocusController::changed, this, [this] {
        for (BrowserTab* t : std::as_const(tabs_)) {
            if (t->page()) {
                focus_->applyTo(t->page());
            }
        }
        refreshChrome();
    });
    connect(downloads_, &DownloadManager::started, this, [this](const QString& name) {
        if (!isActiveWindow() && !isVisible()) {
            return;
        }
        toast_->show(tr("Yuklanmoqda: %1").arg(name), tr("Ko'rsatish"), [this] { openPanel(QStringLiteral("downloads")); });
    });
    connect(downloads_, &DownloadManager::finished, this, [this](const QString& name, bool ok) {
        if (!isActiveWindow()) {
            return;
        }
        toast_->show(ok ? tr("Yuklab olindi: %1").arg(name) : tr("Yuklab bo'lmadi: %1").arg(name), tr("Ko'rsatish"),
                     [this] { openPanel(QStringLiteral("downloads")); });
    });
    connect(&Storage::instance(), &Storage::bookmarksChanged, this, [this] {
        bookmarksDirty_ = true;
        refreshChrome();
    });
    connect(&Theme::instance(), &Theme::changed, this, [this] {
        root_->setStyleSheet(maxfiy_ ? Theme::instance().styleSheet(true) : QString());
        applyDarkCaption();
        // Uslub almashgach butun oyna qayta chiziladi (aks holda ba'zi joylar eski rangda qolishi mumkin).
        QTimer::singleShot(0, root_, [r = root_] { r->update(); });
        refreshTabs();
        refreshChrome();
    });

    resize(1440, 900);
    if (QScreen* s = QGuiApplication::primaryScreen()) {
        const QRect g = s->availableGeometry();
        if (g.width() < 1480 || g.height() < 940) {
            resize(std::min(1440, g.width() - 40), std::min(900, g.height() - 40));
        }
        move(g.center() - rect().center());
    }
}

BrowserWindow::~BrowserWindow()
{
    allWindows().removeAll(this);
    // Sahifalar profildan oldin o'chishi kerak: varaqlarni hozir o'chiramiz.
    for (BrowserTab* t : std::as_const(tabs_)) {
        delete t;
    }
    tabs_.clear();
    if (maxfiy_) {
        // Oxirgi maxfiy oyna yopildi: maxfiy profil (cookie, kesh, yuklamalar) butunlay tashlanadi.
        bool boshqaMaxfiy = false;
        for (BrowserWindow* w : allWindows()) {
            boshqaMaxfiy = boshqaMaxfiy || w->isPrivate();
        }
        if (!boshqaMaxfiy) {
            ProfileManager::instance().releasePrivate();
        }
    } else {
        SessionKeeper::instance().schedule();
    }
}

// ------------------------------------------------------------------ qurilish

void BrowserWindow::buildUi()
{
    root_ = new QWidget(this);
    root_->setObjectName(QStringLiteral("RobinRoot"));
    root_->setAttribute(Qt::WA_StyledBackground);
    root_->setMouseTracking(true);
    root_->installEventFilter(this);
    if (maxfiy_) {
        root_->setStyleSheet(Theme::instance().styleSheet(true));
    }
    auto* h = new QHBoxLayout(root_);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    sidebar_ = new Sidebar(maxfiy_, root_);
    sidebar_->setCollapsed(!maxfiy_ && Settings::instance().sidebarCollapsed(), false);
    h->addWidget(sidebar_);

    auto* right = new QWidget(root_);
    auto* v = new QVBoxLayout(right);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    toolbar_ = new Toolbar(maxfiy_, right);
    v->addWidget(toolbar_);
    // «Saytni moslash» paneli sahifa ustida suzmaydi — sahifani pastga suradi, hech narsani yopmaydi.
    editBar_ = new SiteEditBar(right);
    v->addWidget(editBar_);
    connect(editBar_, &SiteEditBar::closeClicked, this, &BrowserWindow::finishSiteEdit);
    // Asosiy baza ochilmagan bo'lsa — doimiy ko'rinib turadigan ogohlantirish (tarix jimgina yo'qolmasin).
    {
        auto* note = new QFrame(right);
        note->setObjectName(QStringLiteral("StorageNotice"));
        note->setAttribute(Qt::WA_StyledBackground);
        note->setStyleSheet(QStringLiteral("#StorageNotice { background: %1; border-bottom: 1px solid %2; }")
                                .arg(Theme::instance().palette().xato.lighter(185).name(),
                                     Theme::instance().palette().xato.name()));
        auto* nl = new QHBoxLayout(note);
        nl->setContentsMargins(14, 6, 10, 6);
        auto* text = new QLabel(note);
        text->setWordWrap(true);
        text->setStyleSheet(QStringLiteral("color: #3a1010;"));
        auto* retry = new QPushButton(tr("Qayta urinish"), note);
        nl->addWidget(text, 1);
        nl->addWidget(retry);
        v->addWidget(note);
        auto refresh = [note, text] {
            Storage& st = Storage::instance();
            note->setVisible(!st.isOpen());
            if (!st.isOpen()) {
                text->setText(tr("Tarix, xatcho'plar va tezkor havolalar hozir saqlanmayapti: baza ochilmadi.%1")
                                  .arg(st.lastError().isEmpty() ? QString() : QStringLiteral(" (%1)").arg(st.lastError())));
            }
        };
        refresh();
        connect(&Storage::instance(), &Storage::statusChanged, note, refresh);
        connect(retry, &QPushButton::clicked, note, [] { Storage::instance().open(); });
    }
    content_ = new QWidget(right);
    content_->setObjectName(QStringLiteral("ContentArea"));
    content_->setAttribute(Qt::WA_StyledBackground);
    content_->installEventFilter(this);
    stack_ = new QStackedLayout(content_);
    stack_->setContentsMargins(0, 0, 0, 0);
    v->addWidget(content_, 1);
    h->addWidget(right, 1);
    setCentralWidget(root_);

    loading_ = new LoadingBar(content_);
    findBar_ = new FindBar(content_);
    panel_ = new SidePanel(maxfiy_, downloads_, content_);
    palette_ = new CommandPalette(content_);
    toast_ = new Toast(content_);
    capture_ = new CaptureController(content_, this);
    connect(capture_, &CaptureController::message, this, [this](const QString& m) { toast_->show(m); });
    permission_ = new PermissionBar(content_);
    status_ = new StatusBubble(content_);

    // Yon panel
    connect(sidebar_, &Sidebar::newTabRequested, this, [this] { addTab(); });
    connect(sidebar_, &Sidebar::panelRequested, this, [this](const QString& key) {
        if (panel_->current() == key && panel_->isVisible()) {
            panel_->closePanel();
        } else {
            openPanel(key);
        }
    });
    connect(sidebar_, &Sidebar::collapsedChanged, this, [this](bool c) {
        if (!maxfiy_) {
            Settings::instance().setSidebarCollapsed(c);
        }
    });
    TabList* list = sidebar_->tabs();
    connect(list, &TabList::activated, this, &BrowserWindow::setCurrent);
    connect(list, &TabList::closeRequested, this, [this](int i) {
        if (BrowserTab* t = tabAt(i)) {
            requestCloseTabs({t});
        }
    });
    connect(list, &TabList::moveRequested, this, &BrowserWindow::moveTab);
    connect(list, &TabList::contextMenuRequested, this, &BrowserWindow::showTabMenu);
    connect(list, &TabList::muteToggled, this, [this](int i) {
        if (BrowserTab* t = tabAt(i)) {
            t->setMuted(!t->isMuted());
        }
    });

    // Asboblar qatori
    connect(toolbar_, &Toolbar::backClicked, this, [this] {
        if (auto* t = currentTab()) {
            t->back();
        }
    });
    connect(toolbar_, &Toolbar::forwardClicked, this, [this] {
        if (auto* t = currentTab()) {
            t->forward();
        }
    });
    connect(toolbar_, &Toolbar::reloadClicked, this, [this] {
        if (auto* t = currentTab()) {
            t->reload();
        }
    });
    connect(toolbar_, &Toolbar::stopClicked, this, [this] {
        if (auto* t = currentTab()) {
            t->stop();
        }
    });
    connect(toolbar_, &Toolbar::historyMenuAboutToShow, this, &BrowserWindow::fillHistoryMenu);
    connect(toolbar_, &Toolbar::starClicked, this, [this] {
        if (auto* t = currentTab()) {
            BookmarkDialog::editForPage(t->title(), t->url(), this);
        }
    });
    connect(toolbar_, &Toolbar::focusClicked, this, &BrowserWindow::toggleFocusMode);
    toolbar_->focusButton()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(toolbar_->focusButton(), &QWidget::customContextMenuRequested, this, [this] {
        if (currentTab()) {
            showFocusPopup(toolbar_->focusButton());
        }
    });
    connect(toolbar_, &Toolbar::moreClicked, this, &BrowserWindow::showMoreMenu);
    connect(toolbar_, &Toolbar::siteInfoClicked, this, &BrowserWindow::showSiteInfo);
    connect(toolbar_, &Toolbar::zoomClicked, this, [this] { zoomBy(0); });
    connect(toolbar_, &Toolbar::escapePressed, this, [this] {
        if (auto* t = currentTab()) {
            t->focusContent();
        }
    });
    connect(toolbar_, &Toolbar::minimizeClicked, this, &QWidget::showMinimized);
    connect(toolbar_, &Toolbar::maximizeClicked, this, [this] { isMaximized() ? showNormal() : showMaximized(); });
    connect(toolbar_, &Toolbar::closeClicked, this, &QWidget::close);
    toolbar_->suggestions()->setTabProvider([this] { return tabSuggestions(); });
    connect(toolbar_->suggestions(), &Suggestions::committed, this, &BrowserWindow::onSuggestion);

    // Qatlamlar
    connect(panel_, &SidePanel::openUrl, this, [this](const QUrl& u, bool newTab) {
        if (newTab) {
            addTab(u, false);
        } else if (auto* t = currentTab()) {
            t->load(u);
        }
    });
    connect(panel_, &SidePanel::closed, this, [this] {
        sidebar_->setActivePanel(QString());
        layoutOverlays();   // yangi varaq guruhi yana butun kenglikda joylashadi
        if (auto* t = currentTab()) {
            t->focusContent();
        }
    });
    connect(panel_, &SidePanel::message, this, &BrowserWindow::showToast);
    connect(panel_, &SidePanel::memoryShown, this, [this] {
        BrowserTab* t = currentTab();
        panel_->memoryPage()->setCurrentUrl(t && !t->isNewTab() ? t->url() : QUrl());
    });
    connect(panel_, &SidePanel::dictionaryShown, this, &BrowserWindow::refreshDictMatches);
    connect(panel_, &SidePanel::findInPage, this, [this](const QString& w) {
        BrowserTab* t = currentTab();
        if (!t || !t->page() || t->isNewTab()) {
            return;
        }
        findBar_->open(w);
        layoutOverlays();
        find(w, false, false);
    });
    connect(panel_, &SidePanel::dictionaryRemoved, this, [this](const DictEntry& e) {
        toast_->show(tr("«%1» lug'atdan o'chirildi").arg(e.word), tr("Qaytarish"), [e] {
            DictEntry back = e;
            back.id = 0;
            DictionaryStore::instance().save(back);
        }, 7000);
    });
    connect(&DictionaryStore::instance(), &DictionaryStore::changed, this, [this] {
        if (panel_->current() == QLatin1String("dictionary") && panel_->isVisible()) {
            QTimer::singleShot(0, this, &BrowserWindow::refreshDictMatches);
        }
        scheduleDictHighlight();
    });
    connect(&Settings::instance(), &Settings::changed, this, [this](const QString& key) {
        if (key == QLatin1String("dict/highlight")) {
            scheduleDictHighlight();
        }
    });
    connect(panel_, &SidePanel::openMemory, this, [this](const MemoryTarget& tg, bool newTab) { openMemoryTarget(tg, newTab); });
    connect(panel_, &SidePanel::restoreGroup, this, &BrowserWindow::restoreMemoryGroup);
    connect(panel_, &SidePanel::memoryAction, this, &BrowserWindow::memoryAction);
    palette_->setSource([this] { return paletteItems(); });
    connect(findBar_, &FindBar::findRequested, this, &BrowserWindow::find);
    connect(findBar_, &FindBar::closed, this, [this] {
        ++findSeq_;
        if (auto* t = currentTab(); t && t->page()) {
            t->page()->findText(QString());
            t->focusContent();
        }
    });
    connect(permission_, &PermissionBar::answered, this, [this](bool grant) {
        if (auto* t = currentTab()) {
            t->answerPermission(grant);
        }
    });
}

void BrowserWindow::buildActions()
{
    auto add = [this](const QList<QKeySequence>& keys, auto fn) {
        auto* a = new QAction(this);
        a->setShortcuts(keys);
        a->setShortcutContext(Qt::WindowShortcut);
        connect(a, &QAction::triggered, this, fn);
        addAction(a);
        return a;
    };
    add({QKeySequence(QStringLiteral("Ctrl+T"))}, [this] { addTab(); });
    add({QKeySequence(QStringLiteral("Ctrl+W")), QKeySequence(QStringLiteral("Ctrl+F4"))}, [this] {
        if (BrowserTab* t = currentTab()) {
            requestCloseTabs({t});
        }
    });
    add({QKeySequence(QStringLiteral("Ctrl+Shift+T"))}, [this] { reopenClosedTab(); });
    add({QKeySequence(QStringLiteral("Ctrl+Tab")), QKeySequence(QStringLiteral("Ctrl+PgDown"))}, [this] {
        if (!tabs_.isEmpty()) {
            setCurrent((current_ + 1) % tabs_.size());
        }
    });
    add({QKeySequence(QStringLiteral("Ctrl+Shift+Tab")), QKeySequence(QStringLiteral("Ctrl+PgUp"))}, [this] {
        if (!tabs_.isEmpty()) {
            setCurrent((current_ - 1 + tabs_.size()) % tabs_.size());
        }
    });
    for (int i = 1; i <= 9; ++i) {
        add({QKeySequence(QStringLiteral("Ctrl+%1").arg(i))}, [this, i] {
            if (tabs_.isEmpty()) {
                return;
            }
            setCurrent(i == 9 ? int(tabs_.size()) - 1 : std::min<int>(i - 1, int(tabs_.size()) - 1));
        });
    }
    add({QKeySequence(QStringLiteral("Ctrl+N"))}, [] {
        auto* w = new BrowserWindow(false);
        w->addTab();
        w->show();
    });
    add({QKeySequence(QStringLiteral("Ctrl+Shift+N"))}, [] {
        auto* w = new BrowserWindow(true);
        w->addTab();
        w->show();
    });
    add({QKeySequence(QStringLiteral("Ctrl+L")), QKeySequence(QStringLiteral("Alt+D")), QKeySequence(QStringLiteral("F6"))},
        [this] {
            BrowserTab* t = currentTab();
            if (t && t->isNewTab() && t->newTabPage()) {
                t->newTabPage()->focusSearch();
            } else {
                toolbar_->focusAddress();
            }
        });
    add({QKeySequence(QStringLiteral("Ctrl+K")), QKeySequence(QStringLiteral("Ctrl+Shift+A"))}, [this] {
        if (palette_->isVisible()) {
            palette_->close();
        } else {
            palette_->open();
        }
    });
    add({QKeySequence(QStringLiteral("Alt+Left"))}, [this] {
        if (auto* t = currentTab()) {
            t->back();
        }
    });
    add({QKeySequence(QStringLiteral("Alt+Right"))}, [this] {
        if (auto* t = currentTab()) {
            t->forward();
        }
    });
    add({QKeySequence(QStringLiteral("Ctrl+R")), QKeySequence(QStringLiteral("F5"))}, [this] {
        if (auto* t = currentTab()) {
            t->reload();
        }
    });
    add({QKeySequence(Qt::Key_Escape)}, [this] {
        if (capture_ && capture_->isActive()) {
            capture_->cancel();
        } else if (palette_->isVisible()) {
            palette_->close();
        } else if (findBar_->isVisible()) {
            findBar_->hide();
            emit findBar_->closed();
        } else if (panel_->isVisible()) {
            panel_->closePanel();
        } else if (webFullScreen_ || isFullScreen()) {
            if (webFullScreen_ && currentTab() && currentTab()->page()) {
                currentTab()->page()->triggerAction(QWebEnginePage::ExitFullScreen);
            } else {
                toggleFullScreen();
            }
        } else if (auto* t = currentTab(); t && t->isLoading()) {
            t->stop();
        }
    });
    add({QKeySequence(QStringLiteral("Ctrl+D"))}, [this] {
        if (auto* t = currentTab(); t && !t->url().isEmpty()) {
            BookmarkDialog::editForPage(t->title(), t->url(), this);
        }
    });
    add({QKeySequence(QStringLiteral("Ctrl+H"))}, [this] { openPanel(QStringLiteral("history")); });
    add({QKeySequence(QStringLiteral("Ctrl+Shift+M"))}, [this] { openPanel(QStringLiteral("memory")); });
    add({QKeySequence(QStringLiteral("Ctrl+J"))}, [this] { openPanel(QStringLiteral("downloads")); });
    add({QKeySequence(QStringLiteral("Ctrl+Shift+U"))}, [this] { openPanel(QStringLiteral("dictionary")); });
    add({QKeySequence(QStringLiteral("Ctrl+Shift+Y"))}, [this] { addToDictionary(); });
    add({QKeySequence(QStringLiteral("Alt+C"))}, [this] { startCapture(); });
    add({QKeySequence(QStringLiteral("Ctrl+Shift+O"))}, [this] { openPanel(QStringLiteral("bookmarks")); });
    add({QKeySequence(QStringLiteral("Ctrl+F")), QKeySequence(QStringLiteral("F3"))}, [this] {
        if (auto* t = currentTab(); t && t->page() && !t->isNewTab()) {
            findBar_->open();
            layoutOverlays();
        }
    });
    add({QKeySequence(QStringLiteral("Ctrl+=")), QKeySequence(QStringLiteral("Ctrl++")), QKeySequence(QStringLiteral("Ctrl+Shift+="))},
        [this] { zoomBy(1); });
    add({QKeySequence(QStringLiteral("Ctrl+-"))}, [this] { zoomBy(-1); });
    add({QKeySequence(QStringLiteral("Ctrl+0"))}, [this] { zoomBy(0); });
    add({QKeySequence(QStringLiteral("F11"))}, [this] { toggleFullScreen(); });
    add({QKeySequence(QStringLiteral("Ctrl+Shift+F"))}, [this] { toggleFocusMode(); });
    add({QKeySequence(QStringLiteral("Ctrl+B"))}, [this] { sidebar_->setCollapsed(!sidebar_->isCollapsed()); });
    // Butun Robin'dan chiqish: barcha oynalar birga saqlanadi, keyin yopiladi.
    add({QKeySequence(QStringLiteral("Ctrl+Shift+Q"))}, [] { SessionKeeper::instance().quitAll(); });
}

void BrowserWindow::updateFrameMode()
{
    toolbar_->setWindowControlsVisible(compact_);
    if (compact_) {
        root_->layout()->setContentsMargins(1, 1, 1, 1);
    }
}

// ------------------------------------------------------------------ varaqlar

BrowserTab* BrowserWindow::addTab(const QUrl& url, bool activate, bool afterCurrent)
{
    auto* tab = new BrowserTab(maxfiy_, content_);
    tab->setTabProvider([this] { return tabSuggestions(); });
    int pos = tabs_.size();
    if (afterCurrent && current_ >= 0 && !url.isEmpty()) {
        pos = current_ + 1;
        while (pos < tabs_.size() && tabs_[pos]->isPinned()) {
            ++pos;
        }
    }
    tabs_.insert(pos, tab);
    stack_->addWidget(tab);
    if (!maxfiy_) {
        SessionKeeper::instance().schedule();
    }
    if (pos <= current_) {
        ++current_;
    }
    connectTab(tab);
    if (!url.isEmpty()) {
        tab->load(url);
    }
    if (activate || current_ < 0) {
        setCurrent(pos);
        if (url.isEmpty()) {
            QTimer::singleShot(0, tab, [tab] { tab->focusContent(); });
        }
    } else {
        refreshTabs();
    }
    return tab;
}

void BrowserWindow::connectTab(BrowserTab* tab)
{
    // Sahifa yuklanayotganda «changed» bir necha o'n marta keladi (sarlavha, ikonka, manzil...).
    // Har biriga darhol butun panelni qayta chizmaymiz: bitta navbatdagi yangilashga yig'amiz.
    connect(tab, &BrowserTab::changed, this, [this, tab] {
        scheduleRefresh(tab == currentTab());
        if (!maxfiy_) {
            SessionKeeper::instance().schedule();
        }
        // Yuklash tugagach chiziq so'nadi (oxirgi foiz xabari «hali yuklanmoqda» bilan keladi).
        if (tab == currentTab() && !tab->isLoading()) {
            loading_->setProgress(100, false);
        }
    });
    connect(tab, &BrowserTab::loadProgress, this, [this, tab](int p) {
        if (tab == currentTab()) {
            loading_->setProgress(p, tab->isLoading());
        }
    });
    connect(tab, &BrowserTab::linkHovered, this, [this, tab](const QString& u) {
        if (tab == currentTab()) {
            status_->showUrl(u);
        }
    });
    connect(tab, &BrowserTab::message, this, &BrowserWindow::showToast);
    connect(tab, &BrowserTab::liveAddRequested, this, [this, tab] {
        if (tab == currentTab()) {
            startLivePick();
        }
    });
    connect(tab, &BrowserTab::siteEditRequested, this, [this, tab] {
        if (tab == currentTab()) {
            startSiteEdit();
        }
    });
    connect(tab, &BrowserTab::captureRequested, this, [this, tab] {
        if (tab == currentTab() && !capture_->isActive()) {
            startCapture();
        }
    });
    connect(tab, &BrowserTab::dictAddRequested, this, [this, tab](const QString& sel) {
        if (tab == currentTab()) {
            addToDictionary(sel);
        }
    });
    // F04: xotiradagi joyga qaytish faqat aynan o'sha sahifa yuklanishiga tegishli; u to'xtatilsa
    // yoki xato bersa, vazifa tashlanadi — keyingi boshqa sahifa o'zi siljimaydi.
    connect(tab, &BrowserTab::loadAbandoned, this, [this, tab](const QUrl& u) {
        const auto it = pendingRestore_.constFind(tab);
        if (it != pendingRestore_.constEnd() && sameMemoryPage(u, it->url)) {
            pendingRestore_.remove(tab);
        }
    });
    connect(tab, &BrowserTab::loadSucceeded, this, [this, tab](const QUrl& u) {
        onMemoryLoad(tab, u);
        // Lug'at so'zlarini belgilash: kech chiqadigan matn uchun biroz kutib.
        QTimer::singleShot(350, tab, [tab] {
            if (tab->page() && !tab->isNewTab()) {
                dicthl::refresh(tab->page(), tab->url());
            }
        });
        if (tab == currentTab() && panel_->current() == QLatin1String("dictionary") && panel_->isVisible()) {
            refreshDictMatches();
        }
    });
    connect(tab, &QObject::destroyed, this, [this, tab] { pendingRestore_.remove(tab); });
    connect(tab, &BrowserTab::permissionChanged, this, [this, tab] {
        if (tab == currentTab()) {
            onPermission();
        }
    });
    connect(tab, &BrowserTab::closeRequested, this, [this, tab] { closeTab(tabs_.indexOf(tab)); });
    connect(tab, &BrowserTab::tabSwitchRequested, this, &BrowserWindow::setCurrent);
    connect(tab, &BrowserTab::ntpResumeDismissed, this, [] { SessionKeeper::instance().clearPending(); });
    connect(tab, &BrowserTab::ntpResumeRequested, this, [this] { SessionKeeper::instance().resumeInto(this); });
    connect(tab, &BrowserTab::newWindowRequested, this, [this, tab](QWebEngineNewWindowRequest& req) {
        using D = QWebEngineNewWindowRequest::DestinationType;
        const bool background = req.destination() == D::InNewBackgroundTab;
        const bool user = req.isUserInitiated();
        if (!user && (req.destination() == D::InNewWindow || req.destination() == D::InNewDialog)) {
            // Foydalanuvchi bosmagan qalqib chiquvchi oyna — to'siladi.
            const QUrl u = req.requestedUrl();
            const QString host = tab->url().host();
            toast_->show(tr("%1 qalqib chiquvchi oyna ochmoqchi edi — to'sildi.").arg(host.isEmpty() ? tr("Sayt") : host),
                         u.isValid() && !u.isEmpty() ? tr("Baribir ochish") : QString(),
                         [this, u] { addTab(u, true); }, 7000);
            return;
        }
        BrowserTab* nt = addTab({}, !background, true);
        // Yangi varaq joriy varaqdan keyin turishi kerak.
        const int from = tabs_.indexOf(nt);
        const int want = std::min(int(tabs_.indexOf(tab)) + 1, int(tabs_.size()) - 1);
        if (from != want) {
            moveTab(from, want);
        }
        req.openIn(nt->ensurePage());
    });
    connect(tab, &BrowserTab::fullScreenRequested, this, [this, tab](QWebEngineFullScreenRequest req) {
        if (tab != currentTab()) {
            req.reject();
            return;
        }
        req.accept();
        webFullScreen_ = req.toggleOn();
        if (webFullScreen_) {
            // F11 allaqachon yoqilgan bo'lsa, video chiqqanda ham F11 holati qoladi.
            webOwnsFullScreen_ = !isFullScreen();
            if (webOwnsFullScreen_) {
                enterFullScreen();
            }
            showToast(tr("To'liq ekran. Chiqish uchun Esc tugmasini bosing."));
        } else if (webOwnsFullScreen_) {
            webOwnsFullScreen_ = false;
            leaveFullScreen();
        }
    });
}

// ------------------------------------------------------------------ tejamkorlik

SleepCandidate BrowserWindow::sleepCandidate(const BrowserTab* t, qint64 nowMs) const
{
    SleepCandidate c;
    c.current = t == currentTab();
    c.dormant = t->isDormant();
    c.newTab = t->isNewTab();
    c.loading = t->isLoading();
    c.audible = t->isAudible();
    c.capturing = t->isCapturing();
    c.downloading = downloads_ && downloads_->hasActiveFor(t->page());
    c.idleMs = t->lastActiveMs() > 0 ? nowMs - t->lastActiveMs() : 0;
    return c;
}

void BrowserWindow::sleepTab(BrowserTab* t, bool manual, qint64 nowMs, std::function<void(SleepVerdict)> done)
{
    if (!t || !tabs_.contains(t)) {
        return;
    }
    const qint64 threshold = qint64(Settings::instance().tabSleepMinutes()) * 60 * 1000;
    const SleepVerdict v = sleepVerdict(sleepCandidate(t, nowMs), threshold, manual);
    if (v != SleepVerdict::Mumkin) {
        if (done) {
            done(v);
        }
        return;
    }
    // Oxirgi tekshiruv — formada yozilgan matn (asinxron). Javob kelguncha holat
    // o'zgargan bo'lishi mumkin, shuning uchun qoidalar qayta tekshiriladi.
    QPointer<BrowserWindow> self(this);
    QPointer<BrowserTab> tab(t);
    t->hasUnsavedInput([self, tab, manual, nowMs, threshold, done](bool unsaved) {
        if (!self || !tab || !self->tabs_.contains(tab.data())) {
            return;
        }
        SleepCandidate c = self->sleepCandidate(tab, nowMs);
        c.unsavedInput = unsaved;
        const SleepVerdict v2 = sleepVerdict(c, threshold, manual);
        if (v2 == SleepVerdict::Mumkin) {
            tab->goToSleep();
            self->refreshTabs();
        }
        if (done) {
            done(v2);
        }
    });
}

int BrowserWindow::sleepIdleTabs(qint64 nowMs, bool ignoreSetting)
{
    const Settings& st = Settings::instance();
    qint64 threshold = qint64(st.tabSleepMinutes()) * 60 * 1000;
    if (!ignoreSetting && !st.tabSleepEnabled()) {
        // Uxlatish o'chiq, lekin kompyuter xotirasi tugayapti: faqat 30 daqiqadan beri
        // ochilmagan fon varaqlari uxlatiladi (qoidalar o'sha: ovoz, yuklama, yozilgan matn — tegilmaydi).
        if (!st.lowMemorySleep() || ProcessStats::systemMemoryLoad() < kLowMemoryLoad) {
            return 0;
        }
        threshold = std::max<qint64>(threshold, 30LL * 60 * 1000);
    }
    int n = 0;
    for (BrowserTab* t : std::as_const(tabs_)) {
        if (t->lastActiveMs() == 0) {
            // Hali hech qachon ochilmagan (masalan, fonda ochilgan) — hisob shu daqiqadan boshlanadi.
            t->markActive(nowMs);
            continue;
        }
        if (sleepVerdict(sleepCandidate(t, nowMs), threshold, false) == SleepVerdict::Mumkin) {
            ++n;
            sleepTab(t, false, nowMs);
        }
    }
    return n;
}

int BrowserWindow::dormantCount() const
{
    int n = 0;
    for (const BrowserTab* t : tabs_) {
        n += t->isDormant() ? 1 : 0;
    }
    return n;
}

void BrowserWindow::setCurrent(int index)
{
    if (index < 0 || index >= tabs_.size()) {
        return;
    }
    if (webFullScreen_ && index != current_ && currentTab() && currentTab()->page()) {
        currentTab()->page()->triggerAction(QWebEnginePage::ExitFullScreen);
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (BrowserTab* prev = tabs_.value(current_); prev && prev != tabs_[index]) {
        prev->markActive(now);
        saveMemoryPlace(prev);
    }
    if (capture_ && capture_->isActive()) {
        capture_->cancel();
    }
    current_ = index;
    BrowserTab* t = tabs_[index];
    t->markActive(now);
    if (t->isDormant()) {
        t->wake();
    }
    stack_->setCurrentWidget(t);
    ++findSeq_;
    if (findBar_->isVisible()) {
        findBar_->hide();
    }
    status_->hide();
    if (siteEditor_) {
        // Moslash paneli faqat o'z varag'ida ko'rinadi; qaytilganda tahrir davom etadi.
        editBar_->setVisible(siteEditor_->tab() == t);
    }
    // Yangi varaq sahifasi ochiq panel, qidiruv va xabarlarni yopib qo'ymasin.
    layoutOverlays();
    loading_->setProgress(t->progress(), t->isLoading());
    if (panel_->current() == QLatin1String("dictionary") && panel_->isVisible()) {
        refreshDictMatches();
    }
    refreshTabs();
    refreshChrome();
    onPermission();
    sidebar_->ensureVisible(index);
    // Yangi qator geometriyasi keyingi aylanishda tayyor bo'ladi — faol varaq ro'yxatda to'liq ko'rinsin.
    QTimer::singleShot(0, this, [this, index] {
        if (index == current_) {
            sidebar_->ensureVisible(index);
        }
    });
    if (!toolbar_->addressEdit()->hasFocus()) {
        t->focusContent();
    }
    if (panel_->isVisible() && panel_->current() == QLatin1String("memory")) {
        panel_->memoryPage()->setCurrentUrl(t->isNewTab() ? QUrl() : t->url());
    }
}

void BrowserWindow::closeTab(int index)
{
    if (index < 0 || index >= tabs_.size()) {
        return;
    }
    BrowserTab* t = tabs_[index];
    const TabState st = t->state();
    if (!st.url.isEmpty() || !st.entries.isEmpty()) {
        closed_.append(st);
        closedAt_.append(index);
        if (closed_.size() > 25) {
            closed_.removeFirst();
            closedAt_.removeFirst();
        }
    }
    if (tabs_.size() == 1) {
        // Oxirgi varaq yopilsa — oyna yopilmaydi, yangi bo'sh varaq ochiladi.
        addTab({}, true, false);
    }
    const int idx = tabs_.indexOf(t);
    tabs_.removeAt(idx);
    stack_->removeWidget(t);
    t->hide();
    t->deleteLater();
    if (!maxfiy_) {
        SessionKeeper::instance().schedule();
    }
    if (current_ > idx || current_ >= tabs_.size()) {
        current_ = std::max(0, current_ - 1);
    } else if (current_ == idx) {
        current_ = std::min(idx, int(tabs_.size()) - 1);
    }
    setCurrent(current_);
}

int BrowserWindow::allowedIndex(const BrowserTab* t, int want) const
{
    int pinned = 0;
    for (const BrowserTab* x : tabs_) {
        if (x != t && x->isPinned()) {
            ++pinned;
        }
    }
    const int last = int(tabs_.size()) - 1;
    if (t && t->isPinned()) {
        return std::clamp(want, 0, std::min(pinned, last));
    }
    return std::clamp(want, std::min(pinned, last), last);
}

void BrowserWindow::moveTab(int from, int to)
{
    if (from < 0 || from >= tabs_.size() || to < 0 || to >= tabs_.size()) {
        return;
    }
    to = allowedIndex(tabs_[from], to);
    if (from == to) {
        return;
    }
    BrowserTab* cur = currentTab();
    tabs_.move(from, to);
    current_ = tabs_.indexOf(cur);
    refreshTabs();
    if (!maxfiy_) {
        SessionKeeper::instance().schedule();
    }
}

void BrowserWindow::reopenClosedTab()
{
    if (closed_.isEmpty()) {
        showToast(tr("Yaqinda yopilgan varaq yo'q"));
        return;
    }
    const TabState st = closed_.takeLast();
    const int edi = closedAt_.isEmpty() ? int(tabs_.size()) : closedAt_.takeLast();
    BrowserTab* t = addTab({}, false, false);
    t->restore(st, true);
    // Avvalgi o'rniga qaytadi (mahkamlanganlar boshida qolishi sharti bilan).
    moveTab(tabs_.indexOf(t), std::min(edi, int(tabs_.size()) - 1));
    setCurrent(tabs_.indexOf(t));
}

void BrowserWindow::restoreSession(const WindowState& st)
{
    if (st.tabs.isEmpty()) {
        return;
    }
    // Joriy oynada faqat bitta bo'sh yangi varaq bo'lsa — uning o'rniga tiklanadi.
    BrowserTab* blank = (tabs_.size() == 1 && tabs_[0]->isNewTab()) ? tabs_[0] : nullptr;
    QList<BrowserTab*> created;
    for (const TabState& ts : st.tabs) {
        BrowserTab* t = addTab({}, false, false);
        t->restore(ts, true);   // hammasi «uxlab» turadi
        created.append(t);
    }
    // Eski sessiyada mahkamlanganlar tarqalgan bo'lsa ham — ular boshga yig'iladi (tartib saqlanadi).
    std::stable_partition(tabs_.begin(), tabs_.end(), [](const BrowserTab* x) { return x->isPinned(); });
    refreshTabs();
    const int active = std::clamp(st.current, 0, int(created.size()) - 1);
    // Avval faol varaq uyg'otiladi (setCurrent ichida).
    setCurrent(tabs_.indexOf(created[active]));
    if (blank) {
        closeTab(tabs_.indexOf(blank));
    }
}

WindowState BrowserWindow::sessionState() const
{
    WindowState w;
    for (const BrowserTab* t : tabs_) {
        w.tabs.append(t->state());
    }
    w.current = std::max(0, current_);
    w.geometry = saveGeometry();
    return w;
}

void BrowserWindow::scheduleRefresh(bool chrome)
{
    refreshChromePending_ = refreshChromePending_ || chrome;
    if (refreshPending_) {
        return;
    }
    refreshPending_ = true;
    QMetaObject::invokeMethod(
        this,
        [this] {
            const bool chromeToo = refreshChromePending_;
            refreshPending_ = false;
            refreshChromePending_ = false;
            refreshTabs();
            if (chromeToo) {
                refreshChrome();
            }
        },
        Qt::QueuedConnection);
}

void BrowserWindow::refreshTabs()
{
    QList<TabRow> rows;
    rows.reserve(tabs_.size());
    for (const BrowserTab* t : std::as_const(tabs_)) {
        TabRow r;
        r.title = t->title();
        r.url = t->url().toDisplayString();
        r.icon = t->icon();
        r.loading = t->isLoading();
        r.audible = t->isAudible();
        r.muted = t->isMuted();
        r.pinned = t->isPinned();
        r.dormant = t->isDormant();
        r.group = t->group();
        rows.append(r);
    }
    sidebar_->tabs()->setRows(rows, current_);
}

void BrowserWindow::refreshChrome()
{
    BrowserTab* t = currentTab();
    if (!t) {
        return;
    }
    const QUrl u = t->url();
    const QString scheme = u.scheme().toLower();
    SiteState st = SiteState::Ichki;
    if (t->isNewTab() || u.isEmpty()) {
        st = SiteState::Ichki;
    } else if (t->hasError() && scheme == QLatin1String("https")) {
        st = SiteState::Ogohlantirish;
    } else if (scheme == QLatin1String("https")) {
        st = SiteState::Xavfsiz;
    } else if (scheme == QLatin1String("file")) {
        st = SiteState::Fayl;
    } else {
        st = SiteState::Oddiy;
    }
    toolbar_->setAddress(u, st);
    toolbar_->setNavState(t->nav()->canBack(), t->nav()->canForward(), t->isLoading());
    toolbar_->setStarEnabled(!u.isEmpty() && (scheme == QLatin1String("http") || scheme == QLatin1String("https")
                                              || scheme == QLatin1String("file")));
    // Xatcho'p bazadan faqat manzil o'zgarganda (yoki xatcho'plar o'zgarganda) so'raladi.
    if (u != bookmarkCheckedUrl_ || bookmarksDirty_) {
        bookmarkCheckedUrl_ = u;
        bookmarksDirty_ = false;
        bookmarkedCached_ = !u.isEmpty() && Storage::instance().bookmarkForUrl(u.toString()).has_value();
    }
    toolbar_->setBookmarked(bookmarkedCached_);
    toolbar_->setZoom(t->isNewTab() ? 1.0 : t->zoom());
    if (focus_->siteFor(u)) {
        toolbar_->setFocusState(focus_->isEnabled(u) ? FocusState::Yoqilgan : FocusState::Ochiq);
    } else {
        toolbar_->setFocusState(FocusState::QoidaYoq);
    }
    const QString base = maxfiy_ ? tr("Robin — maxfiy oyna") : QStringLiteral("Robin");
    setWindowTitle(t->isNewTab() ? base : QStringLiteral("%1 — %2").arg(t->title(), base));
}

// ------------------------------------------------------------------ menyular

void BrowserWindow::showTabMenu(int index, const QPoint& globalPos)
{
    BrowserTab* t = tabAt(index);
    if (!t) {
        return;
    }
    const Palette& pal = Theme::instance().palette();
    QMenu m(this);
    QAction* reload = m.addAction(Icons::get(Ic::Reload, pal.matn), tr("Qayta yuklash"));
    QAction* dup = m.addAction(Icons::get(Ic::Duplicate, pal.matn), tr("Nusxa ochish"));
    QAction* pin = m.addAction(Icons::get(Ic::Pin, pal.matn), t->isPinned() ? tr("Mahkamlashni bekor qilish") : tr("Mahkamlash"));
    QAction* mute = m.addAction(Icons::get(t->isMuted() ? Ic::Speaker : Ic::SpeakerMuted, pal.matn),
                                t->isMuted() ? tr("Ovozni yoqish") : tr("Ovozni o'chirish"));
    QAction* group = m.addAction(t->group().isEmpty() ? tr("Guruhga qo'shish…") : tr("Guruh: %1 — o'zgartirish…").arg(t->group()));
    QAction* ungroup = nullptr;
    if (!t->group().isEmpty()) {
        ungroup = m.addAction(tr("Guruhdan chiqarish"));
    }
    QAction* saveGroup = nullptr;
    if (!t->group().isEmpty() && !maxfiy_) {
        saveGroup = m.addAction(tr("«%1» guruhini xotirada saqlash").arg(t->group()));
    }
    QAction* sleep = m.addAction(tr("Varaqni uxlatish (xotirani bo'shatish)"));
    sleep->setEnabled(!t->isDormant() && t != currentTab() && !t->isNewTab());
    if (t == currentTab()) {
        sleep->setText(tr("Varaqni uxlatish — ochiq turgan varaqni bo'lmaydi"));
    } else if (t->isDormant()) {
        sleep->setText(tr("Varaq allaqachon uxlayapti"));
    }
    m.addSeparator();
    QAction* close = m.addAction(Icons::get(Ic::Close, pal.matn), tr("Yopish"));
    close->setShortcut(QKeySequence(QStringLiteral("Ctrl+W")));
    QAction* others = m.addAction(tr("Boshqa varaqlarni yopish"));
    others->setEnabled(tabs_.size() > 1);
    QAction* reopen = m.addAction(Icons::get(Ic::Reopen, pal.matn), tr("Yopilgan varaqni qayta ochish"));
    reopen->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+T")));
    reopen->setEnabled(!closed_.isEmpty());
    reload->setEnabled(!t->isNewTab());
    dup->setEnabled(!t->isNewTab());
    QAction* a = m.exec(globalPos);
    if (!a || !tabs_.contains(t)) {
        return;
    }
    index = tabs_.indexOf(t);
    if (a == reload) {
        t->reload();
    } else if (a == sleep) {
        QPointer<BrowserWindow> self(this);
        sleepTab(t, true, QDateTime::currentMSecsSinceEpoch(), [self](SleepVerdict v) {
            if (self) {
                self->showToast(QString::fromStdString(sleepVerdictText(v)));
            }
        });
    } else if (a == dup) {
        BrowserTab* n = addTab({}, false, false);
        n->restore(t->state(), false);
        moveTab(tabs_.indexOf(n), index + 1);
        setCurrent(index + 1);
    } else if (a == pin) {
        t->setPinned(!t->isPinned());
        // Mahkamlangan varaqlar ro'yxat boshida turadi.
        int firstUnpinned = 0;
        for (BrowserTab* x : std::as_const(tabs_)) {
            if (x != t && x->isPinned()) {
                ++firstUnpinned;
            }
        }
        moveTab(index, t->isPinned() ? firstUnpinned - (index < firstUnpinned ? 1 : 0) : firstUnpinned);
    } else if (a == mute) {
        t->setMuted(!t->isMuted());
    } else if (a == group) {
        bool ok = false;
        QStringList existing;
        for (BrowserTab* x : std::as_const(tabs_)) {
            if (!x->group().isEmpty() && !existing.contains(x->group())) {
                existing << x->group();
            }
        }
        const QString g = QInputDialog::getItem(this, tr("Varaqlar guruhi"), tr("Guruh nomi (masalan: Dizayn)"), existing,
                                                std::max(0, int(existing.indexOf(t->group()))), true, &ok);
        if (ok && !g.trimmed().isEmpty()) {
            t->setGroup(g.trimmed());
            // Guruh varaqlari yonma-yon turadi.
            int last = -1;
            for (int i = 0; i < tabs_.size(); ++i) {
                if (tabs_[i] != t && tabs_[i]->group() == t->group()) {
                    last = i;
                }
            }
            if (last >= 0) {
                const int from = tabs_.indexOf(t);
                moveTab(from, from < last ? last : last + 1);
            }
        }
    } else if (saveGroup && a == saveGroup) {
        const int n = saveGroupToMemory(t->group());
        if (n > 0) {
            const QString qoldi = lastGroupSkipped_ > 0
                ? tr(" %1 ta kirish yoki to'lov sahifasi saqlanmadi.").arg(lastGroupSkipped_) : QString();
            showToast(tr("«%1» guruhi saqlandi: %2 ta varaq. Uni «Xotira» panelidan qayta ochasiz.").arg(t->group()).arg(n) + qoldi);
        }
    } else if (a == ungroup) {
        t->setGroup(QString());
    } else if (a == close) {
        requestCloseTabs({t});
    } else if (a == others) {
        QList<BrowserTab*> boshqalar;
        for (BrowserTab* x : std::as_const(tabs_)) {
            if (x != t && !x->isPinned()) {
                boshqalar.append(x);
            }
        }
        requestCloseTabs(boshqalar);
    } else if (a == reopen) {
        reopenClosedTab();
    }
}

void BrowserWindow::showMoreMenu()
{
    const Palette& pal = Theme::instance().palette();
    BrowserTab* t = currentTab();
    QMenu m(this);
    m.addAction(Icons::get(Ic::Plus, pal.matn), tr("Yangi varaq"), QKeySequence(QStringLiteral("Ctrl+T")), this, [this] { addTab(); });
    m.addAction(tr("Yangi oyna"), QKeySequence(QStringLiteral("Ctrl+N")), this, [] {
        auto* w = new BrowserWindow(false);
        w->addTab();
        w->show();
    });
    m.addAction(Icons::get(Ic::Private, pal.maxfiy), tr("Yangi maxfiy oyna"), QKeySequence(QStringLiteral("Ctrl+Shift+N")), this, [] {
        auto* w = new BrowserWindow(true);
        w->addTab();
        w->show();
    });
    m.addAction(Icons::get(Ic::Star, pal.iliq), tr("Robin Kids"), this, [] { KidsWindow::enter(); });
    m.addSeparator();
    if (toolbar_->focusInMenu() && t) {
        QAction* f = m.addAction(Icons::get(Ic::Filter, pal.matn), tr("Robin Focus"), this, &BrowserWindow::toggleFocusMode);
        f->setCheckable(true);
        f->setChecked(focus_->siteFor(t->url()) && focus_->isEnabled(t->url()));
    }
    if (t) {
        m.addAction(tr("Robin Focus sozlamalari…"), this, [this, t] {
            showFocusPopup(toolbar_->moreButton());
        });
    }
    m.addAction(Icons::get(Ic::Search, pal.matn), tr("Buyruqlar paneli"), QKeySequence(QStringLiteral("Ctrl+K")), this, [this] { palette_->open(); });
    QAction* findA = m.addAction(tr("Sahifadan qidirish"), QKeySequence(QStringLiteral("Ctrl+F")), this, [this] {
        findBar_->open();
        layoutOverlays();
    });
    findA->setEnabled(t && !t->isNewTab() && t->page());
    m.addAction(Icons::get(Ic::Palette, pal.matn), tr("Dizaynni tanlash…"), this, [this] { DesignPicker::open(this); });

    // Masshtab qatori
    auto* zoomW = new QWidget(&m);
    auto* zl = new QHBoxLayout(zoomW);
    zl->setContentsMargins(28, 2, 8, 2);
    auto* zlab = new QLabel(tr("Masshtab"), zoomW);
    auto mk = [zoomW](const QString& text, const QString& tip) {
        auto* b = new QToolButton(zoomW);
        b->setText(text);
        b->setToolTip(tip);
        b->setAccessibleName(tip);
        b->setFixedSize(32, 28);
        return b;
    };
    auto* minus = mk(QStringLiteral("−"), tr("Kichiklashtirish (Ctrl+−)"));
    auto* val = mk(QStringLiteral("%1%").arg(qRound((t ? t->zoom() : 1.0) * 100)), tr("100% ga qaytarish (Ctrl+0)"));
    val->setFixedWidth(56);
    auto* plus = mk(QStringLiteral("+"), tr("Kattalashtirish (Ctrl++)"));
    auto* fs = mk(QString(), tr("To'liq ekran (F11)"));
    fs->setIcon(Icons::get(Ic::Fullscreen, pal.matn));
    zl->addWidget(zlab, 1);
    zl->addWidget(minus);
    zl->addWidget(val);
    zl->addWidget(plus);
    zl->addSpacing(6);
    zl->addWidget(fs);
    auto refreshVal = [this, val] {
        if (auto* c = currentTab()) {
            val->setText(QStringLiteral("%1%").arg(qRound(c->zoom() * 100)));
        }
    };
    connect(minus, &QToolButton::clicked, this, [this, refreshVal] {
        zoomBy(-1);
        refreshVal();
    });
    connect(plus, &QToolButton::clicked, this, [this, refreshVal] {
        zoomBy(1);
        refreshVal();
    });
    connect(val, &QToolButton::clicked, this, [this, refreshVal] {
        zoomBy(0);
        refreshVal();
    });
    connect(fs, &QToolButton::clicked, &m, [this, &m] {
        m.close();
        toggleFullScreen();
    });
    auto* wa = new QWidgetAction(&m);
    wa->setDefaultWidget(zoomW);
    m.addAction(wa);
    m.addSeparator();
    m.addAction(Icons::get(Ic::History, pal.matn), tr("Tarix"), QKeySequence(QStringLiteral("Ctrl+H")), this,
                [this] { openPanel(QStringLiteral("history")); });
    m.addAction(Icons::get(Ic::Memory, pal.matn), tr("Xotira"), QKeySequence(QStringLiteral("Ctrl+Shift+M")), this,
                [this] { openPanel(QStringLiteral("memory")); });
    m.addAction(Icons::get(Ic::Dictionary, pal.matn), tr("Lug'at"), QKeySequence(QStringLiteral("Ctrl+Shift+U")), this,
                [this] { openPanel(QStringLiteral("dictionary")); });
    if (!maxfiy_) {
        QAction* live = m.addAction(Icons::get(Ic::Plus, pal.matn), tr("Bosh sahifaga qo'shish…"), this, [this] { startLivePick(); });
        BrowserTab* ct = currentTab();
        live->setEnabled(ct && !ct->isNewTab());
        QAction* edit = m.addAction(Icons::get(Ic::Edit, pal.matn), tr("Saytni moslash…"), this, [this] { startSiteEdit(); });
        edit->setEnabled(ct && !ct->isNewTab());
    }
    m.addAction(Icons::get(Ic::Bookmark, pal.matn), tr("Xatcho'plar"), QKeySequence(QStringLiteral("Ctrl+Shift+O")), this,
                [this] { openPanel(QStringLiteral("bookmarks")); });
    m.addAction(Icons::get(Ic::Download, pal.matn), tr("Yuklamalar"), QKeySequence(QStringLiteral("Ctrl+J")), this,
                [this] { openPanel(QStringLiteral("downloads")); });
    QAction* reopen = m.addAction(Icons::get(Ic::Reopen, pal.matn), tr("Yopilgan varaqni qayta ochish"),
                                  QKeySequence(QStringLiteral("Ctrl+Shift+T")), this, &BrowserWindow::reopenClosedTab);
    reopen->setEnabled(!closed_.isEmpty());
    m.addSeparator();
    m.addAction(Icons::get(Ic::Settings, pal.matn), tr("Sozlamalar"), this, [this] { openPanel(QStringLiteral("settings")); });
    m.addAction(Icons::get(Ic::Info, pal.matn), tr("Robin haqida"), this, [this] {
        QMessageBox::about(this, tr("Robin haqida"),
                           tr("<b>Robin</b> — A bosqichi (ishlab chiqish versiyasi)<br>Qt %1 · Chromium dvigateli<br><br>"
                              "Telemetriya yo'q. Ma'lumotlaringiz faqat shu kompyuterda saqlanadi.")
                               .arg(QString::fromLatin1(qVersion())));
    });
    m.addSeparator();
    m.addAction(tr("Robin'dan chiqish"), QKeySequence(QStringLiteral("Ctrl+Shift+Q")), this,
                [] { SessionKeeper::instance().quitAll(); });
    QToolButton* b = toolbar_->moreButton();
    m.exec(b->mapToGlobal(QPoint(b->width() - m.sizeHint().width(), b->height() + 4)));
}

void BrowserWindow::showSiteInfo()
{
    BrowserTab* t = currentTab();
    if (!t) {
        return;
    }
    const QUrl u = t->url();
    QMenu m(this);
    m.setMinimumWidth(320);
    auto addText = [&m](const QString& text, bool bold = false) {
        auto* l = new QLabel(text, &m);
        l->setWordWrap(true);
        l->setContentsMargins(14, 6, 14, 6);
        l->setMaximumWidth(360);
        if (bold) {
            l->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 15px;"));
        }
        auto* wa = new QWidgetAction(&m);
        wa->setDefaultWidget(l);
        m.addAction(wa);
    };
    if (u.isEmpty()) {
        addText(maxfiy_ ? tr("Maxfiy oynadagi yangi varaq") : tr("Robin yangi varaq sahifasi"), true);
    } else {
        // Haqiqiy domen ko'rsatiladi (punycode bo'lsa ham asl ko'rinishda).
        addText(u.host(QUrl::FullyEncoded).isEmpty() ? u.toDisplayString() : u.host(QUrl::FullyEncoded), true);
        const QString scheme = u.scheme().toLower();
        if (scheme == QLatin1String("https")) {
            addText(tr("Ulanish shifrlangan (HTTPS). Bu faqat ma'lumot yo'lda o'qilmasligini bildiradi — "
                       "sayt ishonchli ekanini kafolatlamaydi."));
        } else if (scheme == QLatin1String("http")) {
            addText(tr("Ulanish shifrlanmagan. Bu saytga parol yoki karta ma'lumotlarini kiritmang."));
        } else if (scheme == QLatin1String("file")) {
            addText(tr("Bu fayl kompyuteringizda joylashgan."));
        }
        if (t->zoom() != 1.0) {
            addText(tr("Masshtab: %1%").arg(qRound(t->zoom() * 100)));
        }
        m.addSeparator();
        m.addAction(tr("Manzilni nusxalash"), this, [u] { QGuiApplication::clipboard()->setText(u.toString()); });
    }
    QToolButton* b = toolbar_->siteButton();
    m.exec(b->mapToGlobal(QPoint(0, b->height() + 8)));
}

void BrowserWindow::fillHistoryMenu(QMenu* menu, bool forward)
{
    menu->clear();
    BrowserTab* t = currentTab();
    if (!t) {
        return;
    }
    const QVector<NavEntry> es = forward ? t->nav()->forwardEntries(12) : t->nav()->backEntries(12);
    for (const NavEntry& e : es) {
        const QUrl u(e.url);
        const QString title = e.title.isEmpty() ? u.toDisplayString() : e.title;
        // Bir xil sarlavhali yozuvlar ID bo'yicha farqlanadi (har biri o'z joyiga olib boradi).
        QAction* a = menu->addAction(QStringLiteral("%1  —  %2").arg(title, u.host().isEmpty() ? u.scheme() : u.host()));
        a->setToolTip(e.url);
        const quint64 id = e.id;
        connect(a, &QAction::triggered, this, [this, id] {
            if (auto* c = currentTab()) {
                c->goToEntry(id);
            }
        });
    }
    if (es.isEmpty()) {
        menu->addAction(tr("Bo'sh"))->setEnabled(false);
    }
}

// ------------------------------------------------------------------ boshqalar

QList<Suggestion> BrowserWindow::tabSuggestions() const
{
    QList<Suggestion> out;
    for (int i = 0; i < tabs_.size(); ++i) {
        if (i == current_ || tabs_[i]->url().isEmpty()) {
            continue;
        }
        Suggestion s;
        s.kind = Suggestion::Kind::Varaq;
        s.title = tabs_[i]->title();
        s.url = tabs_[i]->url().toString();
        s.tabIndex = i;
        out.append(s);
    }
    return out;
}

void BrowserWindow::onSuggestion(const Suggestion& s)
{
    if (s.kind == Suggestion::Kind::Varaq) {
        // Takliflar ro'yxati chizilgandan beri varaqlar surilgan bo'lishi mumkin — manzil bo'yicha tekshiriladi.
        int idx = s.tabIndex;
        if (idx < 0 || idx >= tabs_.size() || tabs_[idx]->url().toString() != s.url) {
            idx = -1;
            for (int i = 0; i < tabs_.size(); ++i) {
                if (tabs_[i]->url().toString() == s.url) {
                    idx = i;
                    break;
                }
            }
        }
        if (idx >= 0) {
            setCurrent(idx);
            return;
        }
    }
    BrowserTab* t = currentTab();
    if (!t) {
        t = addTab();
    }
    t->load(QUrl(s.url));
    t->focusContent();
}

QList<PaletteItem> BrowserWindow::paletteItems()
{
    QList<PaletteItem> items;
    const Palette& pal = Theme::instance().palette();
    for (int i = 0; i < tabs_.size(); ++i) {
        BrowserTab* t = tabs_[i];
        PaletteItem it;
        it.kind = PaletteItem::Kind::Varaq;
        it.title = t->title();
        it.subtitle = t->url().toDisplayString();
        it.icon = t->icon().isNull() ? Icons::get(Ic::Globe, pal.yordamchiMatn) : t->icon();
        it.run = [this, t] {
            const int idx = tabs_.indexOf(t);
            if (idx >= 0) {
                setCurrent(idx);
            }
        };
        items.append(it);
    }
    const QIcon star = Icons::get(Ic::Star, pal.yordamchiMatn);
    for (const Bookmark& b : Storage::instance().bookmarks()) {
        PaletteItem it;
        it.kind = PaletteItem::Kind::Xatchop;
        it.title = b.title;
        it.subtitle = b.url;
        it.icon = star;
        const QUrl u(b.url);
        it.run = [this, u] {
            // Sayt allaqachon ochiq bo'lsa — o'sha varaqqa o'tiladi.
            for (int i = 0; i < tabs_.size(); ++i) {
                if (tabs_[i]->url().adjusted(QUrl::StripTrailingSlash) == u.adjusted(QUrl::StripTrailingSlash)) {
                    setCurrent(i);
                    return;
                }
            }
            BrowserTab* c = currentTab();
            if (c && c->isNewTab()) {
                c->load(u);
            } else {
                addTab(u, true);
            }
        };
        items.append(it);
    }
    auto action = [&](Ic ic, const QString& title, const QString& keys, std::function<void()> f) {
        PaletteItem it;
        it.kind = PaletteItem::Kind::Amal;
        it.title = title;
        it.subtitle = keys;
        it.icon = Icons::get(ic, pal.yordamchiMatn);
        it.run = std::move(f);
        items.append(it);
    };
    action(Ic::Plus, tr("Yangi varaq"), QStringLiteral("Ctrl+T"), [this] { addTab(); });
    action(Ic::Private, tr("Yangi maxfiy oyna"), QStringLiteral("Ctrl+Shift+N"), [] {
        auto* w = new BrowserWindow(true);
        w->addTab();
        w->show();
    });
    action(Ic::Star, tr("Robin Kids'ni ochish"), QString(), [] { KidsWindow::enter(); });
    action(Ic::Reopen, tr("Yopilgan varaqni qayta ochish"), QStringLiteral("Ctrl+Shift+T"), [this] { reopenClosedTab(); });
    action(Ic::Filter, tr("Robin Focus: yoqish yoki o'chirish"), QStringLiteral("Ctrl+Shift+F"), [this] { toggleFocusMode(); });
    action(Ic::History, tr("Tarix"), QStringLiteral("Ctrl+H"), [this] { openPanel(QStringLiteral("history")); });
    action(Ic::Memory, tr("Xotira (eslab qolingan sahifalardan qidirish)"), QStringLiteral("Ctrl+Shift+M"),
           [this] { openPanel(QStringLiteral("memory")); });
    if (!maxfiy_) {
        action(Ic::Memory, tr("Shu sahifani xotirada eslab qolish"), QString(), [this] { memoryAction(QStringLiteral("rememberPage")); });
        action(Ic::Plus, tr("Bosh sahifaga qo'shish (qiymatni kuzatish)"), QString(), [this] { startLivePick(); });
        action(Ic::Edit, tr("Saytni moslash (yashirish, rang, eslatma)"), QString(), [this] { startSiteEdit(); });
    }
    action(Ic::Dictionary, tr("Lug'at (shaxsiy so'zlar va izohlar)"), QStringLiteral("Ctrl+Shift+U"),
           [this] { openPanel(QStringLiteral("dictionary")); });
    if (!maxfiy_) {
        action(Ic::Dictionary, tr("Belgilangan so'zni lug'atga qo'shish"), QStringLiteral("Ctrl+Shift+Y"),
               [this] { addToDictionary(); });
    }
    action(Ic::Search, tr("Hududdan matn, rang va jadval olish"), QStringLiteral("Alt+C"), [this] { startCapture(); });
    action(Ic::Bookmark, tr("Xatcho'plar"), QStringLiteral("Ctrl+Shift+O"), [this] { openPanel(QStringLiteral("bookmarks")); });
    action(Ic::Download, tr("Yuklamalar"), QStringLiteral("Ctrl+J"), [this] { openPanel(QStringLiteral("downloads")); });
    action(Ic::Settings, tr("Sozlamalar"), QString(), [this] { openPanel(QStringLiteral("settings")); });
    action(Ic::Star, tr("Sahifani xatcho'pga qo'shish"), QStringLiteral("Ctrl+D"), [this] {
        if (auto* t = currentTab(); t && !t->url().isEmpty()) {
            BookmarkDialog::editForPage(t->title(), t->url(), this);
        }
    });
    action(Ic::Search, tr("Sahifadan qidirish"), QStringLiteral("Ctrl+F"), [this] {
        if (auto* t = currentTab(); t && !t->isNewTab()) {
            findBar_->open();
            layoutOverlays();
        }
    });
    action(Ic::Fullscreen, tr("To'liq ekran"), QStringLiteral("F11"), [this] { toggleFullScreen(); });
    action(Ic::SidebarCollapse, tr("Yon panelni yig'ish / ochish"), QStringLiteral("Ctrl+B"),
           [this] { sidebar_->setCollapsed(!sidebar_->isCollapsed()); });
    action(Ic::Palette, tr("Dizaynni tanlash"), QString(), [this] { DesignPicker::open(this); });
    // Rang rejimi faqat Robin Original'ga ta'sir qiladi; boshqa dizaynda buyruq nomi shuni aytadi.
    const QString izoh = Theme::instance().isOriginal() ? QString() : tr(" (Robin Original uchun)");
    action(Ic::Settings, tr("Mavzu: yorug'") + izoh, QString(), [] { Settings::instance().setTheme(QStringLiteral("light")); });
    action(Ic::Settings, tr("Mavzu: qorong'i") + izoh, QString(), [] { Settings::instance().setTheme(QStringLiteral("dark")); });
    action(Ic::Settings, tr("Mavzu: tizim bo'yicha") + izoh, QString(),
           [] { Settings::instance().setTheme(QStringLiteral("system")); });
    return items;
}

void BrowserWindow::openPanel(const QString& key)
{
    palette_->hide();
    panel_->showPage(key);
    sidebar_->setActivePanel(panel_->current());
    layoutOverlays();
}

FocusPopup* BrowserWindow::showFocusPopup(QWidget* anchor)
{
    BrowserTab* t = currentTab();
    if (!t) {
        return nullptr;
    }
    if (!anchor) {
        anchor = toolbar_->focusInMenu() ? toolbar_->moreButton() : toolbar_->focusButton();
    }
    auto* p = new FocusPopup(focus_, t->url(), this, t->page());
    connect(p, &FocusPopup::openSettingsRequested, this, [this] { openPanel(QStringLiteral("settings/focus")); });
    connect(p, &FocusPopup::siteEditRequested, this, [this] { startSiteEdit(); });
    p->popupUnder(anchor);
    return p;
}

void BrowserWindow::toggleFocusMode()
{
    BrowserTab* t = currentTab();
    if (!t) {
        return;
    }
    const QUrl u = t->url();
    if (!focus_->siteFor(u)) {
        showFocusPopup(nullptr);
        return;
    }
    const bool on = !focus_->isEnabled(u);
    focus_->setEnabled(u, on);   // changed() -> barcha sahifalarga qayta yuklamasdan qo'llanadi
    toast_->show(on ? tr("Robin Focus yoqildi: %1").arg(focus_->ruleDomain(u))
                    : tr("Robin Focus o'chirildi — sahifa asl holida"),
                 tr("Sozlash"), [this] { showFocusPopup(nullptr); });
}

void BrowserWindow::startCapture()
{
    if (capture_->isActive()) {
        capture_->cancel();
        return;
    }
    // Ochiq panel/palitra hududni yopib qo'ymasin.
    if (palette_->isVisible()) {
        palette_->close();
    }
    if (findBar_->isVisible()) {
        findBar_->hide();
    }
    const QString why = capture_->start(currentTab());
    if (!why.isEmpty()) {
        toast_->show(why);
        return;
    }
    layoutOverlays();
}

void BrowserWindow::addToDictionary(const QString& hint)
{
    BrowserTab* t = currentTab();
    if (!t || !t->page() || t->isNewTab()) {
        toast_->show(tr("So'z qo'shish uchun sahifani oching va so'zni belgilang."));
        return;
    }
    if (maxfiy_) {
        toast_->show(tr("Maxfiy oynada lug'atga so'z qo'shilmaydi — bu oynadan hech narsa saqlanmaydi."));
        return;
    }
    const QUrl url = t->url();
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        toast_->show(tr("Lug'atga faqat internet sahifalaridan so'z qo'shiladi."));
        return;
    }
    if (memtext::isSensitiveUrl(url)) {
        toast_->show(tr("Kirish, parol yoki to'lov sahifasidan lug'atga so'z olinmaydi."));
        return;
    }
    QPointer<BrowserTab> guard(t);
    t->page()->runJavaScript(dictscript::selection(), QWebEngineScript::ApplicationWorld, [this, guard, url, hint](const QVariant& v) {
        if (!guard || guard != currentTab() || guard->url() != url) {
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(v.toString().toUtf8()).object();
        if (o.value(QStringLiteral("why")).toString() == QLatin1String("password")) {
            toast_->show(tr("Kirish, parol yoki to'lov sahifasidan lug'atga so'z olinmaydi."));
            return;
        }
        if (o.value(QStringLiteral("why")).toString() == QLatin1String("field")) {
            toast_->show(tr("Kiritish maydonidagi matn lug'atga olinmaydi."));
            return;
        }
        QString text = o.value(QStringLiteral("ok")).toBool() ? o.value(QStringLiteral("text")).toString() : QString();
        QString context = o.value(QStringLiteral("context")).toString();
        if (text.trimmed().isEmpty()) {
            text = hint;
            context.clear();
        }
        if (text.trimmed().isEmpty()) {
            toast_->show(tr("Avval sahifada so'z yoki iborani belgilang, keyin qaytadan urinib ko'ring."));
            return;
        }
        const QString word = DictionaryStore::cleanWord(text);
        const QString problem = DictionaryStore::wordProblem(word);
        if (!problem.isEmpty()) {
            toast_->show(problem);
            return;
        }
        DictEntry e;
        if (const auto had = DictionaryStore::instance().find(word)) {
            e = *had;
            if (e.context.isEmpty()) {
                e.context = context;
            }
        } else {
            e.word = word;
            e.context = context;
            e.lang = o.value(QStringLiteral("lang")).toString();
            e.source = DictionaryStore::sourceOf(url);
        }
        auto* dlg = new DictDialog(e, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        const bool editing = e.id != 0;
        connect(dlg, &QDialog::accepted, this, [this, dlg, editing] {
            const QString w = dlg->entry().word;
            toast_->show(editing ? tr("«%1» yangilandi").arg(w) : tr("«%1» lug'atga qo'shildi").arg(w), tr("Lug'at"),
                         [this] { openPanel(QStringLiteral("dictionary")); });
        });
        dlg->open();
    });
}

void BrowserWindow::scheduleDictHighlight()
{
    if (dictHlPending_) {
        return;
    }
    dictHlPending_ = true;
    QTimer::singleShot(150, this, [this] {
        dictHlPending_ = false;
        for (BrowserTab* t : std::as_const(tabs_)) {
            if (t->page() && !t->isNewTab() && !t->isLoading()) {
                dicthl::refresh(t->page(), t->url());
            }
        }
    });
}

void BrowserWindow::refreshDictMatches()
{
    DictionaryPage* dp = panel_->dictionaryPage();
    BrowserTab* t = currentTab();
    const int seq = ++dictScanSeq_;
    if (!t || !t->page() || t->isNewTab()) {
        dp->setPageMatches({}, false);
        return;
    }
    const QUrl url = t->url();
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https") && scheme != QLatin1String("file")) {
        dp->setPageMatches({}, false, tr("Bu sahifa lug'at bo'yicha tekshirilmaydi."));
        return;
    }
    if (memtext::isSensitiveUrl(url)) {
        dp->setPageMatches({}, false, tr("Kirish yoki to'lov sahifasi — lug'at bo'yicha tekshirilmaydi."));
        return;
    }
    if (DictionaryStore::instance().count() == 0) {
        dp->setPageMatches({}, false, tr("Lug'atingiz hali bo'sh — so'z qo'shganingizdan keyin bu yerda sahifada "
                                         "uchraganlari ko'rinadi."));
        return;
    }
    QPointer<BrowserTab> guard(t);
    t->page()->runJavaScript(dictscript::pageText(), QWebEngineScript::ApplicationWorld,
                             [this, guard, seq](const QVariant& v) {
                                 if (!guard || seq != dictScanSeq_) {
                                     return;
                                 }
                                 const QString text = v.toString();
                                 const QList<DictMatch> m = DictionaryStore::instance().matchText(text, 60);
                                 panel_->dictionaryPage()->setPageMatches(m, true, QString(),
                                                                          dictscript::isTruncated(text));
                             });
}

void BrowserWindow::showToast(const QString& text)
{
    toast_->show(text);
}

void BrowserWindow::showLiveAlert(qint64 id, const QString& title, const QString& text)
{
    toast_->show(QStringLiteral("%1: %2").arg(title, text), tr("Ochish"), [this, id] {
        if (const auto it = LiveStore::instance().item(id)) {
            addTab(QUrl(it->url));
        }
    }, 10000);
}

LivePicker* BrowserWindow::livePicker() const
{
    return livePicker_.data();
}

void BrowserWindow::startLivePick()
{
    BrowserTab* t = currentTab();
    if (!t || t->isNewTab()) {
        showToast(tr("Avval kuzatmoqchi bo'lgan sahifani oching."));
        return;
    }
    const QString why = LivePicker::refusal(t->url(), maxfiy_);
    if (!why.isEmpty()) {
        showToast(why);
        return;
    }
    if (livePicker_) {
        livePicker_->cancel();
    }
    auto* picker = new LivePicker(t, this);
    livePicker_ = picker;
    connect(picker, &LivePicker::refused, this, [this](const QString& w) { toast_->show(w, {}, {}, 6000); });
    connect(picker, &LivePicker::picked, this, [this](const LivePick& pick) {
        auto* dlg = new LiveDialog(pick, this);
        connect(dlg, &LiveDialog::saved, this, [this](qint64) {
            toast_->show(tr("Bosh sahifaga qo'shildi. Yangi varaqda ko'rasiz."), tr("Ko'rsatish"), [this] { addTab(); });
        });
        dlg->open();
    });
    const QString hint = tr("Kuzatmoqchi bo'lgan son, matn yoki jadval ustiga bosing. Bekor qilish — Esc.");
    connect(picker, &LivePicker::finished, this, [this, picker, hint] {
        if (livePicker_ == picker) {
            livePicker_ = nullptr;
        }
        if (toast_->text() == hint) {
            toast_->hide();   // yo'riqnoma endi kerak emas
        }
        picker->deleteLater();
    });
    picker->start();
    toast_->show(hint, {}, {}, 8000);
}

SiteEditor* BrowserWindow::siteEditor() const
{
    return siteEditor_.data();
}

void BrowserWindow::startSiteEdit()
{
    BrowserTab* t = currentTab();
    if (!t || t->isNewTab()) {
        showToast(tr("Avval moslamoqchi bo'lgan saytni oching."));
        return;
    }
    const QString why = SiteEditor::refusal(t->url(), maxfiy_);
    if (!why.isEmpty()) {
        showToast(why);
        return;
    }
    if (siteEditor_) {
        if (siteEditor_->tab() == t) {
            editBar_->show();
            layoutOverlays();
            editBar_->setFocus();
            return;   // allaqachon shu varaqda ochiq
        }
        finishSiteEdit();
        if (siteEditor_) {
            return;   // foydalanuvchi oldingi tahrirni yopishdan voz kechdi
        }
    }
    if (livePicker_) {
        livePicker_->cancel();
    }
    auto* ed = new SiteEditor(t, this);
    siteEditor_ = ed;
    connect(ed, &SiteEditor::closeRequested, this, &BrowserWindow::finishSiteEdit);
    connect(ed, &SiteEditor::finished, this, [this, ed] {
        if (siteEditor_ == ed) {
            siteEditor_ = nullptr;
            editBar_->attach(nullptr);
        }
        ed->deleteLater();
    });
    // Rad etilsa (start ichida) finished darhol keladi — xabarni toast orqali ko'rsatamiz.
    connect(ed, &SiteEditor::message, this, [this, ed](const QString& text, bool) {
        if (siteEditor_ != ed) {
            showToast(text);
        }
    });
    editBar_->attach(ed);
    ed->start();
    if (siteEditor_ == ed) {
        layoutOverlays();
        t->focusContent();
    }
}

void BrowserWindow::finishSiteEdit()
{
    SiteEditor* ed = siteEditor_;
    if (!ed) {
        return;
    }
    if (ed->dirty()) {
        QMessageBox mb(QMessageBox::Question, tr("Saytni moslash"),
                       tr("%1 uchun saqlanmagan o'zgarishlar bor. Saqlaysizmi?").arg(ed->domain()),
                       QMessageBox::NoButton, this);
        QPushButton* save = mb.addButton(tr("Saqlash"), QMessageBox::AcceptRole);
        save->setObjectName(QStringLiteral("Primary"));
        QPushButton* drop = mb.addButton(tr("Saqlamasdan yopish"), QMessageBox::DestructiveRole);
        QPushButton* back = mb.addButton(tr("Tahrirga qaytish"), QMessageBox::RejectRole);
        mb.setDefaultButton(save);
        mb.setEscapeButton(back);
        mb.exec();
        if (mb.clickedButton() == save) {
            ed->save();
        } else if (mb.clickedButton() != drop) {
            return;
        }
    }
    if (siteEditor_) {
        siteEditor_->close();
    }
}

void BrowserWindow::find(const QString& text, bool backward, bool caseSensitive)
{
    BrowserTab* t = currentTab();
    if (!t || !t->page()) {
        return;
    }
    QWebEnginePage::FindFlags flags;
    if (backward) {
        flags |= QWebEnginePage::FindBackward;
    }
    if (caseSensitive) {
        flags |= QWebEnginePage::FindCaseSensitively;
    }
    // Javob kelguncha varaq almashsa, qidiruv yopilsa yoki yangi so'rov yuborilsa — eski javob tashlanadi.
    const quint64 seq = ++findSeq_;
    QPointer<FindBar> fb = findBar_;
    QPointer<BrowserWindow> self(this);
    QPointer<BrowserTab> tab(t);
    t->page()->findText(text, flags, [fb, self, tab, seq, text](const QWebEngineFindTextResult& r) {
        if (!fb || !self || !tab || seq != self->findSeq_ || self->currentTab() != tab
            || !fb->isVisible() || fb->text() != text) {
            return;
        }
        fb->setResult(r.activeMatch(), r.numberOfMatches());
    });
}

void BrowserWindow::zoomBy(int step)
{
    BrowserTab* t = currentTab();
    if (!t || t->isNewTab()) {
        return;
    }
    static const double levels[] = {0.25, 0.33, 0.5, 0.67, 0.75, 0.8, 0.9, 1.0, 1.1, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0, 4.0, 5.0};
    const double z = t->zoom();
    double nz = Settings::instance().defaultZoom();
    if (step > 0) {
        nz = levels[std::size(levels) - 1];
        for (double l : levels) {
            if (l > z + 0.001) {
                nz = l;
                break;
            }
        }
    } else if (step < 0) {
        nz = levels[0];
        for (int i = int(std::size(levels)) - 1; i >= 0; --i) {
            if (levels[i] < z - 0.001) {
                nz = levels[i];
                break;
            }
        }
    }
    t->setZoom(nz);
    refreshChrome();
}

void BrowserWindow::toggleFullScreen()
{
    if (isFullScreen()) {
        if (webFullScreen_ && currentTab() && currentTab()->page()) {
            // Video ham to'liq ekranda bo'lsa — avval undan chiqariladi, keyin oyna qaytadi.
            webOwnsFullScreen_ = false;
            currentTab()->page()->triggerAction(QWebEnginePage::ExitFullScreen);
        }
        leaveFullScreen();
    } else {
        enterFullScreen();
        showToast(tr("To'liq ekran. Chiqish uchun F11 yoki Esc."));
    }
}

void BrowserWindow::enterFullScreen()
{
    if (!isFullScreen()) {
        preFullScreen_ = windowState() & ~(Qt::WindowFullScreen | Qt::WindowActive);
    }
    sidebar_->setVisible(false);
    toolbar_->setVisible(false);
    showFullScreen();
}

void BrowserWindow::leaveFullScreen()
{
    sidebar_->setVisible(true);
    toolbar_->setVisible(true);
    // Bitta holat o'tishi: to'liq ekran olib tashlanadi, oldingi kattalashtirish qaytadi
    // (Windows'da showMaximized() to'liq ekrandan to'g'ridan-to'g'ri chaqirilsa ba'zan kechikadi).
    const Qt::WindowStates keep = windowState() & Qt::WindowMinimized;
    setWindowState(keep | (preFullScreen_ & Qt::WindowMaximized));
    show();
    preFullScreen_ = Qt::WindowNoState;
}

void BrowserWindow::onPermission()
{
    BrowserTab* t = currentTab();
    const PermissionRequest* r = t ? t->pendingPermission() : nullptr;
    if (!r) {
        permission_->hide();
        return;
    }
    permission_->ask(r->origin.host().isEmpty() ? r->origin.toString() : r->origin.host(), r->what,
                     t->pendingPermissionCount() - 1);
    layoutOverlays();
}

void BrowserWindow::layoutOverlays()
{
    const int w = content_->width();
    const int h = content_->height();
    loading_->setGeometry(0, 0, w, 3);
    loading_->raise();
    if (findBar_->isVisible()) {
        findBar_->adjustSize();
        const int fw = std::min(520, w - 24);
        findBar_->setGeometry(w - fw - 12, 10, fw, findBar_->sizeHint().height());
        findBar_->raise();
    }
    if (permission_->isVisible()) {
        const int pw = std::min(720, w - 24);
        permission_->setGeometry((w - pw) / 2, 10, pw, permission_->sizeHint().height());
        permission_->raise();
    }
    if (panel_->isVisible()) {
        panel_->reposition();
        panel_->raise();
    }
    if (palette_->isVisible()) {
        palette_->reposition();
        palette_->raise();
    }
    if (capture_) {
        capture_->layout();
        if (CaptureOverlay* ov = capture_->overlay()) {
            ov->raise();
        }
    }
    if (toast_->isVisible()) {
        toast_->reposition();
        toast_->raise();
    }
    // Yon panel ochiq bo'lsa, yangi varaqdagi guruh qolgan bo'sh joyda turadi (panel uni yopmasin).
    if (auto* t = currentTab(); t && t->newTabPage()) {
        t->newTabPage()->setReservedRight(panel_->isVisible() ? w - panel_->geometry().left() : 0);
    }
    Q_UNUSED(h);
}

// ------------------------------------------------------------------ oyna hodisalari

bool BrowserWindow::eventFilter(QObject* obj, QEvent* e)
{
    if (obj == content_ && e->type() == QEvent::Resize) {
        layoutOverlays();
    }
    if (compact_ && obj == root_ && !isMaximized() && !isFullScreen()) {
        // Ixcham rejim: oyna chetidan o'lchamni o'zgartirish.
        if (e->type() == QEvent::MouseMove || e->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(e);
            const QPoint p = me->position().toPoint();
            Qt::Edges edges;
            if (p.x() <= kResizeMargin) {
                edges |= Qt::LeftEdge;
            }
            if (p.x() >= root_->width() - kResizeMargin) {
                edges |= Qt::RightEdge;
            }
            if (p.y() <= kResizeMargin) {
                edges |= Qt::TopEdge;
            }
            if (p.y() >= root_->height() - kResizeMargin) {
                edges |= Qt::BottomEdge;
            }
            if (e->type() == QEvent::MouseMove) {
                Qt::CursorShape c = Qt::ArrowCursor;
                if ((edges & Qt::LeftEdge && edges & Qt::TopEdge) || (edges & Qt::RightEdge && edges & Qt::BottomEdge)) {
                    c = Qt::SizeFDiagCursor;
                } else if ((edges & Qt::RightEdge && edges & Qt::TopEdge) || (edges & Qt::LeftEdge && edges & Qt::BottomEdge)) {
                    c = Qt::SizeBDiagCursor;
                } else if (edges & (Qt::LeftEdge | Qt::RightEdge)) {
                    c = Qt::SizeHorCursor;
                } else if (edges & (Qt::TopEdge | Qt::BottomEdge)) {
                    c = Qt::SizeVerCursor;
                }
                root_->setCursor(c);
            } else if (edges && me->button() == Qt::LeftButton && windowHandle()) {
                windowHandle()->startSystemResize(edges);
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(obj, e);
}

void BrowserWindow::changeEvent(QEvent* e)
{
    if (e->type() == QEvent::WindowStateChange) {
        toolbar_->updateMaximizeIcon(isMaximized());
        if (compact_) {
            root_->layout()->setContentsMargins(isMaximized() ? QMargins() : QMargins(1, 1, 1, 1));
        }
    }
    QMainWindow::changeEvent(e);
}

void BrowserWindow::showEvent(QShowEvent* e)
{
    QMainWindow::showEvent(e);
    applyDarkCaption();
    // Birinchi chizishdan keyin — ishga tushish vaqti (Sozlamalarda ko'rsatiladi).
    QTimer::singleShot(0, this, [] { ProcessStats::markFirstWindowShown(); });
}

void BrowserWindow::applyDarkCaption()
{
#ifdef Q_OS_WIN
    // Windows 10 1809+/11: tizim sarlavhasini qorong'i rangda chizish.
    const BOOL dark = (Theme::instance().isDark() || maxfiy_) ? TRUE : FALSE;
    const HWND hwnd = reinterpret_cast<HWND>(winId());
    constexpr DWORD kDarkMode = 20;          // DWMWA_USE_IMMERSIVE_DARK_MODE
    constexpr DWORD kDarkModeOld = 19;       // eski Windows 10 qurilmalari
    if (FAILED(DwmSetWindowAttribute(hwnd, kDarkMode, &dark, sizeof(dark)))) {
        DwmSetWindowAttribute(hwnd, kDarkModeOld, &dark, sizeof(dark));
    }
#endif
}

void BrowserWindow::saveSessionIfLast()
{
    SessionKeeper& k = SessionKeeper::instance();
    if (maxfiy_ || k.quitting() || !Settings::instance().saveSession()) {
        // Butun ilova yopilayotganda hamma oynalar birga, oldinroq saqlangan.
        return;
    }
    for (BrowserWindow* w : allWindows()) {
        if (w != this && !w->isPrivate() && !w->closing_) {
            // Boshqa oddiy oynalar qoladi: ular (bu oynasiz) birozdan keyin saqlanadi.
            k.schedule();
            return;
        }
    }
    // Oxirgi oddiy oyna: aynan uning holati saqlanadi.
    const WindowState st = sessionState();
    if (SessionStore::realTabCount({st}) == 0 && k.hasPending()) {
        return;   // faqat bo'sh varaqlar — «Davom etish»ni kutayotgan eski seans o'chirilmaydi
    }
    if (!SessionStore::save({st})) {
        qWarning("Robin: sessiyani saqlab bo'lmadi: %s", qPrintable(SessionStore::path()));
    }
}

void BrowserWindow::closeEvent(QCloseEvent* e)
{
    if (closing_) {
        QMainWindow::closeEvent(e);
        return;
    }
    // 1) Yozilgan, hali yuborilmagan matn.
    const int unsaved = unsavedTabCount(tabs_);
    if (unsaved > 0) {
        if (isHidden()) {
            show();
        }
        if (!confirm(tr("Yozilgan matn yo'qoladi"),
                     tr("%1 ta varaqda yozilgan, hali yuborilmagan matn bor. Oyna yopilsa, u yo'qoladi.").arg(unsaved),
                     tr("Oynani yopish"))) {
            e->ignore();
            return;
        }
    }
    // 2) Tugamagan yuklamalar — shu turdagi (oddiy yoki maxfiy) oxirgi oyna yopilganda to'xtaydi.
    if (downloads_->activeCount() > 0) {
        bool lastOfKind = true;
        for (BrowserWindow* w : allWindows()) {
            if (w != this && w->isPrivate() == maxfiy_ && !w->closing_) {
                lastOfKind = false;
            }
        }
        if (lastOfKind) {
            const QString text = maxfiy_
                ? tr("%1 ta maxfiy yuklama hali tugamagan. Oxirgi maxfiy oyna yopilsa, ular to'xtaydi va "
                     "tugamagan fayllar o'chiriladi. Baribir yopilsinmi?").arg(downloads_->activeCount())
                : tr("%1 ta yuklama hali tugamagan. Oyna yopilsa, ular to'xtaydi. Baribir yopilsinmi?")
                      .arg(downloads_->activeCount());
            if (!confirm(tr("Yuklamalar davom etmoqda"), text, tr("Yopish"))) {
                e->ignore();
                return;
            }
        }
    }
    saveSessionIfLast();
    closing_ = true;
    QMainWindow::closeEvent(e);
}

// ------------------------------------------------------------------ Brauzer xotirasi

// Yuklangan manzil xotiradagi sahifaning o'zimi: http/https va oxirgi «/» farqi hisobga olinmaydi.
bool BrowserWindow::sameMemoryPage(const QUrl& loaded, const QString& target)
{
    const QUrl a = memtext::cleanUrl(loaded);
    const QUrl b(target);
    auto path = [](const QUrl& u) {
        QString p = u.path();
        while (p.endsWith(QLatin1Char('/'))) {
            p.chop(1);
        }
        return p;
    };
    return a.host().compare(b.host(), Qt::CaseInsensitive) == 0 && path(a) == path(b) && a.query() == b.query();
}

void BrowserWindow::onMemoryLoad(BrowserTab* t, const QUrl& url)
{
    if (!t) {
        return;
    }
    // F04: kutilgan sahifa emas, boshqasi yuklandi — eski vazifa unga tegishli emas.
    if (pendingRestore_.contains(t) && !sameMemoryPage(url, pendingRestore_.value(t).url)) {
        pendingRestore_.remove(t);
    }
    // 1) Xotiradan ochilgan sahifa: eslab qolingan joyga qaytamiz.
    if (pendingRestore_.contains(t)) {
        const MemoryTarget tg = pendingRestore_.take(t);
        QPointer<BrowserWindow> self(this);
        QPointer<BrowserTab> tab(t);
        memory_->restore(t, tg, [self, tab](bool found) {
            if (!self || !tab) {
                return;
            }
            if (!found) {
                self->showToast(tr("Matn o'zgargan: eski joy topilmadi, taxminiy joy ochildi."));
            }
            emit self->memoryRestored(tab, found);
        });
    } else if (!maxfiy_ && Settings::instance().memoryEnabled()) {
        // 2) Oddiy ochilish: bu sahifada oldin to'xtagan bo'lsangiz — taklif qilamiz.
        MemoryStore& ms = MemoryStore::instance();
        if (ms.isOpen() || ms.open()) {
            const QString clean = memtext::cleanUrl(url).toString();
            if (const auto pl = ms.place(clean); pl && (pl->loc > 0 || pl->fraction > 0.05) && t == currentTab()) {
                MemoryTarget tg;
                tg.url = clean;
                tg.anchor = pl->anchor;
                tg.loc = pl->loc;
                tg.fraction = pl->fraction;
                tg.kind = MemoryCapture::isPdfUrl(url) ? MemoryKind::Pdf : (pl->loc >= 0 ? MemoryKind::Video : MemoryKind::Sahifa);
                QPointer<BrowserTab> tab(t);
                toast_->show(tr("Oldin shu sahifada to'xtagan edingiz."), tr("Davom etish"), [this, tab, tg] {
                    if (tab) {
                        memory_->restore(tab, tg);
                    }
                }, 7000);
            }
        }
    }
    // 3) Ruxsat berilgan saytdagi sahifani biroz kutib eslab qolamiz (sahifa o'zini chizib olsin).
    if (MemoryCapture::allowed(url, maxfiy_, false)) {
        QPointer<BrowserTab> tab(t);
        QTimer::singleShot(memoryDelayMs_, this, [this, tab, url] {
            if (tab && tab->url() == url) {
                captureForMemory(tab, false, false);
            }
        });
    }
}

void BrowserWindow::captureForMemory(BrowserTab* t, bool force, bool announce)
{
    if (!t) {
        return;
    }
    QPointer<BrowserWindow> self(this);
    QPointer<BrowserTab> tab(t);
    memory_->capture(t, force, [self, tab, announce](int chunks, const QString& error) {
        if (!self) {
            return;
        }
        if (announce) {
            const QString ok = tr("Sahifa xotirada eslab qolindi (%1 ta parcha).").arg(chunks);
            self->showToast(chunks > 0 ? (error.isEmpty() ? ok : ok + QLatin1Char(' ') + error) : error);
        }
        if (tab) {
            emit self->memoryCaptured(tab, chunks, error);
        }
    });
}

void BrowserWindow::saveMemoryPlace(BrowserTab* t)
{
    if (maxfiy_ || !t || t->isNewTab() || t->isDormant() || !Settings::instance().memoryEnabled()) {
        return;
    }
    memory_->savePlace(t);
}

void BrowserWindow::memoryAction(const QString& action)
{
    BrowserTab* t = currentTab();
    if (maxfiy_) {
        showToast(tr("Maxfiy oynadagi sahifalar eslab qolinmaydi."));
        return;
    }
    if (!Settings::instance().memoryEnabled()) {
        showToast(tr("Avval Brauzer xotirasini yoqing: «Xotira» paneli yoki Sozlamalar."));
        return;
    }
    MemoryStore& ms = MemoryStore::instance();
    if (!ms.isOpen() && !ms.open()) {
        showToast(tr("Xotira bazasini ochib bo'lmadi: %1").arg(ms.lastError()));
        return;
    }
    const QUrl u = t && !t->isNewTab() ? t->url() : QUrl();
    const QString site = memtext::siteKey(u);
    if (action == QLatin1String("forgetSite")) {
        if (!site.isEmpty()) {
            if (ms.removeSite(site)) {
                showToast(tr("%1 xotiradan chiqarildi").arg(site));
            } else {
                showToast(tr("%1 xotiradan chiqarilmadi: %2").arg(site, ms.lastError()));
            }
        }
    } else if (action == QLatin1String("rememberSite")) {
        if (!u.isValid() || memtext::isSensitiveUrl(u)) {
            showToast(tr("Bu sahifani eslab qolib bo'lmaydi."));
            return;
        }
        ms.allowSite(site);
        captureForMemory(t, false, true);
    } else if (action == QLatin1String("rememberPage")) {
        if (!u.isValid()) {
            showToast(tr("Avval sahifani oching."));
            return;
        }
        captureForMemory(t, true, true);
    }
    if (panel_->isVisible() && panel_->current() == QLatin1String("memory")) {
        panel_->memoryPage()->setCurrentUrl(u);
    }
}

BrowserTab* BrowserWindow::openMemoryTarget(const MemoryTarget& target, bool newTab)
{
    QUrl u(target.url);
    if (!u.isValid()) {
        return nullptr;
    }
    BrowserTab* t = currentTab();
    // Ochiq turgan sahifaning o'zi bo'lsa — qayta yuklamasdan joyga qaytamiz.
    if (!newTab && t && !t->isNewTab() && memtext::cleanUrl(t->url()).toString() == target.url && !t->isLoading()) {
        QPointer<BrowserWindow> self(this);
        QPointer<BrowserTab> tab(t);
        memory_->restore(t, target, [self, tab](bool found) {
            if (!self || !tab) {
                return;
            }
            if (!found) {
                self->showToast(tr("Matn o'zgargan: eski joy topilmadi, taxminiy joy ochildi."));
            }
            emit self->memoryRestored(tab, found);
        });
        return t;
    }
    if (newTab || !t || !t->isNewTab()) {
        if (!newTab && t) {
            pendingRestore_.insert(t, target);
            t->load(u);
            return t;
        }
        t = addTab({}, true, true);
    }
    pendingRestore_.insert(t, target);
    t->load(u);
    return t;
}

void BrowserWindow::restoreMemoryGroup(const MemoryGroup& group)
{
    BrowserTab* first = nullptr;
    int opened = 0;
    for (const MemoryGroupTab& gt : group.tabs) {
        const QUrl u(gt.url);
        const QString sx = u.scheme().toLower();
        if (!u.isValid() || (sx != QLatin1String("http") && sx != QLatin1String("https") && sx != QLatin1String("file"))) {
            continue;   // F07: buzuq yoki xavfli manzil ochilmaydi, soni pastda aytiladi
        }
        ++opened;
        BrowserTab* t = addTab(u, false, false);
        t->setGroup(group.name);
        if (!first) {
            first = t;
        }
    }
    const int skipped = int(group.tabs.size()) - opened;
    if (first) {
        setCurrent(tabs_.indexOf(first));
        showToast(skipped > 0 ? tr("«%1» guruhi ochildi: %2 ta varaq, %3 tasi ochilmadi (manzili yaroqsiz).")
                                    .arg(group.name).arg(opened).arg(skipped)
                              : tr("«%1» guruhi ochildi: %2 ta varaq").arg(group.name).arg(opened));
    } else {
        showToast(tr("«%1» guruhida ochiladigan varaq yo'q: %2 ta manzil yaroqsiz.").arg(group.name).arg(skipped));
    }
}

int BrowserWindow::saveGroupToMemory(const QString& group)
{
    if (maxfiy_ || group.isEmpty()) {
        return 0;
    }
    if (!Settings::instance().memoryEnabled()) {
        showToast(tr("Avval Brauzer xotirasini yoqing: «Xotira» paneli yoki Sozlamalar."));
        return 0;
    }
    MemoryStore& ms = MemoryStore::instance();
    if (!ms.isOpen() && !ms.open()) {
        showToast(tr("Guruh saqlanmadi: xotira bazasini ochib bo'lmadi (%1).").arg(ms.lastError()));
        return 0;
    }
    QList<MemoryGroupTab> list;
    int skipped = 0;
    for (BrowserTab* t : std::as_const(tabs_)) {
        if (t->group() != group || t->isNewTab()) {
            continue;
        }
        const QUrl u = t->url();
        // Kirish/to'lov sahifalari va maxfiy parametrlar guruhga yozilmaydi.
        if (!u.isValid() || memtext::isSensitiveUrl(u)) {
            ++skipped;
            continue;
        }
        list.append({memtext::cleanUrl(u).toString(), t->title()});
    }
    lastGroupSkipped_ = skipped;
    if (list.isEmpty()) {
        showToast(skipped > 0 ? tr("Guruhda saqlanadigan sahifa yo'q: %1 tasi kirish yoki to'lov sahifasi.").arg(skipped)
                              : tr("Guruhda saqlanadigan sahifa yo'q."));
        return 0;
    }
    if (ms.saveGroup(group, list) <= 0) {
        showToast(tr("Guruh saqlanmadi: %1").arg(ms.lastError().isEmpty() ? tr("xotira bazasiga yozib bo'lmadi.") : ms.lastError()));
        return 0;
    }
    return int(list.size());
}

} // namespace robin
