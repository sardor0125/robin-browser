// BrowserWindow — Robin oynasi. Bu yerda faqat «yig'uvchi» mantiq:
// yon panel, asboblar qatori, varaqlar va qatlamlarni bir-biriga ulaydi.
// Har bir qism alohida faylda, shuning uchun o'zgartirish oson.
#pragma once

#include "BrowserTab.h"
#include "MemoryCapture.h"
#include "SessionStore.h"
#include "SleepPolicy.h"

#include <functional>

#include <QHash>
#include <QList>
#include <QMainWindow>
#include <QPointer>
#include <QUrl>

class QStackedLayout;
class QMenu;
class QTimer;

namespace robin {

class Sidebar;
class Toolbar;
class SidePanel;
class CommandPalette;
class FindBar;
class Toast;
class LoadingBar;
class PermissionBar;
class StatusBubble;
class FocusController;
class FocusPopup;
class DownloadManager;
class LivePicker;
class SiteEditor;
class SiteEditBar;
class CaptureController;
struct Suggestion;
struct PaletteItem;

class BrowserWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit BrowserWindow(bool maxfiy, QWidget* parent = nullptr);
    ~BrowserWindow() override;

    bool isPrivate() const { return maxfiy_; }
    static QList<BrowserWindow*> windows();

    // Varaqlar
    BrowserTab* addTab(const QUrl& url = {}, bool activate = true, bool afterCurrent = true);
    // Darhol yopadi (tekshiruvsiz). Foydalanuvchi yopganda requestCloseTabs() ishlatiladi.
    void closeTab(int index);
    // Foydalanuvchi yopmoqchi: varaqlarda yozilgan, yuborilmagan matn bo'lsa — bir marta so'raladi.
    // Bekor qilinsa hech biri yopilmaydi. Qaytadi: varaqlar yopildimi.
    bool requestCloseTabs(const QList<BrowserTab*>& tabs);
    int indexOfTab(const BrowserTab* t) const { return tabs_.indexOf(const_cast<BrowserTab*>(t)); }
    bool isClosing() const { return closing_; }
    // Yozilgan, hali yuborilmagan matni bor varaqlar soni (javob kutiladi, ko'pi bilan timeoutMs).
    int unsavedTabCount(const QList<BrowserTab*>& tabs, int timeoutMs = 1500) const;
    // Sinovlar uchun: tasdiqlash oynasi o'rniga shu funksiya javob beradi (bo'sh — oddiy oyna).
    static void setConfirmHook(std::function<bool(const QString& title, const QString& text)> hook);
    // Sinov ilgagi o'rnatilgan bo'lsa, javobni *answer ga yozib true qaytaradi (boshqa
    // oynalardagi tasdiq dialoglari ham shu orqali sinovda avtomatik javob oladi).
    static bool hookedConfirm(const QString& title, const QString& text, bool* answer);
    // Foydalanuvchidan «ha/yo'q» so'rash (sinovlarda — hook orqali).
    bool confirm(const QString& title, const QString& text, const QString& yes);
    void setCurrent(int index);
    int currentIndex() const { return current_; }
    int tabCount() const { return tabs_.size(); }
    BrowserTab* tabAt(int i) const { return tabs_.value(i); }
    BrowserTab* currentTab() const { return tabs_.value(current_); }
    void moveTab(int from, int to);
    void reopenClosedTab();
    void toggleFullScreen();   // F11
    FindBar* findBar() const { return findBar_; }
    // Joylashuv qoidasi: mahkamlangan varaqlar doim boshida, qolganlari ulardan keyin.
    // Varaq qo'yilishi mumkin bo'lgan eng yaqin o'rinni qaytaradi.
    int allowedIndex(const BrowserTab* t, int want) const;
    void restoreSession(const WindowState& st);
    WindowState sessionState() const;

    // Sinovlar va skrinshotlar uchun
    Sidebar* sidebar() const { return sidebar_; }
    Toolbar* toolbar() const { return toolbar_; }
    SidePanel* sidePanel() const { return panel_; }
    CommandPalette* palette() const { return palette_; }
    void openPanel(const QString& key);
    void toggleFocusMode();
    // Robin Focus oynachasi (anchor bo'sh bo'lsa — RF tugmasi yoki «Ko'proq» menyusi ostida).
    FocusPopup* showFocusPopup(QWidget* anchor = nullptr);
    void showToast(const QString& text);

    // Kompyuter xotirasining shu foizi band bo'lsa, uxlatish o'chiq bo'lsa ham eski fon varaqlari uxlaydi.
    static constexpr int kLowMemoryLoad = 85;

    // Tejamkorlik: uzoq ishlatilmagan varaqlarni uxlatadi (sozlamada yoqilgan bo'lsa).
    // nowMs — hozirgi vaqt (sinovlarda kelajak vaqti beriladi). Natija asinxron;
    // tekshiruvdan o'tgan nomzodlar soni qaytadi.
    int sleepIdleTabs(qint64 nowMs, bool ignoreSetting = false);
    // Bitta varaqni qo'lda uxlatish; natija matni done() ga beriladi.
    void sleepTab(BrowserTab* t, bool manual, qint64 nowMs, std::function<void(SleepVerdict)> done = {});
    int dormantCount() const;

    // Brauzer xotirasi
    MemoryCapture* memoryCapture() const { return memory_; }
    // Eslab qolingan joyni ochadi (yangi yoki joriy varaqda) va sahifa yuklangach o'sha joyga qaytadi.
    BrowserTab* openMemoryTarget(const MemoryTarget& target, bool newTab);
    void restoreMemoryGroup(const MemoryGroup& group);
    // Guruhdagi varaqlarni ish guruhi sifatida saqlaydi. Qaytadi: saqlangan varaqlar soni (0 — saqlanmadi).
    int saveGroupToMemory(const QString& group);
    int lastGroupSkipped() const { return lastGroupSkipped_; }   // oxirgi saqlashda chiqarib qo'yilganlar
    void setMemoryCaptureDelay(int ms) { memoryDelayMs_ = ms; }   // sinovlar uchun

    // Jonli bosh sahifa: joriy sahifada qiymat tanlash rejimini boshlaydi (keyin qo'shish oynasi).
    void startLivePick();
    void startSiteEdit();
    // Belgilangan so'zni lug'atga qo'shish (hint — kontekst menyusidagi belgilash).
    void addToDictionary(const QString& hint = {});
    // Alt+C: sahifadan hudud belgilab matn, kod, formula, jadval va rang olish (yana bosilsa — bekor).
    void startCapture();
    CaptureController* captureController() const { return capture_; }
    // Lug'at paneli ochiq bo'lsa — joriy sahifadagi lug'at so'zlarini qayta hisoblash.
    void scheduleDictHighlight();
    void refreshDictMatches();
    void finishSiteEdit();          // saqlanmagan o'zgarish bo'lsa — so'raydi
    SiteEditor* siteEditor() const;
    SiteEditBar* siteEditBar() const { return editBar_; }
    void showLiveAlert(qint64 id, const QString& title, const QString& text);
    LivePicker* livePicker() const;

signals:
    void memoryCaptured(robin::BrowserTab* tab, int chunks, const QString& error);
    void memoryRestored(robin::BrowserTab* tab, bool found);

protected:
    void closeEvent(QCloseEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* e) override;
    void changeEvent(QEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    int dictScanSeq_ = 0;
    void buildUi();
    void buildActions();
    void connectTab(BrowserTab* tab);
    void refreshTabs();
    void scheduleRefresh(bool chrome);
    void refreshChrome();
    void layoutOverlays();
    void showTabMenu(int index, const QPoint& globalPos);
    void showMoreMenu();
    void showSiteInfo();
    void fillHistoryMenu(QMenu* menu, bool forward);
    void onSuggestion(const Suggestion& s);
    QList<Suggestion> tabSuggestions() const;
    QList<PaletteItem> paletteItems();
    void find(const QString& text, bool backward, bool caseSensitive);
    void zoomBy(int step);
    void enterFullScreen();
    void leaveFullScreen();   // oldingi holatga (kattalashtirilgan/oddiy) qaytaradi
    void onPermission();
    void applyDarkCaption();
    void updateFrameMode();
    void saveSessionIfLast();
    SleepCandidate sleepCandidate(const BrowserTab* t, qint64 nowMs) const;
    void onMemoryLoad(BrowserTab* t, const QUrl& url);
    void memoryAction(const QString& action);
    void captureForMemory(BrowserTab* t, bool force, bool announce);
    void saveMemoryPlace(BrowserTab* t);

    bool maxfiy_;
    int lastGroupSkipped_ = 0;
    QPointer<LivePicker> livePicker_;
    QPointer<SiteEditor> siteEditor_;
    SiteEditBar* editBar_ = nullptr;
    CaptureController* capture_ = nullptr;
    bool refreshPending_ = false;
    bool refreshChromePending_ = false;
    QUrl bookmarkCheckedUrl_;
    bool bookmarkedCached_ = false;
    bool bookmarksDirty_ = true;
    bool compact_ = false;
    QList<BrowserTab*> tabs_;
    int current_ = -1;
    QList<TabState> closed_;
    QList<int> closedAt_;   // har bir yopilgan varaqning avvalgi o'rni (closed_ bilan parallel)

    QWidget* root_ = nullptr;
    Sidebar* sidebar_ = nullptr;
    Toolbar* toolbar_ = nullptr;
    QWidget* content_ = nullptr;
    QStackedLayout* stack_ = nullptr;
    SidePanel* panel_ = nullptr;
    CommandPalette* palette_ = nullptr;
    FindBar* findBar_ = nullptr;
    quint64 findSeq_ = 0;   // sahifada qidirish so'rovi raqami: eskirgan javoblar e'tiborsiz qoladi
    Toast* toast_ = nullptr;
    LoadingBar* loading_ = nullptr;
    PermissionBar* permission_ = nullptr;
    StatusBubble* status_ = nullptr;
    bool dictHlPending_ = false;
    FocusController* focus_ = nullptr;
    DownloadManager* downloads_ = nullptr;
    QTimer* sleepTimer_ = nullptr;
    MemoryCapture* memory_ = nullptr;
    QTimer* placeTimer_ = nullptr;
    QHash<BrowserTab*, MemoryTarget> pendingRestore_;
    static bool sameMemoryPage(const QUrl& loaded, const QString& target);
    int memoryDelayMs_ = 1500;

    bool webFullScreen_ = false;

    Qt::WindowStates preFullScreen_ = Qt::WindowNoState;   // F11/video to'liq ekranidan oldingi holat

    bool webOwnsFullScreen_ = false;   // to'liq ekranga sayt (video) olib kirgan
    bool sidebarWasVisible_ = true;
    bool closing_ = false;
};

} // namespace robin
